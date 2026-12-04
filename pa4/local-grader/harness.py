"""
Shared harness for the PA4 local grader (phase 1).

Compiles the student's two files (pgheap_mvcc.c, pgheap_reader.c) with the
provided ones into a small driver, pa4drv, and runs a stock PostgreSQL server
(the default build of PA2) on a cluster of its own.
"""

import glob
import os
import shutil
import socket
import subprocess

ROOT = os.environ.get("PA4_WORK", "/tmp/pa4-work")
SRC = os.environ.get("PA4_SRC", "")            # .../pa1/src/pgdirect
PG = os.environ.get("PA4_PG", "")              # an installed stock PostgreSQL 18
HERE = os.path.dirname(os.path.abspath(__file__))
PGDATA = os.path.join(ROOT, "pgdata")
DRV = os.path.join(ROOT, "pa4drv")


class BuildError(Exception):
    pass


def _run(cmd, timeout=600, **kw):
    return subprocess.run(cmd, timeout=timeout, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, text=True, errors="replace", **kw)


_built = [None]


def build():
    """Compile pa4drv from the student's tree.  Cached per process."""
    if _built[0] is not None:
        if isinstance(_built[0], Exception):
            raise _built[0]
        return DRV
    try:
        if not os.path.exists(os.path.join(SRC, "pgheap_mvcc.c")):
            raise BuildError("no pgheap_mvcc.c in %s (is the path right?)" % SRC)
        os.makedirs(ROOT, exist_ok=True)
        srcs = sorted(glob.glob(os.path.join(SRC, "pgheap_*.c")))
        r = _run(["gcc", "-std=gnu11", "-O2", "-g", "-I" + SRC, "-o", DRV,
                  os.path.join(HERE, "pa4drv.c")] + srcs)
        if r.returncode != 0:
            raise BuildError("the C files do not compile:\n" + "\n".join(r.stdout.splitlines()[-30:]))
        _built[0] = DRV
        return DRV
    except BuildError as e:
        _built[0] = e
        raise


def drv(*args, timeout=120):
    """Run one check.  Returns stdout; a crash or a hang is reported as text."""
    build()
    try:
        r = subprocess.run([DRV] + [str(a) for a in args], timeout=timeout,
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
                           errors="replace")
    except subprocess.TimeoutExpired:
        return "TIMEOUT after %d s" % timeout
    if r.returncode != 0:
        return "CRASH (exit status %d) %s" % (r.returncode, r.stderr.strip()[-300:])
    return r.stdout.strip()


def write_snapshot(name, body):
    os.makedirs(ROOT, exist_ok=True)
    path = os.path.join(ROOT, name)
    with open(path, "w") as f:
        f.write("vxid:3/28\npid:4242\ndbid:5\niso:2\nro:0\n" + body)
    return path


def _free_port():
    s = socket.socket()
    s.bind(("127.0.0.1", 0))
    p = s.getsockname()[1]
    s.close()
    return p


class Session:
    """One psql process that stays open: a session whose transaction can be
    left open across calls."""

    END = "__PA4_END__"

    def __init__(self, server):
        self.p = subprocess.Popen(
            [os.path.join(PG, "bin", "psql"), "-h", ROOT, "-p", str(server.port),
             "-d", "postgres", "-AtqX", "-v", "ON_ERROR_STOP=0"],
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


class Server:
    """Context manager: a stock PostgreSQL server on a fresh cluster."""

    def __enter__(self):
        if not os.path.exists(os.path.join(PG, "bin", "initdb")):
            raise BuildError("no PostgreSQL install at '%s'. Set PA4_PG, e.g. "
                             "PA4_PG=$PGBASE/pgsql-default" % PG)
        os.makedirs(ROOT, exist_ok=True)
        self.stop()
        shutil.rmtree(PGDATA, ignore_errors=True)
        r = _run([os.path.join(PG, "bin", "initdb"), "-D", PGDATA, "--auth=trust", "--no-sync"])
        if r.returncode != 0:
            raise BuildError("initdb failed:\n" + r.stdout[-1500:])
        self.port = _free_port()
        with open(os.path.join(PGDATA, "postgresql.conf"), "a") as f:
            f.write("\nport = %d\nlisten_addresses = ''\nunix_socket_directories = '%s'\n"
                    "autovacuum = off\ncheckpoint_timeout = 1h\nfsync = off\n"
                    "max_wal_size = 4GB\n" % (self.port, ROOT))
        r = _run([os.path.join(PG, "bin", "pg_ctl"), "-D", PGDATA, "-w", "-l",
                  os.path.join(ROOT, "server.log"), "start"])
        if r.returncode != 0:
            raise BuildError("the server did not start:\n" + r.stdout[-1500:])
        self.sessions = []
        return self

    def session(self):
        s = Session(self)
        self.sessions.append(s)
        return s

    def relpath(self, s, table):
        return os.path.join(PGDATA, s.one("SELECT pg_relation_filepath('%s')" % table))

    def stop(self):
        if os.path.exists(os.path.join(PGDATA, "postmaster.pid")):
            _run([os.path.join(PG, "bin", "pg_ctl"), "-D", PGDATA, "-m", "immediate", "stop"],
                 timeout=60)

    def __exit__(self, *exc):
        for s in getattr(self, "sessions", []):
            s.close()
        self.stop()
        return False
