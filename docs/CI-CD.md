# CI/CD

This document describes the GitHub Actions pipeline in `.github/workflows/ci.yml`
and the auxiliary workflows (`.github/workflows/coverage.yml`,
`.github/workflows/sanitizers.yml`, `.github/workflows/cleanup.yml`), the
packaging configuration in `cmake/packaging.cmake` and the CI-only Garmin FIT
SDK build helper in `.github/ci/garminfit/`.

## Workflow architecture

The main workflow (`ci.yml`) serves all of its triggers; there is no
duplicated job logic between flows:

| Trigger | Behavior |
| --- | --- |
| Tag `v*` (e.g. `v0.0.2`) | Build + test both platforms, generate the Windows MSI and the Linux tarball, then publish a GitHub Release with the packages attached. |
| `workflow_dispatch` | Manual run; a release is published only when dispatched on a `v*` tag, otherwise the artifacts are attached to the run only. |

Pull requests and branch pushes deliberately do not run the workflow; use a tag
or a manual dispatch to build.

Two verification workflows complement it, both triggered by pushes to
`master` and by `workflow_dispatch` (so their README badges stay fresh), with
the same pinned toolchain setup as `ci.yml`. Both run with a read-only
`contents` token, except `coverage.yml`, which additionally gets
`contents: write` to push its badge commit:

- **`coverage.yml`** — Linux (Ubuntu 26.04, clang), Debug build with
  `ENABLE_TEST_COVERAGE=ON`; runs the suite through the `coverage_target`
  ninja target and exports `lcov.info`. The runner image lacks the coverage
  tools, so the job installs Ubuntu's `llvm` package (its dependency `llvm-21`
  matches the runner's clang 21, keeping the profile format consistent). The
  coverage percentages land in the job summary; the lcov files are uploaded as
  an artifact, and a self-generated badge SVG is committed to the orphan
  `badges` branch (the README serves it via `raw.githubusercontent.com` — no
  Pages, no third-party service). A gate fails the run when production
  coverage drops below 80% (the project standard in `AGENTS.md`).
- **`sanitizers.yml`** — Linux (Ubuntu 26.04, clang), Debug build with
  `ENABLE_SANITIZERS=ON` (ASan/UBSan/LSan for the test binary; Clang only);
  runs the suite through ctest, which injects the strict sanitizer environment
  (`SANITIZER_ENVIRONMENT` in `CMakeLists.txt`), so any detected issue fails
  the job.
- **`cleanup.yml`** — prunes the run history: keeps only the most recent
  completed run of every workflow and deletes all older runs (their logs and
  artifacts go with them; in-progress runs are never touched, and GitHub
  Releases and their assets are independent of runs and unaffected). Runs on
  a weekly schedule, via `workflow_dispatch` (with a `dry_run` preview input)
  and via `workflow_run` when CI, Coverage or Sanitizers complete. Cleanup
  deletes all completed predecessors of itself (the run performing the
  cleanup is the keeper), so its history converges to a single run. It is a
  pure GitHub REST API job (`gh` + `GITHUB_TOKEN`; no checkout, no
  third-party actions) whose only permission grant is `actions: write`.

Jobs:

- **`linux`** — `ubuntu-26.04`, clang, CMake 4.5.2, Ninja, Qt 6.12.1 (via
  `jurplel/install-qt-action`), GarminFit built from the official Garmin SDK
  source (shared library), Release build, `ctest`, install-tree verification
  (`ldd`), CPack TGZ.
- **`windows`** — `windows-2025`, LLVM-MinGW clang (MSYS2 UCRT64 toolchain,
  installed via pacman) + Ninja, Qt 6.12.1 (`win64_mingw` — GCC-built,
  libstdc++ ABI; `win64_llvm_mingw` is libc++-built and its std-crossing
  exports do not link), GarminFit
  built from source (static library), Release build, `ctest`, WiX v3 MSI via
  CPack plus a portable ZIP, and MSI verification by silent install/uninstall
  (embedded GPL-3 license text, Start menu entry, deployed file inventory).
- **`release`** — only for `v*` tags, needs both build jobs, publishes the GitHub
  Release (MSI + tarball + SHA-256 sidecars). Tags containing `-` (e.g.
  `v0.1.0-rc1`) are published as pre-releases.

Security posture:

- The workflow runs with a read-only `contents` token; only the `release` job
  escalates to `contents: write`, and it runs exclusively for `v*` tags, which
  only users with write access can create.
- The workflow runs only for `v*` tags and manual dispatches; pull requests and
  branch pushes never trigger it, so code from forks cannot reach the pipeline
  or its credentials.
- Actions are pinned to commit SHAs (the version is in a trailing comment).
- No credentials or certificates are stored in the repository (see code
  signing below).

## Pinned toolchain and why

| Component | Pin | Reason |
| --- | --- | --- |
| CMake | 4.5.2 (Kitware release download) | `import std` went official in CMake 4.5; matches the local development setup. WorkoutLib requires CMake ≥ 4.4. |
| Ubuntu | 26.04 | `import std` with libstdc++ requires a working `libstdc++.modules.json`; Ubuntu releases before 26.04 ship a broken one (Ubuntu bug 2141579). Do not downgrade the runner. |
| Compiler (Linux) | clang (Ubuntu 26.04 default: LLVM 21) | CMake requires clang ≥ 19.1 with libstdc++ for `import std`. |
| Compiler (Windows) | LLVM-MinGW clang from MSYS2 UCRT64 (gcc 16 + clang 23, installed via pacman) | `import std` needs a libstdc++ that ships a working `libstdc++.modules.json`; MSYS2's GCC provides it. MSVC was dropped after both the runner's default 14.52 (VS 2026) toolset and the side-by-side v143 14.44 died with an internal compiler error (C1001, in `function-signature.cpp`) when a translation unit imports the Qt module interface and instantiates `QFlags` templates — see the README's "Windows toolchain" section. The toolchain file is `cmake/clang-mingw-toolchain.cmake`; clang targets MinGW-w64/UCRT with libstdc++, matching Qt's `win64_mingw` package ABI. |
| Generator | Ninja (≥ 1.11) | The only generator family CMake supports for `import std`. |
| Qt | 6.12.1 | The project calls `qt_standard_project_setup()`, which Qt < 6.5 does not provide. 6.12.1 matches the local development setup and the vendored `QtAdapter/generated_qt_exports.inc` (generated against that Qt); keep the two in sync when either is upgraded. Linux packages install under the architecture name `linux_gcc_64` — the Qt repository metadata name since 6.7; the legacy `gcc_64` no longer resolves. Windows uses `win64_mingw` (GCC-built, libstdc++ ABI): `win64_llvm_mingw` is built with libc++, so its std-crossing exports (`std::__1` mangling, untagged `toStdString`) cannot link against this libstdc++ build. |
| Garmin FIT SDK | `garmin/fit-cpp-sdk` tag `21.195.0` | The version the local development setup uses; workoutlib's `fit_profile.cppm` is generated from this SDK's `fit_profile.hpp`. |
| WiX | v3.14 binaries (`wix314rtm`) | CPack's WIX generator drives the v3 tools `candle`/`light`; the default template already provides `MajorUpgrade` handling. |

## Required dependencies

### CI runners (installed by the workflow)

- Linux: `clang`, `g++` (libstdc++ headers + `libstdc++.modules.json` for
  `import std`), `ninja-build`, CMake 4.5.2, Qt 6.12.1 (action, with its
  runtime dependencies via `install-deps`).
- Windows: MSYS2 UCRT64 toolchain — `mingw-w64-ucrt-x86_64-gcc` (libstdc++ +
  `libstdc++.modules.json` for `import std`), `mingw-w64-ucrt-x86_64-clang`
  and `mingw-w64-ucrt-x86_64-ninja` — installed via pacman; CMake 4.5.2; WiX
  v3 binaries; Qt 6.12.1 (`win64_mingw`, action).

### Application runtime (end users)

- **Windows MSI**: self-contained — the executable ships with the Qt DLLs and
  plugins (deployed by `windeployqt` during install), `workoutlib.dll` and the
  MinGW runtime DLLs (`libstdc++-6.dll`, `libgcc_s_seh-1.dll`,
  `libwinpthread-1.dll`). GarminFit is linked statically into `workoutlib.dll`,
  so no `GarminFit.dll` is shipped. All shipped binaries are MinGW/UCRT-built,
  so no Microsoft VC++ redistributable is required.
- **Linux tarball**: not self-contained. The target machine needs a Qt6
  runtime (Core/Gui/Widgets; e.g. `qt6-base` on Debian/Ubuntu and Arch). The
  bundled `libworkoutlib.so` and `libGarminFit.so` are found via install
  RPATHs.

## How to trigger builds

- Push a `v*` tag: both platform jobs run and a GitHub Release is published.
- Run the workflow manually via *Actions → CI → Run workflow* (`workflow_dispatch`);
  dispatching on a branch builds the artifacts without publishing a release.
- Build logs are preserved as step logs; packages are attached to the run as
  workflow artifacts (*Summary → Artifacts*).

## How to create a version tag

```bash
git tag v0.0.2
git push origin v0.0.2
```

The tag must match `v*`. The package version is derived from the tag
(`v0.0.2` → `0.0.2`); manual branch builds use the `project()` version from
`CMakeLists.txt` (currently `0.0.1`). The MSI-internal product version uses the
numeric prefix of the tag version (`v0.0.1-beta` → `0.0.1`), because the WiX
schema requires a numeric version; the package file names keep the full version.

## How GitHub Releases are generated

On a `v*` tag, the `release` job downloads the artifacts of both build jobs and
creates a GitHub Release for the tag with:

- `workouteditor-<version>-Windows.msi` (+ `.sha256`)
- `workouteditor-<version>-Linux.tar.gz` (+ `.sha256`)

Release notes are generated automatically. Tags containing `-` become
pre-releases. Manual dispatches on branches build artifacts without publishing.

## Where build artifacts can be downloaded

- **Workflow runs** (tag runs, manual dispatches): the run's *Summary* page lists
  the `workouteditor-linux-x86_64` and `workouteditor-windows-x64` artifacts.
- **Releases**: `https://github.com/petrus82/WorkoutEditor/releases` for `v*`
  tags.

## How to configure optional Windows code signing

Signing is intentionally not wired up yet; the pipeline keeps secrets out of
the repository. To add it later:

1. Store the signing certificate and its password as repository secrets
   (e.g. `WINDOWS_SIGNING_CERT_BASE64`, `WINDOWS_SIGNING_CERT_PASSWORD`) —
   never commit the certificate or key.
2. In the `windows` job, decode the certificate before packaging and sign the
   binaries (e.g. with `signtool sign /fd SHA256 /tr <timestamp URL> /td SHA256`)
   on the staging tree and/or after `cpack` produces the MSI.
3. Keep the signing step inside the tag/packaging path so unsigned pull-request
   artifacts are never published.

Because the MSI is signed after the WiX build, sign the MSI itself (and ideally
the DLLs inside it before packaging) — verify the signature after the silent
install step.

## Known limitations and prerequisites

- **`import std` runner constraint**: the Linux job must run on Ubuntu ≥ 26.04
  (broken `libstdc++.modules.json` before that). The workflow pins
  `ubuntu-26.04`; if GitHub retires the label, switch to a newer LTS image with
  the same property, not to `ubuntu-24.04`.
- **Qt version coupling on Linux**: the tarball is built against Qt 6.12.1; a
  target machine with an older Qt6 may miss symbols. A self-contained
  AppImage/Flatpak could remove this requirement (future work).
- **Vendored Qt export list**: `QtAdapter/generated_qt_exports.inc` is
  generated by the sibling QtAdapter project's `qt-export-generator` tool and
  committed here. The generating translation unit includes QtAdapter's
  `platform_agnostic.h`, which neutralizes platform-specific Qt declarations
  (the X11/XCB/Wayland/EGL/GLX native interfaces, `qint128`/`quint128`, and
  version tagging), so the single committed list is valid on both Linux and
  Windows and neither platform job needs to regenerate it. The CI Qt version
  (`QT_VERSION`) must still match the Qt the file was generated against, since
  the exported symbol set depends on that Qt's declarations; regenerate and
  re-commit it when either is upgraded.
- **Windows installs Qt from a pinned aqt commit**: Qt ≥ 6.11 changed the
  Windows repository layout to per-architecture folders, which the released
  `aqtinstall` 3.3.0 cannot resolve. The Windows job sources aqt from a pinned
  master commit (PEP 508 `aqtsource`) that contains the fix; Linux keeps the
  default aqt (its layout is unchanged). When aqt releases the fix, the pin can
  be dropped.
- **No DEB/RPM packages**: CPack DEB would tie the package to the distro's Qt
  version, which mismatches the CI Qt; the tarball is the supported Linux
  distribution format.
- **Windows code signing**: not configured (see above); unsigned installers may
  trigger SmartScreen warnings.
- **The GarminFit SDK is built from source in CI** (official
  `garmin/fit-cpp-sdk` repository, pinned tag). The Garmin FIT SDK license
  applies to its use and redistribution; on Linux the bundled `libGarminFit.so`
  and on Windows the GarminFit code linked into `workoutlib.dll` are covered by
  it.
- **Coverage/sanitizers run on `master` pushes** via the auxiliary workflows
  (`coverage.yml`, `sanitizers.yml`); `ci.yml` itself stays focused on the
  Release build, tests and packaging for tags and dispatches.
- **Local Windows builds**: use the `Clang MinGW Debug Build` preset with an
  MSYS2 UCRT64 environment (clang++, GCC's libstdc++ and ninja on PATH; see
  `cmake/clang-mingw-toolchain.cmake` and the README's "Windows toolchain"
  section). Qt must be the `win64_mingw` package (GCC-built, libstdc++ ABI);
  `win64_llvm_mingw` is libc++-built and its std-crossing exports do not link.
  There is no MSVC preset: MSVC currently hits the modules ICE described
  there and cannot build the project.
- **The Windows MSI was not executable-verified on native Windows** (Linux-only
  dev machine; the installer can additionally be smoke-tested under wine in a
  throwaway WINEPREFIX). The workflow verifies it by silent install/uninstall on
  the runner, checking the embedded GPL-3 license text, the Start menu entry and
  the deployed file inventory.