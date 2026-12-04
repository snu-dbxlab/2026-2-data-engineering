/*-------------------------------------------------------------------------
 *
 * pgheap_mvcc_support.c
 *    The provided companions of the functions in pgheap_mvcc.c.
 *
 *-------------------------------------------------------------------------
 */
#define _GNU_SOURCE             /* F_OFD_SETLKW */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "pgheap.h"
#include "pgheap_mvcc.h"
#include "pgheap_types.h"

void
pgh_snapshot_free(pgh_snapshot *s)
{
    free(s->xip);
    memset(s, 0, sizeof *s);
}

/*
 * Reads the next line of a snapshot file, which must be "<key>:<value>\n".
 * If out is not NULL the value must be an unsigned decimal number that fits
 * a uint32, with nothing after it, and is stored in *out.  If out is NULL
 * the value is not looked at (vxid, for one, is not a number).
 * 0, or -1: end of file, another key, or a bad value.
 */
int
pgh_snapshot_read_field(FILE *f, const char *key, uint32_t *out, pgh_err *e)
{
    char        line[256];
    size_t      klen = strlen(key);
    char       *end;
    unsigned long v;

    if (!fgets(line, sizeof line, f))
        PGH_FAIL(e, "snapshot file: \"%s\" expected, found end of file", key);
    if (strncmp(line, key, klen) != 0 || line[klen] != ':')
        PGH_FAIL(e, "snapshot file: \"%s\" expected, found \"%.40s\"", key, line);
    if (!strchr(line, '\n'))
        PGH_FAIL(e, "snapshot file: line \"%.40s\" is cut off or too long", line);
    if (!out)
        return 0;
    if (line[klen + 1] < '0' || line[klen + 1] > '9')
        PGH_FAIL(e, "snapshot file: bad value in \"%.40s\"", line);
    errno = 0;
    v = strtoul(line + klen + 1, &end, 10);
    if (errno || v > UINT32_MAX || *end != '\n')
        PGH_FAIL(e, "snapshot file: bad value in \"%.40s\"", line);
    *out = (uint32_t) v;
    return 0;
}

void
pgh_scan_set_snapshot(pgh_scan *s, const pgh_snapshot *snap, pgh_xact *x)
{
    s->snap = snap;
    s->xact = x;
}

/*
 * Page locks: one byte of PGDATA/snudbx_page_lock stands for a block.  The
 * locks belong to the open file, so every thread opens its own.
 */
struct pgh_pagelock
{
    int         fd;
    uint32_t    relfilenode;
};

int
pgh_pagelock_open(pgh_pagelock **out, const char *pgdata, uint32_t relfilenode,
                  pgh_err *e)
{
    char        path[4096];
    pgh_pagelock *l;
    int         fd;

    *out = NULL;
    if ((size_t) snprintf(path, sizeof path, "%s/snudbx_page_lock", pgdata) >= sizeof path)
        PGH_FAIL(e, "data directory path is too long");
    fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0 && errno == ENOENT)
        return 0;
    if (fd < 0)
        PGH_FAIL(e, "cannot open \"%s\": %s", path, strerror(errno));
    l = malloc(sizeof *l);
    if (!l)
    {
        close(fd);
        PGH_FAIL(e, "out of memory");
    }
    l->fd = fd;
    l->relfilenode = relfilenode;
    *out = l;
    return 0;
}

void
pgh_pagelock_close(pgh_pagelock *l)
{
    if (!l)
        return;
    close(l->fd);
    free(l);
}

static int
pagelock_op(pgh_pagelock *l, int cmd, short type, uint32_t blk)
{
    struct flock fl;

    memset(&fl, 0, sizeof fl);
    fl.l_type = type;
    fl.l_whence = SEEK_SET;
    fl.l_start = (off_t) ((uint64_t) (l->relfilenode & 0x7FFFFFFF) << 32 | blk);
    fl.l_len = 1;
    return fcntl(l->fd, cmd, &fl);
}

int
pgh_pagelock_acquire(pgh_pagelock *l, uint32_t blk, pgh_err *e)
{
    if (!l)
        return 0;
    while (pagelock_op(l, F_OFD_SETLKW, F_RDLCK, blk) < 0)
        if (errno != EINTR)
            PGH_FAIL(e, "cannot lock block %u: %s", blk, strerror(errno));
    return 0;
}

void
pgh_pagelock_release(pgh_pagelock *l, uint32_t blk)
{
    if (l)
        (void) pagelock_op(l, F_OFD_SETLK, F_UNLCK, blk);
}

void
pgh_scan_set_pagelock(pgh_scan *s, pgh_pagelock *l)
{
    s->pagelock = l;
}
