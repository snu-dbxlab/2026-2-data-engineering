"""Build gate -- the two submitted files must compile with the provided ones."""

import unittest
from gradescope_utils.autograder_utils.decorators import weight, number

import harness


class TestBuild(unittest.TestCase):

    @weight(0)
    @number("0.1")
    def test_compiles(self):
        """pgheap_mvcc.c and pgheap_reader.c compile with the provided files"""
        try:
            harness.build()
        except harness.BuildError as e:
            self.fail(str(e))
