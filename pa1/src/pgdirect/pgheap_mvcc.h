/*-------------------------------------------------------------------------
 *
 * pgheap_mvcc.h
 *    Snapshots, the commit log and tuple visibility for the direct reader.
 *
 * The interface of PA4 phase 1.  What you implement is marked TODO in
 * pgheap_mvcc.c.  The direct reader and the grader call the functions
 * through this header, so do not change it.  As in pgheap.h: 0 on success, -1 on error
 * with a message in the pgh_err; other results are documented per function.
 *
 *-------------------------------------------------------------------------
 */
#ifndef PGHEAP_MVCC_H
#define PGHEAP_MVCC_H

#include <stdint.h>
#include <stdio.h>

#include "pgheap.h"

#ifdef __cplusplus
extern "C"
{
#endif

typedef uint32_t pgh_xid;

/* ---------------------------------------------------------------------
 * step 4-1: the snapshot
 * ---------------------------------------------------------------------
 */

/* the fields of SnapshotData (utils/snapshot.h) that visibility needs;
 * subtransactions are out of scope */
typedef struct pgh_snapshot
{
    pgh_xid     xmin;           /* every xid older than this is finished */
    pgh_xid     xmax;           /* every xid from here on is in progress */
    pgh_xid    *xip;            /* xids in progress */
    uint32_t    xcnt;           /* entries in xip */
} pgh_snapshot;

/*
 * Handle on the commit log of a data directory; used by one thread only.
 * What is in it is up to you: struct pgh_xact is defined in pgheap_mvcc.c.
 */
typedef struct pgh_xact pgh_xact;

/* TODO (4-1 a): snapshot file -> *out */
int         pgh_snapshot_import(pgh_snapshot *out, const char *path,
                                pgh_err *e);

/* TODO (4-1 b): was xid still in progress for the snapshot?  1 / 0 */
int         pgh_xid_in_snapshot(const pgh_snapshot *s, pgh_xid xid);

/* provided: reads one "key:value" line of a snapshot file; with out NULL
 * the value is skipped.  0 / -1 */
int         pgh_snapshot_read_field(FILE *f, const char *key, uint32_t *out,
                                    pgh_err *e);

/* provided: frees xip (NULL is fine) and zeroes *s */
void        pgh_snapshot_free(pgh_snapshot *s);

/* ---------------------------------------------------------------------
 * step 4-2: the commit log and visibility
 * ---------------------------------------------------------------------
 */

/* TODO (4-2 b, c): open and close the handle; pgh_xact_close(NULL) does
 * nothing */
int         pgh_xact_open(pgh_xact **out, const char *pgdata, pgh_err *e);
void        pgh_xact_close(pgh_xact *x);

/* TODO (4-2 d): state of xid in pg_xact (PGO_XACT_STATUS_*).  0 / -1 */
int         pgh_xact_status(pgh_xact *x, pgh_xid xid, int *status,
                            pgh_err *e);

/* TODO (4-2 e): did xid commit?  1 / 0 / -1 */
int         pgh_xid_did_commit(pgh_xact *x, pgh_xid xid, pgh_err *e);

/* TODO (4-2 f): is the tuple visible to the snapshot?  1 / 0 / -1 */
int         pgh_tuple_visible(const uint8_t *tup, uint32_t len,
                              const pgh_snapshot *s, pgh_xact *x,
                              pgh_err *e);

/* provided: make a scan return only the tuples visible to snap */
void        pgh_scan_set_snapshot(pgh_scan *s, const pgh_snapshot *snap,
                                  pgh_xact *x);

/* ---------------------------------------------------------------------
 * step 4-3: page locks
 * ---------------------------------------------------------------------
 *
 * While a thread holds the lock of a block, PostgreSQL does not write that
 * block to disk.  PostgreSQL waits for the lock, so hold it only while the
 * block is being read, and only one at a time.  All provided.
 */
typedef struct pgh_pagelock pgh_pagelock;

/* *out is NULL if the server does not lock pages (no lock file) */
int         pgh_pagelock_open(pgh_pagelock **out, const char *pgdata,
                              uint32_t relfilenode, pgh_err *e);
void        pgh_pagelock_close(pgh_pagelock *l);

/* both do nothing if l is NULL; acquire: 0 or -1 */
int         pgh_pagelock_acquire(pgh_pagelock *l, uint32_t blk, pgh_err *e);
void        pgh_pagelock_release(pgh_pagelock *l, uint32_t blk);

/* make a scan use l (s->pagelock); one thread only, like the scan */
void        pgh_scan_set_pagelock(pgh_scan *s, pgh_pagelock *l);

#ifdef __cplusplus
}
#endif

#endif                          /* PGHEAP_MVCC_H */
