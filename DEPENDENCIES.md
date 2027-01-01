# Dependency and asset inventory

Observed in the local ARM64 Release build on 2027-01-01. This inventory includes the terminal and the optional local dashboard. CI, the Python backup utility, installers and legacy build directories are outside the binary SBOM.

| Component | Evidence | Review |
|---|---|---|
| FTXUI 5.0.0 | Static component, dom and screen libraries. Clean local [v5.0.0 checkout](https://github.com/ArthurSonzogni/FTXUI/tree/cdf28903a7781f97ba94d30b79c3a4b0c97ccce7) at cdf28903a7781f97ba94d30b79c3a4b0c97ccce7 | MIT with embedded AHEasing under WTFPL v2. Compared upstream LICENSE with [bundled notice](licenses/FTXUI.txt) byte for byte. SHA-256 0224d97639ad37047d719a5ed5c0acc98de1c58ae63be0c27183dcad1328fc61. CMake checks notice equality for source builds. |
| SQLite 3.54.0 | sqlite3_libversion and otool identify the macOS runtime | [Upstream public domain dedication](https://www.sqlite.org/copyright.html). Apple build changes and system terms remain unreviewed. |
| macOS 27.3.1, SDK 27.3 | Foundation, CoreFoundation, CoreWLAN, Network, libc++, libSystem and libobjc from the OS | Dynamic system components. No SDK redistribution. Individual Apple license review pending. |
| Build and tests | Apple Clang 21.0.0, CMake 4.5.2, shell scripts, Python 3 and optional Fish | External tools. Python backup uses the standard library and its own SQLite binding. Toolchain, Gitleaks and Actions transitive review pending. |
| AHEasing | Easing functions from the pinned FTXUI animation.cpp. Confirmed QuadraticIn and CubicOut symbols with nm | [WTFPL version 2](https://spdx.org/licenses/WTFPL.html). Retain [Auerhaus notice](licenses/AHEasing.txt). |
| Installer | Pip, an original ASCII fish created for CMST. Wide, standard and compact drawings in installer/wide.txt, installer/radio.txt and installer/compact.txt | GPL-3.0-only with CMST. No external font or image asset. |

## Rebuild and provenance

Use an existing reviewed FTXUI checkout. Confirm the Git revision and clean tree first. CI selects the observed commit. Matching license hashes alone do not authenticate source. CMake requires the pinned clean Git checkout or its exact, hash-verified source snapshot. The unverified installed-package fallback is disabled.

```sh
git -C "$FTXUI_SOURCE" rev-parse HEAD
git -C "$FTXUI_SOURCE" status --porcelain
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DFTXUI_SOURCE="$FTXUI_SOURCE"
cmake --build build -j4
ctest --test-dir build --output-on-failure
otool -L build/cmst
```

The [SPDX 2.3 inventory](sbom.spdx.json) covers the reviewed runtime snapshot and candidate Qt source attributions. No independent signature, vulnerability scan, full transitive audit, bit-for-bit reproducibility test or distribution clearance is claimed. No FFTW, HDF5, SNMP or new network SDK was added. Review exact versions and license obligations before introducing them. Original CMST work is licensed under [GPL-3.0-only](LICENSE).

## Optional Qt dashboard

The existing local qtbase-dev and qtsvg-dev source configurations both declare 6.14.0 alpha1. The generated Core and Gui version headers report 6.14.0. CMake requires that numeric version for this opt-in development build. No new Qt installation was performed. The local source snapshots have no verifiable upstream Git revision. Do not ship these frameworks.

Checked the SPDX declarations in qobject.cpp, qdbusconnection.cpp, qpainter.cpp, qwidget.cpp, qsvggenerator.cpp, qcocoaintegration.mm and qoffscreenintegration.cpp. These declare commercial, LGPL-3.0-only, GPL-2.0-only or GPL-3.0-only options. The [LGPL](licenses/LGPL-3.0-only.txt) and [GPL](licenses/GPL-3.0-only.txt) texts from the local Qt tree are included for reference. They do not assign a license to CMST. See [Qt licensing](https://doc.qt.io/qt-6/licensing.html) for module-specific requirements.

Reviewed use of dynamically loaded local Core, Gui, DBus, Widgets, SVG and platform components. The GUI uses SVG generation only and accepts no imported SVG or executable UI content. The JSON topology reader checks sizes, syntax, references and allowed fields. Source provenance, security patch status, third-party components, plugin search paths on another host and complete module obligations require independent review. No alpha framework is included in the terminal ZIP.

## GPL version 3 compatibility review

**Terminal.** The release linker command includes FTXUI component, DOM and screen archives. The [MIT grant](licenses/FTXUI.txt) permits redistribution with its notice. The embedded easing functions carry their own permissive terms. No conflict was identified in those two grants. Preserve both notices and provide the complete corresponding source for the exact executable, including the pinned FTXUI source, build scripts and any changes. The packaging script stages both trees and builds the executable from those sources.

**System libraries.** On this Mac, `otool -L build/cmst` showed only system paths under /usr/lib and /System/Library. SQLite is supplied by macOS. Do not apply the [upstream dedication](https://www.sqlite.org/copyright.html) to every Apple change. Confirm the [GPL system library definition and source obligations](https://spdx.org/licenses/GPL-3.0-only.html) for the actual target and distribution method. No Apple binaries are included in the repository.

**Dashboard.** The sampled source headers offer GPL version 3, a compatible option for CMST where it applies. The inspected QtGui framework links QtDBus. QtWidgets and QtSvg use QtGui and QtCore. Cocoa and offscreen plugins use QtGui and QtCore. Framework imports were inspected with otool. The local alpha builds lack verified upstream revisions. Complete source correspondence and runtime plugin selection cannot be established from these snapshots.

The following directories had compiled objects under build-qtbase. These are build inputs to investigate before shipping Qt. Object presence does not prove final linkage.

| Source and version | Compatibility decision |
|---|---|
| double-conversion 3.4.0 | BSD-3-Clause. Preserve terms and attribution. |
| FreeType 2.15.0 | Exclude the GPL-2.0-only option for a GPL-3.0-only combination. Review the [FreeType License](https://freetype.org/license.html) route, documentation credit and embedded zlib, BDF and PCF notices. |
| HarfBuzz 15.2.0 and MD4C 0.6.0 | MIT declarations. Preserve copyright and permission notices. |
| libpng 1.6.59 | Retain both generations of PNG notices and identify changes. |
| PCRE2 10.50 | Preserve the BSD terms and JIT notice. Avoid relying on a binary exception without verifying its scope. |

Qt's smooth scaling includes work by Daniel M. Duley based on Imlib2. Preserve both notices for any bundled copy. The Qt Test Valgrind headers have a metadata discrepancy. The BSD-4-Clause label suggests an advertising condition, while the local text makes acknowledgment optional. Qt Test was absent from the inspected application links. Keep these headers outside the distribution pending reconciliation.

## Inventory and release checks

Run `python3 -I tools/license_audit.py` to check the inventory, required relationships, project grant and license hashes. Use `--generate` with the matching local Qt trees to refresh [the SPDX inventory](sbom.spdx.json). Its seven base entries come from tools/runtime.spdx.json. Review them against new binaries whenever dependencies change.

The generator screened 86 source candidates from 75 Qt Base attribution files. There were no Qt SVG attribution files under src. It hashed the referenced license files for 75 candidates and retained the declarations for 11 without separate files. The individual licenseComments record review conditions. For example, [Apache 2.0 permits inclusion in GPLv3 works](https://www.apache.org/licenses/GPL-compatibility.html). The public suffix list requires an [MPL secondary license check](https://www.mozilla.org/en-US/MPL/2.0/FAQ/). Unrecognized declarations require manual review.

The project, FTXUI and AHEasing have concluded licenses. Four runtime entries (Apple libraries, system SQLite, Qt Base and Qt SVG) and the 86 source candidates lack final distribution conclusions. These are not 90 known violations. The conservative release check still blocks ZIP creation. Reconcile the actual target, static inputs, runtime plugins, notices and corresponding source before authorizing distribution. Build tools and CI services are outside the application inventory. No security certification or legal clearance is implied.

Old Git history, existing installer launchers and older archives may still contain retired third-party artwork. Regenerate launchers with `./cmst-installer --setup`. Distribute only reviewed snapshots and newly built artifacts.

## Preparing corresponding source

Run `tools/stage-source.sh "$FTXUI_SOURCE" /path/to/new-directory` from a clean checkout. It exports the committed CMST snapshot alongside the pinned FTXUI tree, excluding Git history. The archive build path checks all 273 FTXUI files against a fixed manifest digest before configuring. BUILD.txt contains offline build instructions. For release packaging, export FTXUI_SOURCE in the environment. The packaging script rejects unresolved license reviews before building.

The source staging check does not clear Apple system terms, establish Qt source correspondence or authorize redistribution. Keep the dependency inventory, notices and tested target in sync.

## Source alpha review

The v0.1.0-alpha.1 source snapshot contains CMST code, tests, documentation, scripts, CI configuration, the original Pip text drawings, upstream notices and license texts. The SPDX inventory describes the development environment and potential Qt components. It is not a list of libraries embedded in the source archive.

| Material | Decision for this source snapshot |
|---|---|
| CMST and Pip | Include the [project grant](COPYRIGHT) and the complete [GPL-3.0-only](https://spdx.org/licenses/GPL-3.0-only.html) terms. Preserve the original grant and warranty disclaimer. |
| FTXUI and AHEasing | Include the original [MIT](licenses/FTXUI.txt) and [AHEasing notices](licenses/AHEasing.txt). No implementation or object files from either project are vendored. The build requires the reviewed FTXUI source separately. |
| Qt Base, SVG, plugins and third-party candidates | Include the CMST adapter code, development evidence and reference license texts. No Qt sources, frameworks, plugins, fonts or third-party implementations are supplied. The 86 metadata candidates remain subject to review if included in a future bundle. |
| SQLite, Apple SDK and frameworks | No runtime, headers from the SDK or database files are distributed. Builders use their local development environment. |
| Build and CI tools | Build recipes reference external tools. No GitHub Action, Python runtime, compiler, scanner or Homebrew package is supplied. |

For the reviewed source scope, no additional third-party implementation was identified in the publication tree. This conclusion does not clear any future binary bundle. The independent binary release check remains fail-closed.
