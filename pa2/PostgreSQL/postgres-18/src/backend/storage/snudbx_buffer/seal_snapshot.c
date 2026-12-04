/*-------------------------------------------------------------------------
 *
 * seal_snapshot.c
 *	  the MVCC snapshot that goes with a sealed data pool
 *
 * PA4 steps 4-3 and 4-4.  Sealing a pool fixes a point in time.  This file
 * takes a snapshot of that point, publishes it once an engine that reads
 * only files can use it, and hands it out to readers.
 *
 * Provided: SealSnapshotWriteFile() at the end, except for TODO (4-3 d).
 * Yours:    everything else, TODO (4-3 a) ... (4-3 d) and (4-4).
 *           SealSnapshotPublishedGeneration(), SealSnapshotAcquire() and
 *           SealSnapshotRelease() are called by contrib/snudbx, so their
 *           names and signatures are fixed.  Add whatever else you need
 *           (declarations of non-static functions go to buf_internals.h).
 *
 * IDENTIFICATION
 *	  src/backend/storage/snudbx_buffer/seal_snapshot.c
 *
 *-------------------------------------------------------------------------
 */
#include "postgres.h"

#include <unistd.h>

#include "access/transam.h"
#include "access/xact.h"
#include "lib/stringinfo.h"
#include "miscadmin.h"
#include "storage/buf_internals.h"
#include "storage/fd.h"
#include "storage/proc.h"
#include "storage/procarray.h"
#include "utils/snapmgr.h"

static TransactionId SealSnapshotWriteFile(const char *path);

/* --- TODO (4-3 a) -----------------------------------------------------
 * The functions that take a snapshot and publish it.  Names and
 * arguments are yours.
 */

/* ----------------------------------------------- end of TODO (4-3 a) --- */

/*
 * SealSnapshotPublishedGeneration -- generation of the published snapshot
 *
 * 0 if nothing has been published yet.
 */
uint64
SealSnapshotPublishedGeneration(void)
{
	/* --- TODO (4-3 b) -------------------------------------------------
	 * The whole function.
	 */
	return 0;
	/* ------------------------------------------- end of TODO (4-3 b) --- */
}

/*
 * SealSnapshotAcquire -- hold the published snapshot
 *
 * Returns the generation of the most recently published snapshot, 0 if
 * nothing has been published yet.  From step 4-4 on the snapshot is held
 * until SealSnapshotRelease() is called with the same generation.
 */
uint64
SealSnapshotAcquire(void)
{
	/* --- TODO (4-3 c) -------------------------------------------------
	 * The whole function.  Step 4-4 adds the holding.
	 */
	return 0;
	/* ------------------------------------------- end of TODO (4-3 c) --- */
}

/*
 * SealSnapshotRelease -- give back a snapshot from SealSnapshotAcquire()
 *
 * Called when the transaction that acquired it commits or aborts.
 * It runs while the transaction is being ended, so it must not ERROR.
 */
void
SealSnapshotRelease(uint64 generation)
{
	/* --- TODO (4-4) ---------------------------------------------------
	 * The whole function.  Nothing to do in step 4-3.
	 */

	/* --------------------------------------------- end of TODO (4-4) --- */
}

/*
 * SealSnapshotWriteFile -- write a snapshot of "now" to path
 *
 * The file has the format of ExportSnapshot() (utils/time/snapmgr.c).
 * Returns the xmin of the snapshot.  path is relative to the data directory.
 */
static TransactionId
SealSnapshotWriteFile(const char *path)
{
	static SnapshotData snap = {SNAPSHOT_MVCC};
	TransactionId top = InvalidTransactionId;	/* our own xid to list */
	StringInfoData buf;
	FILE	   *f;

	GetSnapshotData(&snap);

	/* --- TODO (4-3 d) -------------------------------------------------
	 * GetSnapshotData() describes what the OTHER backends were doing.
	 * Decide what this backend itself contributes: set top to our own
	 * xid if it has to be listed as in progress.
	 */

	/* ------------------------------------------- end of TODO (4-3 d) --- */

	/* subtransactions are out of scope: sof and sxcnt are always 0 */
	initStringInfo(&buf);
	appendStringInfo(&buf, "vxid:%d/%u\npid:%d\ndbid:%u\niso:%d\nro:%d\n",
					 MyProc->vxid.procNumber, MyProc->vxid.lxid, MyProcPid,
					 MyDatabaseId, XactIsoLevel, XactReadOnly);
	appendStringInfo(&buf, "xmin:%u\nxmax:%u\nxcnt:%u\n", snap.xmin, snap.xmax,
					 snap.xcnt + (TransactionIdIsValid(top) ? 1 : 0));
	for (uint32 i = 0; i < snap.xcnt; i++)
		appendStringInfo(&buf, "xip:%u\n", snap.xip[i]);
	if (TransactionIdIsValid(top))
		appendStringInfo(&buf, "xip:%u\n", top);
	appendStringInfo(&buf, "sof:0\nsxcnt:0\nrec:%d\n", snap.takenDuringRecovery);

	f = AllocateFile(path, PG_BINARY_W);
	if (f == NULL || fwrite(buf.data, buf.len, 1, f) != 1 || FreeFile(f) != 0)
		ereport(ERROR,
				(errcode_for_file_access(),
				 errmsg("could not write file \"%s\": %m", path)));
	pfree(buf.data);
	return snap.xmin;
}
