import datetime
import subprocess
import sys
import os
from pathlib import Path
import runpy
import sqlite3
import tempfile
from contextlib import closing

snapshot = runpy.run_path(str(Path(__file__).resolve().parents[1] / "backup.py"))["snapshot"]
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    source = root / "cmst.sqlite3"
    subprocess.run([sys.argv[1],"status"],env=dict(os.environ,CMST_HOME=str(root)),check=True)
    folder = root / "copies"
    with closing(sqlite3.connect(source)) as db:
        source.chmod(0o600)
        db.execute("PRAGMA journal_mode=WAL")
        db.execute("INSERT INTO sessions(id,utc,mode,origin) VALUES(17,'2027-01-01','simulation','simulation')")
        db.commit()
        snapshot(source, folder)
        old = folder / "cmst-2000-01-01.sqlite3"
        old.touch()
        snapshot(source, folder)
        assert not old.exists()
        copy = folder / f"cmst-{datetime.date.today()}.sqlite3"
        assert copy.stat().st_mode & 0o777 == 0o600
        with closing(sqlite3.connect(copy)) as restored:
            assert restored.execute("SELECT id FROM sessions").fetchall() == [(17,)]
        previous = copy.read_bytes()
        for index,sql in enumerate(("", "PRAGMA user_version=2; CREATE TABLE samples(value)",
                                    "PRAGMA user_version=999; CREATE TABLE prefs(key,value)")):
            broken = root / f"broken{index}.sqlite3"
            with closing(sqlite3.connect(broken)) as bad:
                bad.executescript(sql)
            broken.chmod(0o600)
            try:
                snapshot(broken, folder)
            except ValueError:
                assert copy.read_bytes()==previous
            else:
                raise AssertionError("Replaced a valid backup from an invalid source")
        db.execute("DELETE FROM sessions")
        db.commit()
        try:
            snapshot(source, folder)
        except ValueError:
            assert copy.read_bytes() == previous
        else:
            raise AssertionError("Replaced a snapshot with an empty CMST schema")
        db.execute("INSERT INTO logs VALUES('2027-01-01','test')")
        db.commit()
        db.execute("PRAGMA foreign_keys=OFF")
        db.execute("CREATE TABLE parent(id INTEGER PRIMARY KEY)")
        db.execute("CREATE TABLE child(id INTEGER REFERENCES parent(id))")
        db.execute("INSERT INTO child VALUES(3)")
        db.commit()
        try:
            snapshot(source, folder)
        except ValueError:
            assert copy.read_bytes() == previous
        else:
            raise AssertionError("Replaced a good backup with inconsistent data")
        folder.chmod(0o755)
        try:
            snapshot(source, folder)
        except ValueError:
            pass
        else:
            raise AssertionError("Accepted a shared backup directory")
