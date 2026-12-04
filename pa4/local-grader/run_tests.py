#!/usr/bin/env python3
"""Run the suite and write results.json.  Test numbers are <step>.<item>:
1.x is Step 4-1, 2.x is Step 4-2 (phase 1, tests/test_0*.py); 3.x is Step 4-3,
4.x is Step 4-4 (phase 2, tests/test_1*.py).  PA4_PHASE = 1, 2 or all."""
import json
import os
import sys
import unittest

from gradescope_utils.autograder_utils.json_test_runner import JSONTestRunner

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))


def number_key(number):
    try:
        return tuple(int(x) for x in str(number).split("."))
    except ValueError:
        return (99,)


if __name__ == "__main__":
    out = os.environ.get("PA4_RESULTS", "/autograder/results/results.json")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w") as f:
        JSONTestRunner(visibility="visible", stream=f).run(
            unittest.defaultTestLoader.discover(
                "tests", pattern={"1": "test_0*.py", "2": "test_1*.py"}.get(
                    os.environ.get("PA4_PHASE", "1"), "test_*.py")))
    with open(out) as f:
        data = json.load(f)
    data.get("tests", []).sort(key=lambda t: number_key(t.get("number", "")))
    with open(out, "w") as f:
        json.dump(data, f, indent=2)
