/*
 * pa4drv.c -- calls the PA4 phase 1 functions from the command line, one
 * check per process, so that a crash in one check does not hide the others.
 *
 *   pa4drv import <snapshot file>
 *   pa4drv insnap <snapshot file> <xid>...
 *   pa4drv commit <pgdata> <xid>...
 *   pa4drv two    <pgdata A> <pgdata B> <xid>     two handles, used in turn
 *   pa4drv scan   <pgdata> <relation file> <snapshot file | -> [relfilenode]
 *   pa4drv time   <pgdata> <relation file> <snapshot file | -> [relfilenode]
 *
 * scan and time read a table (id int4, v int4).  With a relfilenode the scan
 * takes page locks (phase 2).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "pgheap.h"
#include "pgheap_mvcc.h"

static int
do_scan(int c, char **v, int print)
{
    static const pgh_att atts[2] = {{4, 'i', 23, -1, "id", "int4"}, {4, 'i', 23, -1, "v", "int4"}};
    const pgh_tupdesc d = {2, atts};
    pgh_err     e = {{0}};
    pgh_file   *f = NULL;
    pgh_xact   *x = NULL;
    pgh_pagelock *l = NULL;
    pgh_snapshot s;
    pgh_scan   *sc = NULL;
    pgh_datum   row[2];
    int         snap = strcmp(v[4], "-") != 0;
    int         r;
    long        n = 0;
    struct timespec t0, t1;

    memset(&s, 0, sizeof s);
    clock_gettime(CLOCK_MONOTONIC, &t0);
    if (pgh_file_open(&f, v[3], &e) < 0)
        goto fail;
    if (snap && (pgh_snapshot_import(&s, v[4], &e) < 0 || pgh_xact_open(&x, v[2], &e) < 0))
        goto fail;
    if (pgh_scan_open(&sc, f, &d, 0, pgh_file_nblocks(f), &e) < 0)
        goto fail;
    if (snap)
        pgh_scan_set_snapshot(sc, &s, x);
    if (c == 6)
    {
        if (pgh_pagelock_open(&l, v[2], (uint32_t) strtoul(v[5], NULL, 10), &e) < 0)
            goto fail;
        pgh_scan_set_pagelock(sc, l);
    }
    while ((r = pgh_scan_next(sc, row)) == 1)
    {
        n++;
        if (print)
        {
            int         id, val;

            memcpy(&id, row[0].ptr, 4);
            memcpy(&val, row[1].ptr, 4);
            printf("%d|%d\n", id, val);
        }
    }
    if (r < 0)
        goto fail;
    clock_gettime(CLOCK_MONOTONIC, &t1);
    if (!print)
        printf("rows %ld secs %.6f\n", n, (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) / 1e9);
    return 0;

fail:
    printf("err %s\n", e.msg);
    return 0;
}

int
main(int c, char **v)
{
    pgh_err     e = {{0}};
    pgh_snapshot s;

    if (c < 3)
        return 2;
    memset(&s, 0, sizeof s);
    if (!strcmp(v[1], "import") || !strcmp(v[1], "insnap"))
    {
        if (pgh_snapshot_import(&s, v[2], &e) < 0)
        {
            printf("err %s\n", e.msg);
            return 0;
        }
        if (!strcmp(v[1], "import"))
        {
            printf("ok %u %u %u", s.xmin, s.xmax, s.xcnt);
            for (uint32_t i = 0; i < s.xcnt; i++)
                printf(" %u", s.xip[i]);
            printf("\n");
        }
        else
        {
            for (int i = 3; i < c; i++)
                printf("%d ", pgh_xid_in_snapshot(&s, (pgh_xid) strtoul(v[i], NULL, 10)));
            printf("\n");
        }
        pgh_snapshot_free(&s);
        return 0;
    }
    if (!strcmp(v[1], "commit"))
    {
        pgh_xact   *x = NULL;

        if (pgh_xact_open(&x, v[2], &e) < 0)
        {
            printf("err %s\n", e.msg);
            return 0;
        }
        for (int i = 3; i < c; i++)
        {
            pgh_xid     xid = (pgh_xid) strtoul(v[i], NULL, 10);
            int         st = -1;
            int         r = pgh_xact_status(x, xid, &st, &e);

            printf("%d/%d ", r < 0 ? -1 : st, pgh_xid_did_commit(x, xid, &e));
        }
        printf("\n");
        pgh_xact_close(x);
        return 0;
    }
    if (c == 5 && !strcmp(v[1], "two"))
    {
        pgh_xact   *a = NULL, *b = NULL;
        pgh_xid     xid = (pgh_xid) strtoul(v[4], NULL, 10);

        if (pgh_xact_open(&a, v[2], &e) < 0 || pgh_xact_open(&b, v[3], &e) < 0)
        {
            printf("err %s\n", e.msg);
            return 0;
        }
        for (int i = 0; i < 4; i++)
        {
            int         st = -1;

            printf("%d ", pgh_xact_status(i % 2 ? b : a, xid, &st, &e) < 0 ? -1 : st);
        }
        printf("\n");
        pgh_xact_close(a);
        pgh_xact_close(b);
        return 0;
    }
    if ((c == 5 || c == 6) && (!strcmp(v[1], "scan") || !strcmp(v[1], "time")))
        return do_scan(c, v, !strcmp(v[1], "scan"));
    return 2;
}
