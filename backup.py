"""Create one verified, private CMST snapshot per local calendar day."""
import datetime
import os
from pathlib import Path
import sqlite3
import stat
import sys
import tempfile
import time
from contextlib import closing

# Match the core schema. Extension tables can be absent on older v2 installs.
required = {
    "prefs": "key value", "logs": "utc message", "profiles": "key utc mean sd",
    "sessions": "id utc mode origin", "samples": "session utc ms dbm device channel band ema variance",
    "events": "session utc state score duration_ms ended_utc",
}

extensions = {
    "traffic_samples": "series utc elapsed dt down up received sent",
    "calibration_details": "key variance hz duration_ms count",
}

def verify_schema(db):
    if db.execute("PRAGMA user_version").fetchone()[0] not in (2, 3):
        raise ValueError("Unrecognized CMST schema version")
    tables = {row[0] for row in db.execute("SELECT name FROM sqlite_master WHERE type='table'")}
    for table, fields in {**required, **extensions}.items():
        if table in extensions and table not in tables:
            continue
        columns = {row[1] for row in db.execute(f"PRAGMA table_info({table})")}
        if table not in tables or not set(fields.split()) <= columns:
            raise ValueError("Incomplete CMST schema")

def snapshot(source, folder):
    os.umask(0o077)
    folder.mkdir(mode=0o700, exist_ok=True)
    for path, kind in ((source.parent, stat.S_ISDIR), (source, stat.S_ISREG),
                       (folder, stat.S_ISDIR)):
        info = path.lstat()
        if (not kind(info.st_mode) or info.st_uid != os.getuid()
                or (path == source and info.st_nlink != 1) or info.st_mode & 0o077):
            raise ValueError("Unsafe permissions")
    today = datetime.date.today()
    target = folder / f"cmst-{today}.sqlite3"
    with tempfile.TemporaryDirectory(dir=folder) as work:
        temp = Path(work) / "snapshot"
        with closing(sqlite3.connect(source.absolute().as_uri()+"?mode=ro", uri=True)) as db, \
             closing(sqlite3.connect(temp)) as dest:
            deadline = time.monotonic() + 120
            def check_time(*_):
                if time.monotonic() >= deadline:
                    raise TimeoutError("Snapshot timed out")
            db.execute("PRAGMA trusted_schema=OFF")
            verify_schema(db)
            db.backup(dest, pages=256, progress=check_time)
        with closing(sqlite3.connect(temp.absolute().as_uri()+"?mode=ro", uri=True)) as check:
            check.set_progress_handler(lambda: int(time.monotonic() >= deadline), 10000)
            check.execute("PRAGMA trusted_schema=OFF")
            verify_schema(check)
            if target.exists():
                names = {r[0] for r in check.execute("SELECT name FROM sqlite_master WHERE type='table'")}
                if not any(check.execute(f"SELECT 1 FROM {name} LIMIT 1").fetchone()
                           for name in (*required, *extensions) if name in names):
                    raise ValueError("Refusing to replace a snapshot with an empty database")
            if (check.execute("PRAGMA integrity_check(1)").fetchone() != ("ok",)
                    or check.execute("PRAGMA foreign_key_check").fetchone() is not None):
                raise ValueError("Snapshot verification failed")
            check_time()
        os.replace(temp, target)
    for path in folder.glob("cmst-????-??-??.sqlite3"):
        try:
            day = datetime.date.fromisoformat(path.stem[5:])
        except ValueError:
            continue
        if (today-day).days >= 7 and path.is_file() and not path.is_symlink():
            path.unlink()

if __name__ == "__main__":
    try:
        snapshot(Path.home() / "Library/Application Support/CMST/cmst.sqlite3",
                 Path.home() / "Library/Application Support/CMST/backups")
    except (OSError, ValueError, sqlite3.Error):
        sys.exit("CMST backup failed. Check database, permissions and disk space.")
    print("CMST backup verified.")
