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
            db.backup(dest, pages=256, progress=check_time)
        with closing(sqlite3.connect(temp.absolute().as_uri()+"?mode=ro", uri=True)) as check:
            check.set_progress_handler(lambda: int(time.monotonic() >= deadline), 10000)
            check.execute("PRAGMA trusted_schema=OFF")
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
