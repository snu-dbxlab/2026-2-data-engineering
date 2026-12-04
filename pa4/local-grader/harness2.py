"""
Harness for the phase 2 items of the PA4 local grader.

The PostgreSQL side is the harness of the PA3 local grader (../../pa3/
local-grader/harness.py): it builds both configurations of your tree, creates
a cluster with the default build and runs the snudbx server.  The builds are
shared with the PA3 local grader (PA3_WORK, /tmp/pa3-work), so an unchanged
tree is not built twice.  The reading side is pa4drv (harness.py): your
pgheap_mvcc.c and pgheap_reader.c, with page locks.
"""

import fcntl
import importlib.util
import os
import shutil
import struct
import subprocess
import time

import harness

HERE = os.path.dirname(os.path.abspath(__file__))
os.environ.setdefault("PA3_WORK", "/tmp/pa3-work")
os.environ["PA3_SRC"] = os.environ.get("PA4_PGSRC", "")

_spec = importlib.util.spec_from_file_location(
    "pa3_harness", os.path.join(HERE, "..", "..", "pa3", "local-grader", "harness.py"))
pg = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(pg)

BuildError = pg.BuildError
PGDATA = pg.PGDATA
SETTINGS = {"shared_buffers": "16MB", "buffer_pools": "3", "fsync": "off",
            "max_wal_size": "4GB"}

_fresh = [False]


def server():
    """A snudbx server.  The first one of a run starts on a new cluster."""
    if not os.environ.get("PA4_PGSRC"):
        raise BuildError("no PostgreSQL source tree: set PA4_PGSRC "
                         "(default ../PostgreSQL/postgres-18)")
    pg.build("default")
    pg.build("snudbx")
    if not _fresh[0]:
        pg.stop_server("snudbx")
        shutil.rmtree(PGDATA, ignore_errors=True)
        _fresh[0] = True
    return pg.Server("snudbx", SETTINGS)


class Session:
    """One psql process that stays open, so that its transaction can too."""

    END = "__PA4_END__"

    def __init__(self):
        self.p = subprocess.Popen(
            [os.path.join(pg.INST["snudbx"], "bin", "psql"), "-p", str(pg.port()),
             "-U", "postgres", "-d", "postgres", "-AtqX", "-v", "ON_ERROR_STOP=0"],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)

    def sql(self, query):
        self.p.stdin.write(query.rstrip(";") + ";\n\\echo " + self.END + "\n")
        self.p.stdin.flush()
        out = []
        for line in self.p.stdout:
            line = line.rstrip("\n")
            if line == self.END:
                break
            out.append(line)
        return out

    def one(self, query):
        out = self.sql(query)
        return out[-1] if out else ""

    def close(self):
        try:
            self.p.stdin.close()
            self.p.wait(timeout=10)
        except Exception:
            self.p.kill()


def seal(s):
    """Fill the active pool until one more seal has happened.  Returns the
    generation of that seal's snapshot (snudbx_generation() before it)."""
    s.sql("CREATE TABLE IF NOT EXISTS pa4_fill(id int, pad text)")
    g = int(s.sql("SELECT snudbx_generation()"))
    for _ in range(400):
        s.sql("INSERT INTO pa4_fill SELECT g, repeat('x', 400) FROM generate_series(1, 400) g")
        if int(s.sql("SELECT snudbx_generation()")) != g:
            return g
    raise RuntimeError("no seal after 160000 rows: is shared_buffers 16MB?")


def published(s):
    out = s.sql("SELECT snudbx_published_generation()")
    return int(out) if out else None


def wait_published(s, generation, seconds=15.0):
    """Wait until the snapshot of `generation` (or a later one) is published."""
    end = time.time() + seconds
    while time.time() < end:
        p = published(s)
        if p is not None and p >= generation:
            return p
        time.sleep(0.1)
    return published(s)


def scan(s, table, token):
    """Read table (id int, v int) from its file with a snapshot of pg_snapshots,
    as DuckDB does.  Returns (count, sum of v) or the error text."""
    rel = os.path.join(PGDATA, s.sql("SELECT pg_relation_filepath('%s')" % table))
    node = s.sql("SELECT relfilenode FROM pg_class WHERE relname = '%s'" % table)
    out = harness.drv("scan", PGDATA, rel, os.path.join(PGDATA, "pg_snapshots", token), node)
    if out.startswith(("err", "CRASH", "TIMEOUT")):
        return out[:300]
    rows = [l.split("|") for l in out.split()]
    return (len(rows), sum(int(r[1]) for r in rows))


F_OFD_SETLK = 37
LOCK_FILE = "snudbx_page_lock"


def page_lock(fd, how, relfilenode, block):
    """how: fcntl.F_RDLCK, F_WRLCK or F_UNLCK on the byte of one block."""
    fcntl.fcntl(fd, F_OFD_SETLK, struct.pack(
        "hhqqixxxx", how, 0, ((relfilenode & 0x7FFFFFFF) << 32) | block, 1, 0))
