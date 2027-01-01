import datetime
from pathlib import Path
import runpy
import sqlite3
import tempfile
from contextlib import closing

snapshot = runpy.run_path(str(Path(__file__).resolve().parents[1] / "backup.py"))["snapshot"]
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    source = root / "test.sqlite3"
    folder = root / "copies"
    with closing(sqlite3.connect(source)) as db:
        source.chmod(0o600)
        db.execute("PRAGMA journal_mode=WAL")
        db.execute("CREATE TABLE samples(value INTEGER)")
        db.execute("INSERT INTO samples VALUES(17)")
        db.commit()
        snapshot(source, folder)
        old = folder / "cmst-2000-01-01.sqlite3"
        old.touch()
        snapshot(source, folder)
        assert not old.exists()
        copy = folder / f"cmst-{datetime.date.today()}.sqlite3"
        assert copy.stat().st_mode & 0o777 == 0o600
        with closing(sqlite3.connect(copy)) as restored:
            assert restored.execute("SELECT value FROM samples").fetchall() == [(17,)]
        previous = copy.read_bytes()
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
