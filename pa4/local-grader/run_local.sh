#!/usr/bin/env bash
# Local runner for PA4.
#   ./run_local.sh            # phase 1 (Step 4-1, 4-2)
#   ./run_local.sh phase2     # phase 2 (Step 4-3, 4-4)
#   ./run_local.sh all
#
# Phase 1 uses ../duckdb-ext/src/pgdirect (PA4_SRC) and a stock PostgreSQL:
# the default build of PA2 ($PGBASE/pgsql-default, or PA4_PG=<install dir>).
# Phase 2 also builds your PostgreSQL tree, ../PostgreSQL/postgres-18
# (PA4_PGSRC), in both configurations, as the PA3 local grader does.
set -uo pipefail
cd "$(dirname "$0")"
case "${1:-phase1}" in
    phase1|1) export PA4_PHASE=1 ;;
    phase2|2) export PA4_PHASE=2 ;;
    all)      export PA4_PHASE=all ;;
    *) echo "usage: run_local.sh [phase1|phase2|all]"; exit 2 ;;
esac
export PA4_SRC="$(cd "${PA4_SRC:-../duckdb-ext/src/pgdirect}" && pwd)"
export PA4_PG="${PA4_PG:-${PGBASE:-}/pgsql-default}"
export PA4_PGSRC="${PA4_PGSRC:-$(cd ../PostgreSQL/postgres-18 2>/dev/null && pwd)}"
export PA4_WORK="${PA4_WORK:-/tmp/pa4-work}"
export PA4_RESULTS="${PA4_RESULTS:-$PA4_WORK/results.json}"
mkdir -p "$PA4_WORK"
python3 run_tests.py
python3 - "$PA4_RESULTS" <<'PY'
import json, sys
r = json.load(open(sys.argv[1]))
total = earned = 0.0
for t in r.get("tests", []):
    got, mx = t.get("score", 0.0), t.get("max_score", 0.0)
    earned += got; total += mx
    print("%-6s %-62s %5.1f / %-5.1f" % (t.get("number", ""), t.get("name", "")[:62], got, mx))
    if t.get("status") == "failed" and t.get("output"):
        print("       " + t["output"].strip().replace("\n", "\n       ")[:1500])
    elif (t.get("output") or "").startswith("note:"):
        print("       " + t["output"].strip().splitlines()[0])
print("-" * 84)
print("%-69s %5.1f / %-5.1f" % ("TOTAL", earned, total))
PY
