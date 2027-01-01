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

# Review decisions for the declarations in the pinned Qt source snapshot.
# They describe conditions on use, not the license of a shipped binary.
permissive = {
    "MIT", "BSD-2-Clause", "BSD-3-Clause", "Zlib", "BSL-1.0", "HPND",
    "Apache-2.0", "CC0-1.0", "MIT AND MIT-open-group", "Unicode-3.0",
    "CC0-1.0 OR Apache-2.0", "Apache-2.0 OR MIT", "X11 AND HPND",
    "Libpng AND libpng-2.0", "blessing", "HPND-sell-variant",
}
conditional = {
    "LicenseRef-ICC-License": "Keep the sRGB profile unchanged or remove original identification on modification.",
    "IJG AND BSD-3-Clause": "Preserve both notices, IJG acknowledgment and modification records.",
    "LicenseRef-SHA1-Public-Domain": "Public domain claimed in metadata. Verify against source.",
    "Bitstream-Vera": "WebAssembly font. Check font bundling, naming and modification conditions.",
    "LicenseRef-Lcs-Telegraphics": "Windows only. Exclude from macOS distribution.",
    "BSD-2-Clause AND Imlib2": "Preserve both notices and document Imlib2 use.",
    "FTL OR GPL-2.0-only": "Review FTL attribution route. Exclude GPL-2.0-only option.",
    "AFL-2.1 OR GPL-2.0-or-later": "Use GPL version 3 via the or-later option.",
    "LGPL-2.1-or-later": "Review LGPL source and relinking obligations or GPL conversion.",
    "MPL-2.0": "Check secondary license eligibility and file-level obligations.",
    "GPL-2.0-only WITH Linux-syscall-note": "Check exception scope and target platform.",
    "BSD-4-Clause": "Block advertising clause pending exclusion or an applicable waiver.",
    "LicenseRef-BSD-3-Clause-with-PCRE2-Binary-Like-Packages-Exception":
        "Preserve full PCRE2 notices. Do not assume the binary exception applies.",
}
def screen(expression):
    if expression in permissive:
        return "Permissive route. Preserve applicable notices and conditions."
    return conditional.get(expression, "Hold for component-specific terms review.")

def check(doc):
    ids = [p["SPDXID"] for p in doc["packages"]] + [doc["SPDXID"]]
    if len(ids) != len(set(ids)):
        raise ValueError("Repeated SPDX identifier")
    for edge in doc["relationships"]:
        if edge["spdxElementId"] not in ids or edge["relatedSpdxElement"] not in ids:
            raise ValueError("Unresolved package")
    if hashlib.sha256((root/"licenses/FTXUI.txt").read_bytes()).hexdigest() != notice:
        raise ValueError("Changed FTXUI notice")
    for filename,expected in {
        "LICENSE":"8ceb4b9ee5adedde47b31e975c1d90c73ad27b6b165a1dcd80c7c545eb65b903",
        "licenses/AHEasing.txt":"4c567fbf91ca5da41bff1de6fbe486504f83dd2948c3ed2d3a9b92b3ce87897c",
    }.items():
        if hashlib.sha256((root/filename).read_bytes()).hexdigest()!=expected:
            raise ValueError("Changed license text in "+filename)
    if (root/"LICENSE").read_bytes()!=(root/"licenses/GPL-3.0-only.txt").read_bytes():
        raise ValueError("GPL copies disagree")
    if "SPDX-License-Identifier: GPL-3.0-only" not in (root/"COPYRIGHT").read_text():
        raise ValueError("Missing CMST grant")
    packages={p["SPDXID"]:p for p in doc["packages"]}
    snapshot=json.loads((root/"tools/runtime.spdx.json").read_text())
    if any(packages.get(p["SPDXID"])!=p for p in snapshot["packages"]):
        raise ValueError("Runtime snapshot and inventory differ")
    if any(e not in doc["relationships"] for e in snapshot["relationships"]):
        raise ValueError("Missing runtime relationship")
    for name,license_id in (("CMST","GPL-3.0-only"),("FTXUI","MIT AND WTFPL"),("AHEasing","WTFPL")):
        if packages["SPDXRef-"+name]["licenseConcluded"]!=license_id:
            raise ValueError("Unexpected license for "+name)
    if not all(isinstance(p["copyrightText"],str) for p in doc["packages"]):
        raise ValueError("Invalid copyright field")
    if not all(p.get("licenseConcluded") and p.get("licenseDeclared") for p in doc["packages"]):
        raise ValueError("Missing review status")

def generate():
    doc = json.loads((root/"tools/runtime.spdx.json").read_text())
    doc["creationInfo"] = dict(creators=["Tool: CMST-license-audit-1"], created=datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"))
    doc["name"] = "CMST-0.1.0-alpha.1-development-source-inventory"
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
                expression=entry["LicenseId"]
                license_paths=entry.get("LicenseFiles",[])
                if entry.get("LicenseFile"):
                    license_paths=[entry["LicenseFile"]]
                if not license_paths:
                    evidence+=". No separate license file specified"
                for license_path in license_paths:
                    source=(path.parent/license_path).resolve()
                    if not source.is_relative_to(tree.resolve()):
                        raise ValueError("License path outside reviewed source")
                    evidence+=". License file "+str(source.relative_to(tree.resolve()))+" SHA256 "+hashlib.sha256(source.read_bytes()).hexdigest()
                copyright_text = entry.get("Copyright") or "NOASSERTION"
                if entry.get("CopyrightFile"):
                    source=(path.parent/entry["CopyrightFile"]).resolve()
                    if not source.is_relative_to(tree.resolve()):
                        raise ValueError("Copyright path outside reviewed source")
                    copyright_text=source.read_text().strip()
                review=screen(expression)
                if entry["Id"]=="valgrind" and expression=="BSD-4-Clause":
                    review="Qt Test headers. Metadata conflicts with bundled terms, which request optional acknowledgment. Exclude pending reconciliation."
                if isinstance(copyright_text,list):
                    copyright_text="\n".join(copyright_text)
                doc["packages"].append(dict(SPDXID=ref, name=entry["Name"],
                    versionInfo=str(entry.get("Version") or "NOASSERTION"), filesAnalyzed=False,
                    downloadLocation="NOASSERTION", copyrightText=copyright_text,
                    licenseDeclared=expression if "LicenseRef-" not in expression and entry["Id"]!="valgrind" else "NOASSERTION",
                    licenseConcluded="NOASSERTION",licenseComments=review,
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
    candidates=sum("licenseComments" in p for p in pending)
    print(len(doc["packages"]),"entries,",candidates,"source candidates and",
          len(pending)-candidates,"runtime entries without final license conclusions")
    if args.release and pending:
        raise SystemExit("Release blocked by unresolved license review")
