# Contributing to CMST

Read [the security policy](SECURITY_POLICY.md) before changing acquisition, storage or permissions. Report sensitive issues using [SECURITY.md](SECURITY.md). Use synthetic examples in issues and tests.

Start from a fresh clone of the private GitHub repository. Create a feature branch from main. Follow the pinned FTXUI checkout and build steps in [DEPENDENCIES.md](DEPENDENCIES.md). Use the optional Qt dashboard only with the reviewed local development prerequisites.

Run these checks from the project root on macOS.

```sh
cmake --build build -j4
ctest --test-dir build --output-on-failure
python3 -I tests/installer.py .
python3 -I tools/license_audit.py
git diff --check
```

Use an isolated CMST_HOME for manual tests. Never request real credentials or attach raw recordings. Mark simulation and replay clearly. Describe which hardware checks you actually ran and obtain consent before live monitoring.

Keep each change focused. Add a regression test and update CHANGELOG.md. Inspect staged files before committing. Submit a pull request with test results and remaining risks. Preserve contributor notices and include only work you can contribute under the [project license](LICENSE). Do not publish packages while release checks are blocked.
