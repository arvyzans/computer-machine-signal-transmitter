"""Exercise the release gate without changing the working tree."""
import copy
import json
from pathlib import Path
import runpy
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
script = root/"tools/license_audit.py"
audit = runpy.run_path(str(script))
doc = json.loads((root/"sbom.spdx.json").read_text())
audit["check"](doc)
for key in ("licenseConcluded","licenseDeclared"):
    changed = copy.deepcopy(doc)
    changed["packages"][0][key] = "MIT"
    try:
        audit["check"](changed)
    except ValueError:
        pass
    else:
        raise AssertionError("Changed license was accepted")
assert "Block" in audit["screen"]("BSD-4-Clause")
assert "Hold" in audit["screen"]("unreviewed")
assert "Exclude GPL-2.0-only" in audit["screen"]("FTL OR GPL-2.0-only")
result = subprocess.run([sys.executable,"-I",str(script),"--release"],capture_output=True,text=True)
assert result.returncode == 1 and "Release blocked by unresolved license review" in result.stderr
for file,width,height in [("wide.txt",68,26),("radio.txt",44,22),("compact.txt",33,15)]:
    lines = (root/"installer"/file).read_text().splitlines()
    assert len(lines)<=height and max(map(len,lines))<=width
    assert all(line.isascii() and line.isprintable() for line in lines)
    assert "PIP" in "".join(lines).replace(" ","")
