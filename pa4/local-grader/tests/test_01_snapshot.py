"""Test 1 -- Step 4-1: the snapshot file and "in progress at the snapshot?"."""

import unittest
from gradescope_utils.autograder_utils.decorators import weight, number

import harness

BODY = "xmin:812\nxmax:817\nxcnt:2\nxip:812\nxip:815\nsof:0\nsxcnt:0\nrec:0\n"


class TestSnapshot(unittest.TestCase):

    @weight(2)
    @number("1.1")
    def test_1_1_import(self):
        """pgh_snapshot_import reads xmin, xmax and the xids in progress"""
        path = harness.write_snapshot("snap11", BODY)
        got = harness.drv("import", path)
        self.assertEqual(got, "ok 812 817 2 812 815",
                         "for the file\n%s\nexpected xmin 812, xmax 817, xcnt 2, xip {812, 815}; "
                         "the driver printed: %s" % (BODY, got))
        got = harness.drv("import", path + ".does-not-exist")
        self.assertTrue(got.startswith("err"),
                        "a file that does not exist must be an error (-1), got: %s" % got)

    @weight(2)
    @number("1.2")
    def test_1_2_in_snapshot(self):
        """pgh_xid_in_snapshot: the two bounds and the list"""
        path = harness.write_snapshot("snap12", BODY)
        xids = [811, 812, 813, 815, 816, 817, 900]
        want = [0, 1, 0, 1, 0, 1, 1]
        got = harness.drv("insnap", path, *xids)
        self.assertEqual(got.split(), [str(w) for w in want],
                         "snapshot xmin 812, xmax 817, xip {812, 815}\n"
                         "xids     %s\nexpected %s (1 = in progress)\ngot      %s"
                         % (xids, want, got))
