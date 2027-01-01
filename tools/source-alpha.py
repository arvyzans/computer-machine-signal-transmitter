"""Export a reviewed tree into an unrelated one-commit Git repository."""
import hashlib
import os
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
tag = "v0.1.0-alpha.1"
output = Path(sys.argv[1]).resolve()
public = output/"CMST"
manifest = (root/"tools/alpha-files.txt").read_text().splitlines()
if not manifest or len(set(manifest)) != len(manifest):
    raise SystemExit("Invalid source manifest")
env = {key:value for key,value in os.environ.items() if not key.startswith("GIT_")}
env.update(GIT_CONFIG_GLOBAL=os.devnull, GIT_CONFIG_NOSYSTEM="1")
for role in ("AUTHOR", "COMMITTER"):
    env[f"GIT_{role}_NAME"] = "CMST contributors"
    env[f"GIT_{role}_EMAIL"] = "source@cmst.invalid"
    env[f"GIT_{role}_DATE"] = "2027-01-01T08:36:34Z"

def original(*args):
    return subprocess.check_output([root/"tools/cmst-git",*args],cwd=root,env=env)

def git(*args, data=None):
    return subprocess.check_output(["git","-C",public,*args],env=env,input=data).decode().strip()

files = {}
for line in original("ls-tree","-r","HEAD").decode().splitlines():
    meta, name = line.split("\t",1)
    mode, kind, oid = meta.split()
    files[name] = (mode,kind,oid)
internal = {"AGENTS.md","tools/alpha-files.txt","tools/source-alpha.py"}
if set(files)-internal != set(manifest) or internal.intersection(manifest):
    raise SystemExit("Tracked files changed. Review the source allowlist.")
output.mkdir(mode=0o700)
public.mkdir()
git("init","-q","-b","main")
for name in manifest:
    mode, kind, oid = files[name]
    if kind!="blob" or mode not in {"100644","100755"}:
        raise SystemExit("Unsupported entry: "+name)
    blob=original("cat-file","blob",oid)
    if b"\0" in blob or len(blob)>1024*1024:
        raise SystemExit("Unexpected binary or large file: "+name)
    blob.decode("utf-8")
    if git("hash-object","-w","--stdin",data=blob)!=oid:
        raise SystemExit("Copy mismatch: "+name)
    git("update-index","--add","--cacheinfo",mode,oid,name)
git("checkout-index","-a")
git("commit","-qm","CM Signal Transmitter "+tag+" source preview")
git("tag",tag)
if git("rev-list","--count","--all")!="1" or git("status","--porcelain"):
    raise SystemExit("Unexpected history or file changes")
git("fsck","--full","--strict")
subprocess.run([sys.executable,"-I",public/"tools/license_audit.py"],check=True)
base = "CMST-"+tag
archive=output/(base+"-source.zip")
bundle=output/(base+".bundle")
git("archive","--format=zip","--prefix="+base+"/","--output="+str(archive),tag)
git("bundle","create",str(bundle),"HEAD","refs/heads/main","refs/tags/"+tag)
(output/"SHA256SUMS").write_text("".join(
    hashlib.sha256(f.read_bytes()).hexdigest()+"  "+f.name+"\n" for f in (archive,bundle)))
print(len(manifest),"files",git("rev-parse","HEAD"),git("rev-parse","HEAD^{tree}"))
