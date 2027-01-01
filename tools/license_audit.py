"""Generate a local source inventory. Never infer redistribution approval."""
import argparse
import datetime
import hashlib
import json
from pathlib import Path
import re
import uuid

root = Path(__file__).resolve().parents[1]
notice = "0224d97639ad37047d719a5ed5c0acc98de1c58ae63be0c27183dcad1328fc61"

def check(doc):
    ids = [p["SPDXID"] for p in doc["packages"]] + [doc["SPDXID"]]
    if len(ids) != len(set(ids)):
        raise ValueError("Repeated SPDX identifier")
    for edge in doc["relationships"]:
        if edge["spdxElementId"] not in ids or edge["relatedSpdxElement"] not in ids:
            raise ValueError("Unresolved package")
    if hashlib.sha256((root/"licenses/FTXUI.txt").read_bytes()).hexdigest() != notice:
        raise ValueError("Changed FTXUI notice")
    if not all(isinstance(p["copyrightText"],str) for p in doc["packages"]):
        raise ValueError("Invalid copyright field")
    if not all(p.get("licenseConcluded") and p.get("licenseDeclared") for p in doc["packages"]):
        raise ValueError("Missing review status")

def generate():
    doc = json.loads((root/"tools/runtime.spdx.json").read_text())
    doc["creationInfo"] = dict(creators=["Tool: CMST-license-audit-1"], created=datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"))
    doc["name"] = "CMST-0.1.0-development-source-inventory"
    doc["comment"] = "Runtime review snapshot plus Qt source candidates. Inclusion in a binary is unverified."
    for module in ("QtBase","QtSvg"):
        tree = root/".tools"/(module.lower()+"-dev")
        config = (tree/".cmake.conf").read_text()
        if 'set(QT_REPO_MODULE_VERSION "6.14.0")' not in config or '"alpha1"' not in config:
            raise ValueError("Qt review required")
        files = sorted((tree/"src").rglob("qt_attribution.json"))
        if not files and module=="QtBase":
            raise ValueError("Missing third-party metadata")
        for path in files:
            # Some upstream descriptions contain literal line breaks.
            records = json.loads(path.read_text(), strict=False)
            for entry in records if isinstance(records,list) else [records]:
                ref = "SPDXRef-"+module+"-"+re.sub("[^A-Za-z0-9.-]", "-",entry["Id"])
                evidence = str(path.relative_to(tree))+" SHA256 "+hashlib.sha256(path.read_bytes()).hexdigest()
                copyright_text = entry.get("Copyright") or "NOASSERTION"
                if isinstance(copyright_text,list):
                    copyright_text="\n".join(copyright_text)
                doc["packages"].append(dict(SPDXID=ref, name=entry["Name"],
                    versionInfo=str(entry.get("Version") or "NOASSERTION"), filesAnalyzed=False,
                    downloadLocation="NOASSERTION", copyrightText=copyright_text,
                    licenseDeclared="NOASSERTION",licenseConcluded="NOASSERTION",
                    comment=f"Source candidate only. Upstream declaration {entry.get('LicenseId','unknown')}. {evidence}"))
                doc["relationships"].append(dict(spdxElementId="SPDXRef-"+module,relationshipType="OTHER",
                    relatedSpdxElement=ref,comment="Listed in source attribution metadata. Linkage unverified."))
    doc["documentNamespace"]="https://spdx.org/spdxdocs/cmst-"+str(uuid.uuid5(uuid.NAMESPACE_URL,json.dumps(doc,sort_keys=True)))
    check(doc)
    return doc

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--generate",action="store_true")
    parser.add_argument("--release",action="store_true")
    args = parser.parse_args()
    target = root/"sbom.spdx.json"
    if args.generate:
        target.write_text(json.dumps(generate(),indent=2,ensure_ascii=False)+"\n")
    doc=json.loads(target.read_text())
    check(doc)
    pending=[p for p in doc["packages"] if p["licenseConcluded"]=="NOASSERTION"]
    print(len(doc["packages"]),"packages including source candidates,",len(pending),"unresolved")
    if args.release and (pending or "pending owner approval" in (root/"LICENSE").read_text()):
        raise SystemExit("Release blocked by unresolved license review")
