"""Phase 2 -- Step 4-3 and Step 4-4, the most basic checks only.

Run with ./run_local.sh phase2.  The reading side is your phase 1 code, so
phase 1 has to work first.
"""

import fcntl
import os
import threading
import unittest
from gradescope_utils.autograder_utils.decorators import weight, number

import harness
import harness2


def fresh(s):
    s.create_extension()
    s.sql("DROP TABLE IF EXISTS small")
    s.sql("CREATE TABLE small(id int, v int)")
    s.sql("INSERT INTO small SELECT g, 1 FROM generate_series(1, 1000) g")


class TestPhase2(unittest.TestCase):

    @weight(0)
    @number("0.2")
    def test_0_2_builds(self):
        """Both configurations of your PostgreSQL tree build, and the reader compiles"""
        try:
            harness.build()
            harness2.pg.build("default")
            harness2.pg.build("snudbx")
        except (harness.BuildError, harness2.BuildError) as e:
            self.fail(str(e))

    @weight(4)
    @number("3.1")
    def test_3_1_published_after_seal(self):
        """Nothing is published before the first seal; after a seal its snapshot is, and can be read from the files without CHECKPOINT"""
        with harness2.server() as s:
            fresh(s)
            self.assertEqual(s.sql("SELECT snudbx_published_generation() IS NULL"), "t",
                             "snudbx_published_generation() must be NULL before the first seal")
            self.assertEqual(s.sql("SELECT snudbx_snapshot_acquire() IS NULL"), "t",
                             "snudbx_snapshot_acquire() must return NULL before the first seal")
            g = harness2.seal(s)
            p = harness2.wait_published(s, g)
            self.assertIsNotNone(p, "generation %d was sealed, but nothing has been published "
                                    "15 s later" % g)
            self.assertGreaterEqual(p, g, "published generation %s, sealed %d" % (p, g))
            h = harness2.Session()
            try:
                h.sql("BEGIN")
                token = h.one("SELECT snudbx_snapshot_acquire()")
                self.assertEqual(token, "seal-%d" % p, "snudbx_snapshot_acquire() returned '%s'" % token)
                self.assertTrue(os.path.exists(os.path.join(harness2.PGDATA, "pg_snapshots", token)),
                                "there is no file pg_snapshots/%s" % token)
                got = harness2.scan(s, "small", token)
                self.assertEqual(got, (1000, 1000),
                                 "table small has 1000 rows with v = 1, committed before the seal.\n"
                                 "read from the files with the snapshot %s (no CHECKPOINT): %s\n"
                                 "expected (count, sum of v) = (1000, 1000)" % (token, (got,)))
            finally:
                h.sql("ROLLBACK")
                h.close()

    @weight(2)
    @number("3.2")
    def test_3_2_page_lock(self):
        """PostgreSQL does not write a block of a table while a reader holds its page lock"""
        with harness2.server() as s:
            fresh(s)
            s.sql("DROP TABLE IF EXISTS lk")
            s.sql("CREATE TABLE lk(id int, v int)")
            s.sql("INSERT INTO lk SELECT g, 1 FROM generate_series(1, 10) g")
            s.sql("CHECKPOINT")
            node = int(s.sql("SELECT relfilenode FROM pg_class WHERE relname = 'lk'"))
            path = os.path.join(harness2.PGDATA, harness2.LOCK_FILE)
            self.assertTrue(os.path.exists(path), "there is no lock file %s after a CHECKPOINT "
                            "that wrote a table block" % path)
            fd = os.open(path, os.O_RDWR)
            try:
                harness2.page_lock(fd, fcntl.F_RDLCK, node, 0)          # we "read" block 0 of lk
                s.sql("UPDATE lk SET v = 2")
                t = threading.Thread(target=lambda: s.sql_or_error("CHECKPOINT"))
                t.start()
                t.join(3)
                waited = t.is_alive()
                harness2.page_lock(fd, fcntl.F_UNLCK, node, 0)
                t.join(30)
                self.assertTrue(waited, "a read lock was held on block 0 of table lk, but "
                                        "CHECKPOINT wrote the block without waiting")
                self.assertFalse(t.is_alive(), "CHECKPOINT did not finish after the lock was released")
            finally:
                os.close(fd)

    @weight(3)
    @number("4.1")
    def test_4_1_held_snapshot_keeps_old_versions(self):
        """A held snapshot still reads its rows after UPDATE, a new seal and VACUUM; its file goes when released"""
        with harness2.server() as s:
            fresh(s)
            g = harness2.seal(s)
            self.assertIsNotNone(harness2.wait_published(s, g), "nothing published after a seal")
            h = harness2.Session()
            try:
                h.sql("BEGIN")
                token = h.one("SELECT snudbx_snapshot_acquire()")
                self.assertTrue(token.startswith("seal-"), "snudbx_snapshot_acquire() returned '%s'" % token)
                s.sql("UPDATE small SET v = 2")
                g2 = harness2.seal(s)
                self.assertIsNotNone(harness2.wait_published(s, g2), "the second seal was not published")
                s.sql("VACUUM small")
                s.sql("CHECKPOINT")
                got = harness2.scan(s, "small", token)
                self.assertEqual(got, (1000, 1000),
                                 "a transaction holds %s. After UPDATE small SET v = 2, another seal, "
                                 "VACUUM and CHECKPOINT,\nreading with %s gave %s; expected the old "
                                 "rows, (1000, 1000)" % (token, token, (got,)))
                new = "seal-%d" % harness2.published(s)
                got = harness2.scan(s, "small", new)
                self.assertEqual(got, (1000, 2000),
                                 "reading with the newly published %s gave %s; expected (1000, 2000)"
                                 % (new, (got,)))
                h.sql("COMMIT")
                self.assertFalse(os.path.exists(os.path.join(harness2.PGDATA, "pg_snapshots", token)),
                                 "pg_snapshots/%s is still there after the transaction that held "
                                 "it committed" % token)
            finally:
                h.close()
