/*-------------------------------------------------------------------------
 *
 * pgheap_mvcc.c
 *    PA4 phase 1: snapshots, the commit log and tuple visibility.
 *
 * Everything you write is marked TODO (4-1 a) ... (4-2 f):
 *
 *      pgh_snapshot_import                  4-1 a      snapshot file
 *      pgh_xid_in_snapshot                  4-1 b      finished at the snapshot?
 *      struct pgh_xact                      4-2 a
 *      pgh_xact_open, pgh_xact_close        4-2 b, c   commit log handle
 *      pgh_xact_status                      4-2 d      pg_xact
 *      pgh_xid_did_commit                   4-2 e      committed?
 *      pgh_tuple_visible                    4-2 f      the judgment
 *
 * Built without the PostgreSQL headers: the on-disk facts that are needed
 * are in pg_ondisk_format.h ("transaction ids", "commit log").  Add
 * whatever helpers and types you need to this file.  The reader only
 * reads: it never changes a page, a hint bit or a file of PostgreSQL.
 *
 * Subtransactions (SAVEPOINT) are out of scope, as the spec says.
 *
 * One more change is in your own pgheap_reader.c (pgh_scan_next): see the
 * spec.
 *
 *-------------------------------------------------------------------------
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "pgheap.h"
#include "pgheap_mvcc.h"
#include "pgheap_types.h"
#include "pg_ondisk_format.h"

/* --- TODO (4-2 a) -------------------------------------------------------
 * Define struct pgh_xact: whatever the commit log handle has to keep
 * (see pgh_xact_open and pgh_xact_status).
 */
struct pgh_xact
{
    int         unused;
};
/* ------------------------------------------------- end of TODO (4-2 a) --- */

/*
 * pgh_snapshot_import -- read a snapshot exported by PostgreSQL
 *
 * Arguments
 *   out   Receives the snapshot.  Undefined on entry.  On success its
 *         array (xip) is malloc'ed and the caller frees it with
 *         pgh_snapshot_free (provided).  On failure do not write *out, and
 *         leave nothing allocated or open.
 *   path  NUL-terminated path of a file written by pg_export_snapshot():
 *         <PGDATA>/pg_snapshots/<token>.  Read only.
 *   e     Error sink, as in pgheap_reader.c.
 *
 * What the function must do
 *   Fill *out from the file: xmin, xmax and the xcnt xids in progress.
 *   The other lines (vxid, pid, dbid, iso, ro, then sof, sxcnt and the
 *   last line, rec) must be there.  Of those only sof and sxcnt are looked
 *   at: both must be 0.  Whatever follows the rec line is ignored.
 *
 * Errors
 *   - the file cannot be opened;
 *   - a line is missing, out of order, cut off, or its value is not a
 *     number that fits its field (pgh_snapshot_read_field reports these);
 *   - xmin or xmax is not a normal xid;
 *   - sof or sxcnt is not 0: the snapshot has subtransactions (out of
 *     scope).
 *   A damaged file is an error, never a crash.  A count (xcnt) may be any
 *   number; if fewer lines follow than it says, that is a missing line.
 *
 * Return value
 *   0 with *out filled, -1 on error.
 *
 * Macros and helpers to use
 *   pgh_snapshot_read_field, PGO_FIRST_NORMAL_XID, pgh_snapshot_free,
 *   PGH_FAIL, pgh_errf
 *
 * In PostgreSQL
 *   ExportSnapshot(), ImportSnapshot()  (utils/time/snapmgr.c)
 */
int
pgh_snapshot_import(pgh_snapshot *out, const char *path, pgh_err *e)
{
    /* --- TODO (4-1 a) ---------------------------------------------------
     * The whole function.
     */
    PGH_FAIL(e, "pgh_snapshot_import: not implemented");
    /* --------------------------------------------- end of TODO (4-1 a) --- */
}

/*
 * pgh_xid_in_snapshot -- was xid still in progress for the snapshot?
 *
 * Arguments
 *   s    A snapshot from pgh_snapshot_import.  Read only.
 *   xid  The t_xmin or t_xmax of a tuple.  May be a reserved xid
 *        (PGO_BOOTSTRAP_XID or PGO_FROZEN_XID in old tuples): those count
 *        as finished.
 *
 * What the function must do
 *   Answer for the point in time of the snapshot: had the transaction
 *   finished (committed or aborted) by then, or not?  A transaction that
 *   had not started yet counts as in progress.
 *
 * Return value
 *   1 = in progress, 0 = finished.
 *
 * Macros and helpers to use
 *   pgo_xid_precedes
 *
 * In PostgreSQL
 *   XidInMVCCSnapshot()  (utils/time/snapmgr.c)
 */
int
pgh_xid_in_snapshot(const pgh_snapshot *s, pgh_xid xid)
{
    /* --- TODO (4-1 b) ---------------------------------------------------
     * The whole function.
     */
    return 0;
    /* --------------------------------------------- end of TODO (4-1 b) --- */
}

/*
 * pgh_xact_open, pgh_xact_close -- handle on the commit log of a cluster
 *
 * Arguments
 *   out     Receives the handle.  On failure do not write *out, and leave
 *           nothing allocated or open.
 *   pgdata  NUL-terminated path of the data directory, without a trailing
 *           slash.  The commit log is in <pgdata>/pg_xact.
 *   e       Error sink.
 *
 * What the functions must do
 *   struct pgh_xact is yours (TODO (4-2 a)): keep in it whatever
 *   pgh_xact_status needs.  A handle is used by one thread only; several
 *   handles on the same directory exist at the same time.  pgh_xact_close
 *   releases everything the handle owns; pgh_xact_close(NULL) does
 *   nothing.
 *
 *   The files need not exist when the handle is opened: a missing file is
 *   an error of the lookup that needs it.
 *
 * Return value
 *   pgh_xact_open: 0 with *out set, -1 on error.
 *
 * In PostgreSQL
 *   access/transam/slru.c, clog.c
 */
int
pgh_xact_open(pgh_xact **out, const char *pgdata, pgh_err *e)
{
    /* --- TODO (4-2 b) ---------------------------------------------------
     * The whole function.
     */
    PGH_FAIL(e, "pgh_xact_open: not implemented");
    /* --------------------------------------------- end of TODO (4-2 b) --- */
}

void
pgh_xact_close(pgh_xact *x)
{
    /* --- TODO (4-2 c) ---------------------------------------------------
     * The whole function.
     */

    /* --------------------------------------------- end of TODO (4-2 c) --- */
}

/*
 * pgh_xact_status -- state of a transaction in the commit log
 *
 * Arguments
 *   x       Commit log handle.
 *   xid     A normal xid (>= 3).
 *   status  Receives one of PGO_XACT_STATUS_*.
 *   e       Error sink.
 *
 * What the function must do
 *   Read the two bits of xid from <pgdata>/pg_xact.  It is called for
 *   every tuple of a scan whose hint bits are not set.
 *
 * Errors
 *   The segment file does not exist, or is shorter than the page that is
 *   needed.
 *
 * Return value
 *   0 with *status set, -1 on error.
 *
 * Macros and helpers to use
 *   PGO_CLOG_*, PGO_SLRU_PAGES_PER_SEGMENT, PGH_BLCKSZ, PGH_FAIL
 *
 * In PostgreSQL
 *   TransactionIdGetStatus()  (access/transam/clog.c)
 *   SlruPhysicalReadPage(), SlruFileName()  (access/transam/slru.c)
 */
int
pgh_xact_status(pgh_xact *x, pgh_xid xid, int *status, pgh_err *e)
{
    /* --- TODO (4-2 d) ---------------------------------------------------
     * The whole function.
     */
    PGH_FAIL(e, "pgh_xact_status: not implemented");
    /* --------------------------------------------- end of TODO (4-2 d) --- */
}

/*
 * pgh_xid_did_commit -- did xid commit?
 *
 * Arguments
 *   x    Commit log handle.
 *   xid  An xid for which pgh_xid_in_snapshot returned 0.  May be a
 *        reserved xid (below PGO_FIRST_NORMAL_XID).
 *   e    Error sink.
 *
 * What the function must do
 *   Answer from the commit log whether the transaction committed.  The
 *   reserved xids are not in the commit log: PGO_BOOTSTRAP_XID and
 *   PGO_FROZEN_XID are committed, PGO_INVALID_XID is not.
 *
 * Errors
 *   - pgh_xact_status failed;
 *   - the state is PGO_XACT_STATUS_SUB_COMMITTED: a subtransaction (out
 *     of scope).
 *
 * Return value
 *   1 = committed, -1 = error, 0 = everything else.
 *
 * Macros and helpers to use
 *   PGO_XACT_STATUS_*, PGO_FIRST_NORMAL_XID, PGO_BOOTSTRAP_XID,
 *   PGO_FROZEN_XID, PGO_INVALID_XID, pgh_xact_status
 *
 * In PostgreSQL
 *   TransactionIdDidCommit(), TransactionLogFetch()
 *   (access/transam/transam.c)
 */
int
pgh_xid_did_commit(pgh_xact *x, pgh_xid xid, pgh_err *e)
{
    /* --- TODO (4-2 e) ---------------------------------------------------
     * The whole function.
     */
    PGH_FAIL(e, "pgh_xid_did_commit: not implemented");
    /* --------------------------------------------- end of TODO (4-2 e) --- */
}

/*
 * pgh_tuple_visible -- is the tuple visible to the snapshot?
 *
 * Arguments
 *   tup  First byte of the tuple of a PGH_LP_NORMAL line pointer.  Read
 *        only: the reader never changes a page, hint bits included.
 *   len  Length of the tuple in bytes (lp_len).
 *   s    The snapshot.
 *   x    Commit log handle.
 *   e    Error sink.
 *
 * What the function must do
 *   Decide as PostgreSQL does for a transaction that has this snapshot
 *   and has written nothing itself.
 *
 * Errors
 *   - len is shorter than a tuple header;
 *   - t_xmax is a MultiXactId and more than a row lock (out of scope).
 *     As in PostgreSQL, t_xmax is looked at only after t_xmin has been
 *     found visible: a tuple that is invisible because of t_xmin is 0,
 *     whatever its t_xmax;
 *   - pgh_xid_did_commit failed.
 *
 * Return value
 *   1 = visible, 0 = not visible, -1 = error.
 *
 * Macros and helpers to use
 *   PGO_TUPHDR_XMIN, PGO_TUPHDR_XMAX, PGO_TUPHDR_INFOMASK,
 *   PGO_TUPHDR_MINSIZE, PGO_HEAP_XMIN_*, PGO_HEAP_XMAX_*,
 *   PGO_HEAP_XMAX_IS_LOCKED_ONLY, pgo_read_u16, pgo_read_u32
 *
 * In PostgreSQL
 *   HeapTupleSatisfiesMVCC()  (access/heap/heapam_visibility.c)
 *   access/htup_details.h
 */
int
pgh_tuple_visible(const uint8_t *tup, uint32_t len, const pgh_snapshot *s,
                  pgh_xact *x, pgh_err *e)
{
    /* --- TODO (4-2 f) ---------------------------------------------------
     * The whole function.
     */
    PGH_FAIL(e, "pgh_tuple_visible: not implemented");
    /* --------------------------------------------- end of TODO (4-2 f) --- */
}
