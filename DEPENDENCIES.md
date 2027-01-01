# Dependency and asset inventory

Observed in the local ARM64 Release build on 2027-01-01. This inventory includes the terminal and the optional local dashboard. CI, the Python backup utility, installers and legacy build directories are outside the binary SBOM.

| Component | Evidence | Review |
|---|---|---|
| FTXUI 5.0.0 | Static component, dom and screen libraries. Clean local [v5.0.0 checkout](https://github.com/ArthurSonzogni/FTXUI/tree/cdf28903a7781f97ba94d30b79c3a4b0c97ccce7) at cdf28903a7781f97ba94d30b79c3a4b0c97ccce7 | MIT. Compared upstream LICENSE with [bundled notice](licenses/FTXUI.txt) byte for byte. SHA-256 0224d97639ad37047d719a5ed5c0acc98de1c58ae63be0c27183dcad1328fc61. CMake checks notice equality for source builds. |
| SQLite 3.54.0 | sqlite3_libversion and otool identify the macOS runtime | [Upstream public domain dedication](https://www.sqlite.org/copyright.html). Apple build changes and system terms remain unreviewed. |
| macOS 27.3.1, SDK 27.3 | Foundation, CoreFoundation, CoreWLAN, Network, libc++, libSystem and libobjc from the OS | Dynamic system components. No SDK redistribution. Individual Apple license review pending. |
| Build and tests | Apple Clang 21.0.0, CMake 4.5.2, shell scripts, Python 3 and optional Fish | External tools. Python backup uses the standard library and its own SQLite binding. Toolchain, Gitleaks and Actions transitive review pending. |
| Installer | User-provided character artwork and derived smaller rendition | Redistribution rights unknown. Release blocked. |

## Rebuild and provenance

Use an existing reviewed FTXUI checkout. Confirm the Git revision and clean tree first. CI selects the observed commit. Matching license hashes alone do not authenticate source. CMake now requires the pinned clean Git checkout. The unverified installed-package fallback is disabled.

```sh
git -C "$FTXUI_SOURCE" rev-parse HEAD
git -C "$FTXUI_SOURCE" status --porcelain
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DFTXUI_SOURCE="$FTXUI_SOURCE"
cmake --build build -j4
ctest --test-dir build --output-on-failure
otool -L build/cmst
```

The [SPDX 2.3 inventory](sbom.spdx.json) covers the reviewed runtime snapshot and candidate Qt source attributions. No independent signature, vulnerability scan, full transitive audit, bit-for-bit reproducibility test or distribution clearance is claimed. No FFTW, HDF5, SNMP or new network SDK was added. Review exact versions and license obligations before introducing them. GPL-3.0-only remains a proposal.

## Optional Qt dashboard

The existing local qtbase-dev and qtsvg-dev source configurations both declare 6.14.0 alpha1. The generated Core and Gui version headers report 6.14.0. CMake requires that numeric version for this opt-in development build. No new Qt installation was performed. The local source snapshots have no verifiable upstream Git revision. Do not ship these frameworks.

Checked the SPDX declarations in qobject.cpp, qpainter.cpp, qwidget.cpp, qsvggenerator.cpp, qcocoaintegration.mm and qoffscreenintegration.cpp. These declare commercial, LGPL-3.0-only, GPL-2.0-only or GPL-3.0-only options. The [LGPL](licenses/LGPL-3.0-only.txt) and [GPL](licenses/GPL-3.0-only.txt) texts from the local Qt tree are included for reference. They do not assign a license to CMST. See [Qt licensing](https://doc.qt.io/qt-6/licensing.html) for module-specific requirements.

Reviewed use of dynamically loaded local Core, Gui, Widgets, SVG and platform components. The GUI uses SVG generation only and accepts no imported SVG or executable UI content. The JSON topology reader checks sizes, syntax, references and allowed fields. Source provenance, security patch status, third-party components, plugin search paths on another host and complete module obligations require independent review. No alpha framework is included in the terminal ZIP.

The local installer retains the provided character artwork. The terminal development package uses installer/radio.txt instead. Never distribute source history or older archives containing uncleared art.

## License inventory workflow

Run `python3 -I tools/license_audit.py` for basic structural and notice checks. Regenerate with `--generate` only with the matching local Qt source trees present. The six reviewed runtime entries come from `tools/runtime.spdx.json`. Update them against the actual binaries when dependencies change. The generator records attribution-file hashes and upstream declarations from 75 qtbase source metadata files. No corresponding metadata files were found in the qtsvg source directory. The 86 source entries may include unused platforms and alternatives. Their license comments are evidence for review, not a linkage determination.

The packaging script invokes `--release`. The current inventory has 91 unresolved conclusions among 92 entries including CMST. Only FTXUI has a concluded license. Before distribution, reconcile candidates against binary links, static build inputs and loaded plugins, review license texts and notices, establish asset permissions and complete the separate toolchain, system and security reviews. Passing the script alone cannot grant distribution rights.
