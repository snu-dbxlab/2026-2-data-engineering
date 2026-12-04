/*-------------------------------------------------------------------------
 *
 * page_lock.c
 *	  keep readers outside the server from seeing half-written pages
 *
 * Reading and writing 8 kB of a file is not atomic.  A process that reads the
 * relation files cannot take our buffer locks, but it can take file locks:
 * while a block is being written, the writer holds a write lock on one byte
 * of PGDATA/snudbx_page_lock that stands for the block, and readers hold a
 * read lock on it while they read the block.  Nothing is ever written to that
 * file.  Open file description locks are used because POSIX record locks
 * belong to a process and would not work between the threads of a reader.
 *
 * IDENTIFICATION
 *	  src/backend/storage/snudbx_buffer/page_lock.c
 *
 *-------------------------------------------------------------------------
 */
#include "postgres.h"

#include <fcntl.h>
#include <unistd.h>

#include "storage/buf_internals.h"
#include "storage/fd.h"

static int	page_lock_fd = -1;	/* opened on first use, kept open */

static int
page_lock_op(int cmd, short type, RelFileNumber rel, BlockNumber blk)
{
	struct flock fl;

	memset(&fl, 0, sizeof(fl));
	fl.l_type = type;
	fl.l_whence = SEEK_SET;
	fl.l_start = PAGE_LOCK_OFFSET(rel, blk);
	fl.l_len = 1;
	return fcntl(page_lock_fd, cmd, &fl);
}

/*
 * SealPageLockAcquire -- wait until nobody reads the block from disk
 *
 * The caller holds at most one page lock at a time.
 */
void
SealPageLockAcquire(RelFileNumber rel, BlockNumber blk)
{
	if (page_lock_fd < 0)
	{
		page_lock_fd = BasicOpenFile(PAGE_LOCK_FILE, O_RDWR | O_CREAT | PG_BINARY);
		if (page_lock_fd < 0)
			ereport(ERROR,
					(errcode_for_file_access(),
					 errmsg("could not open file \"%s\": %m", PAGE_LOCK_FILE)));
	}

	while (page_lock_op(F_OFD_SETLKW, F_WRLCK, rel, blk) < 0)
	{
		if (errno != EINTR)
			ereport(ERROR,
					(errcode_for_file_access(),
					 errmsg("could not lock block %u of relation %u: %m",
							blk, rel)));
	}
}

void
SealPageLockRelease(RelFileNumber rel, BlockNumber blk)
{
	(void) page_lock_op(F_OFD_SETLK, F_UNLCK, rel, blk);
}
