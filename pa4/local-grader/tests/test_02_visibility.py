"""Test 2 -- Step 4-2: the commit log, tuple visibility, the scan."""

import os
import unittest
from gradescope_utils.autograder_utils.decorators import weight, number

import harness


class TestVisibility(unittest.TestCase):

    @weight(2)
    @number("2.1")
    def test_2_1_commit_log(self):
        """pgh_xact_status / pgh_xid_did_commit for a committed and an aborted xid"""
        with harness.Server() as srv:
            a = srv.session()
            a.sql("CREATE TABLE c(id int)")
            committed = a.one("INSERT INTO c VALUES (1) RETURNING xmin")
            a.sql("BEGIN")
            aborted = a.one("INSERT INTO c VALUES (2) RETURNING xmin")
            a.sql("ROLLBACK")
            a.sql("CHECKPOINT")
            got = harness.drv("commit", harness.PGDATA, committed, aborted)
            self.assertEqual(got.split(), ["1/1", "2/0"],
                             "xid %s committed and xid %s aborted (CHECKPOINT done).\n"
                             "expected status/did_commit  1/1 2/0\ngot                         %s"
                             % (committed, aborted, got))

    @weight(3)
    @number("2.2")
    def test_2_2_scan_matches_postgres(self):
        """A scan with a snapshot returns what PostgreSQL returns for that snapshot"""
        with harness.Server() as srv:
            a = srv.session()
            a.sql("CREATE TABLE t(id int, v int)")
            a.sql("INSERT INTO t SELECT g, 0 FROM generate_series(1, 2000) g")
            a.sql("DELETE FROM t WHERE id % 10 = 0")                      # committed delete
            a.sql("UPDATE t SET v = 1 WHERE id % 7 = 0")                  # committed update
            a.sql("BEGIN"); a.sql("INSERT INTO t VALUES (9001, 9)"); a.sql("ROLLBACK")
            a.sql("BEGIN"); a.sql("DELETE FROM t WHERE id % 13 = 0"); a.sql("ROLLBACK")
            o = srv.session()                                              # in progress at the snapshot
            o.sql("BEGIN"); o.sql("INSERT INTO t VALUES (9002, 9)")
            o.sql("DELETE FROM t WHERE id % 11 = 0")
            e = srv.session()
            e.sql("BEGIN ISOLATION LEVEL REPEATABLE READ")
            token = e.one("SELECT pg_export_snapshot()")
            o.sql("COMMIT")                                                # ... commits after it
            a.sql("INSERT INTO t VALUES (9003, 9)")                        # after the snapshot
            a.sql("UPDATE t SET v = 2 WHERE id % 17 = 0")
            a.sql("CHECKPOINT")
            rel = srv.relpath(a, "t")
            snap = os.path.join(harness.PGDATA, "pg_snapshots", token)
            got = harness.drv("scan", harness.PGDATA, rel, snap)          # before PostgreSQL sets hint bits
            want = e.sql("SELECT id || '|' || v FROM t")
            self.assertFalse(got.startswith(("err", "CRASH", "TIMEOUT")),
                             "the scan failed: %s" % got[:400])
            g, w = sorted(got.split()), sorted(want)
            extra = sorted(set(g) - set(w))[:5]
            missing = sorted(set(w) - set(g))[:5]
            self.assertEqual(g, w,
                             "PostgreSQL sees %d rows with this snapshot, the scan returned %d.\n"
                             "returned but not visible (id|v): %s\nvisible but not returned (id|v): %s\n"
                             "The table has committed, aborted and in-progress inserts, deletes and "
                             "updates, and changes made after the snapshot."
                             % (len(w), len(g), extra, missing))

    @weight(1)
    @number("2.3")
    def test_2_3_performance(self):
        """A scan with a snapshot is not much slower than one without (no hint bits)"""
        rows = 2000000
        with harness.Server() as srv:
            a = srv.session()
            a.sql("CREATE TABLE big(id int, v int)")
            for i in range(20):
                a.sql("INSERT INTO big SELECT g, %d FROM generate_series(1, %d) g" % (i, rows // 20))
            a.sql("CHECKPOINT")
            e = srv.session()
            e.sql("BEGIN ISOLATION LEVEL REPEATABLE READ")
            token = e.one("SELECT pg_export_snapshot()")
            rel = srv.relpath(a, "big")
            snap = os.path.join(harness.PGDATA, "pg_snapshots", token)

            def best(arg):
                t = []
                for _ in range(3):
                    out = harness.drv("time", harness.PGDATA, rel, arg, timeout=180)
                    f = out.split()
                    self.assertTrue(len(f) == 4 and f[0] == "rows",
                                    "the scan failed: %s" % out[:300])
                    self.assertEqual(int(f[1]), rows, "the scan returned %s rows of %d" % (f[1], rows))
                    t.append(float(f[3]))
                return min(t)

            t0 = best("-")
            t1 = best(snap)
            limit = max(5 * t0, 0.5)
            print("note: %d rows without hint bits: %.2f s without a snapshot, %.2f s with one "
                  "(%.1f times)" % (rows, t0, t1, t1 / t0 if t0 > 0 else 0))
            self.assertLessEqual(t1, limit,
                                 "%d rows without hint bits: %.2f s without a snapshot, %.2f s with one "
                                 "(%.0f times slower; the limit is 5 times).\n"
                                 "Every tuple needs the state of its xid from pg_xact."
                                 % (rows, t0, t1, t1 / t0 if t0 > 0 else 0))

    @weight(1)
    @number("2.4")
    def test_2_4_two_handles(self):
        """Two commit log handles on different directories do not share state"""
        d = {}
        for name, byte in (("A", 0x55), ("B", 0xAA)):       # every xid committed / aborted
            d[name] = os.path.join(harness.ROOT, "clog" + name)
            os.makedirs(os.path.join(d[name], "pg_xact"), exist_ok=True)
            with open(os.path.join(d[name], "pg_xact", "0000"), "wb") as f:
                f.write(bytes([byte]) * 8192)
        got = harness.drv("two", d["A"], d["B"], 1000)
        self.assertEqual(got.split(), ["1", "2", "1", "2"],
                         "handle A is on a directory where xid 1000 is committed (1), handle B on one "
                         "where it is aborted (2).\npgh_xact_status through A, B, A, B: expected 1 2 1 2, "
                         "got %s\nEverything a handle needs must be in struct pgh_xact: DuckDB uses "
                         "several handles at the same time, one per thread." % got)

