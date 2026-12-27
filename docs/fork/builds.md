# Local checks, builds, firmware handoff and worktree lifecycle

Read this before running checks or builds, exporting firmware, or releasing a
worktree. The always-read rules are in [../FORK.md](../FORK.md).

## Local checks

GitHub Actions is off for the fork, and these checks replace its gate and
determine build readiness. The user does not want to spend CI minutes; this
machine is the CI. Run them before a pull request is opened or updated, scoped
to the X4 Pro and any specific upstream-compatibility risk in the diff:

- `scripts/fork-workflow.sh check`: formatting (the whole tree through
  `bin/clang-format-fix`, then no diff), host tests in Release and under the
  sanitizers, and the `x4pro-gh_release` firmware build. Use it for every change
  to source, tests or build files. The two test runs and the firmware build run
  side by side.
- `check --full` adds `pio check` (cppcheck) and the firmware targets in the
  build matrix of `.github/workflows/ci.yml` (`CI_ENVS` in the script; keep the
  two in step). It skips `metalio_eink4_plus`, which needs PlatformIO Core 6.2
  while the rest need the pinned 6.1.19. This is an optional compatibility
  matrix, not the default gate for shared changes or upstream
  syncs. Use it only when a concrete compatibility risk warrants all targets;
  otherwise run only the relevant additional `pio run -e <target>` builds.
  Run `pio check` separately when static analysis is needed without the matrix.
  Known failure: `onepage` (ESP32-C61) does not fit its 6,553,600-byte app
  partition with the fork's series (7,394,534 bytes on 2026-11-25). The fork
  does not ship OnePage, so treat only a new error there as a regression.
- `check --fast` is formatting and Release host tests only.
- `check` formats the whole tree and compares it with the committed state, so on
  a dirty tree it skips formatting and fails ("commit first"). While editing,
  run `./bin/clang-format-fix -g` as `.agents/rules/environment.md` says, and
  the relevant tests, build and reviews; then commit and run `check` before the PR.
- Documentation-only changes need an agent-reviewed diff and
  `git diff --check`, not `check` or device testing.
- Investigate new warnings caused by the diff; record existing dependency
  warnings rather than blocking delivery or changing upstream solely to silence
  them.

It keeps its build directories and logs outside the worktree, under
`~/.local/share/crosspoint-build/ci/<worktree>/`, and reports each step as ok
or FAILED with the log to read. Put the result (commit checked, which mode,
test counts, RAM and flash lines) in the pull request body. `release` deletes
that directory, so copy the logs into the firmware package before it runs
when there is one; without a package, the pull request body is the record.

Validation rules:

- Review existing upstream changes before choosing a new implementation.
- Measure parser, storage, allocation and rendering work with meaningful fixtures.
  Report host operation counts separately from physical page-turn latency,
  ghosting and peak device heap. Never claim unmeasured hardware improvements.
- Run the relevant validation after source changes, including the target firmware
  build before recommending a new image. Preserve existing test coverage. Do not
  rebuild solely for documentation, commits, or history changes when source bytes
  remain identical to a validated build.

## Toolchain

- `pio`, `cmake` and `ctest` are in `~/.local/share/crosspoint-build/venv/bin/`,
  not on `PATH`. Host tests:
  `cmake -S test -B <dir> -DCMAKE_BUILD_TYPE=Release`, build, then
  `ctest --test-dir <dir> --output-on-failure --timeout 60 -j 8`. Sanitizer runs
  add `-DCROSSPOINT_TEST_SANITIZERS=ON` with Homebrew
  `/opt/homebrew/opt/llvm@22/bin/clang` and `clang++`, and need `--timeout 180`
  (`GlyphRasterParity` takes about 70 s under the sanitizers). Keep test build
  directories under `~/.local/share/crosspoint-build/`; do not use the
  `pio run -t unit-tests` that `.agents/rules/testing-debugging.md` mentions,
  which builds in the worktree's `build/test` without the sanitizers.
  `./bin/clang-format-fix`
  finds the venv's `clang-format` when that `bin/` is first on `PATH`.
- A Linux host (set up 2026-10-11) uses the same venv path, created with
  `python3 -m venv` and `pip install clang-format==21.1.8 cmake==4.4.3` plus
  pioarduino Core 6.1.19, the versions the Mac uses. `check` takes the sanitizer
  compiler from the `clang++` on `PATH` when Homebrew's LLVM is absent. The
  first firmware build downloads the ESP32 toolchain into `~/.platformio`. The
  build share is not mounted there: copy a firmware package through a machine
  that has `/Volumes/workspace` (the homelab `omarchy.md` says how).
- The platform keeps a second Python environment, `~/.platformio/penv`. Envs
  with `custom_sdkconfig` (`default`, `sticky` and the C3 release targets)
  rebuild the Arduino IDF libraries with a nested `pio` from it. When the
  platform creates it, for example after a Homebrew Python upgrade breaks its
  interpreter link, it installs the newest `pioarduino`. Core 6.2.0 there
  replaces SCons during the build, which fails with `No module named
  'SCons.Tool.FortranCommon'`. `prepare`, and `check` before its firmware
  builds, pin `penv` to the venv's Core version, as upstream CI does. Run
  `prepare` again after a Python or toolchain upgrade.
- The maintained checkout lives on the Mac's SSD volume at
  `/Volumes/SSD/Work/crosspoint-reader`; T3 Code worktrees go under
  `/Volumes/SSD/Worktrees`. Keep source and git data off the SMB share.
- Firmware version for a handoff: the default build version (no override since
  2026-11-08); the package folder and `build-info.json` identify the build. If
  a custom version string is needed, put `[crosspoint]` `version = ...` in a
  temporary `platformio.local.ini` (gitignored), build, and delete it afterwards.

## Firmware handoff

All development work runs in isolated, disposable worktrees. Do not rely on a
worktree surviving a handoff. Before it can be removed, deliver the completed
firmware and its build evidence to a new dated folder under
`/Volumes/workspace/builds/crosspoint-reader/` (not the repository's `build/`).
PlatformIO normally writes to the worktree's local `.pio/build/x4pro-gh_release/`;
it does not automatically export to SMB.

- For each firmware handoff, build `x4pro-gh_release`, inspect the resulting
  image, and copy into a new `<date>-<label>` folder: `firmware.bin` with a
  descriptive filename, `SHA256SUMS`, `build-info.json` (source and
  integration commits, SDK revision, pull request, test counts and
  `"device_verified": false`), the check
  logs and a `README.md` with flash instructions. The newest package is the
  example to copy. Re-read the copied image and verify its SHA-256, then update
  the shared `FLASH-LATEST.md` in the same layout as the current one: relative
  link, commits, test counts, SHA-256 and Windows share-relative path. Preserve
  previous builds. The Windows path to the share is in the homelab
  `workstation.md`.
  Never store the only output under `/Volumes/workspace/projects/crosspoint-reader`;
  that shared source checkout is disposable. A successful compilation does
  not establish physical-device validation.
- Default firmware handoffs to the web flasher: Xteink X4 Pro → Custom .bin.
  `/Volumes/workspace/builds/crosspoint-reader/FLASH-LATEST.md` identifies the
  currently validated image. Historical filenames alone do not establish which
  image should be flashed.

## Worktree lifecycle

T3 Code owns the worktrees. Native pull-request linking and Settle are the
default handoff; settling a thread does not itself remove its checkout. The
native cleanup worker considers deletion, configured idle time (currently five
days), and whether HEAD is contained in `origin/develop`. Removal still requires
the thread's branch, no active commands or sessions, no uncommitted/untracked
files, no ignored files except `node_modules`, and no populated submodules.
T3 recreates a removed checkout from the thread's branch when resumed. There is
no other cleanup job.

- Run `scripts/fork-workflow.sh prepare` before building or testing. It checks
  out the pinned SDK and `dessen` submodules, borrowing objects from the
  permanent checkout, and pins the platform's PlatformIO Core (see Toolchain).
- `scripts/fork-workflow.sh release` drops build output and the submodule
  checkouts. Run it as the last command of every turn that ends the task, once the work
  is delivered or preserved:
  commit/push authorized work and preserve/export wanted firmware, check logs
  and ignored local overrides such as `platformio.local.ini` first. A thread
  that is only investigating or has undelivered work copies those files out of
  the worktree, then releases; it does not commit unfinished work for this
  (uncommitted edits to tracked files survive `release`). The command
  deinitializes the submodules, runs `git clean -ffdX` (including `.pio`, generated
  headers and ignored overrides), and deletes the external per-worktree check
  directories under `~/.local/share/crosspoint-build/ci/`. It checks SDK state
  before dropping it, but does not preserve those artifacts or local overrides.
  The next `prepare` and `check` can rebuild generated output, not recover
  discarded logs or local configuration. It exits 1 after cleaning when ignored
  files or uncommitted changes remain; for a thread that keeps uncommitted
  edits on purpose, that is the expected result, not a failed cleanup. A
  successful "released" result means filesystem readiness only, not proof of
  native cleanup eligibility.
- Do not remove a worktree or its branch by hand, and do not leave the worktree
  on another branch.

After a squash or rebase merge the branch tip may not be contained in
`origin/develop`; merge/unchanged ancestry checks can therefore still prevent
removal of a released worktree. It may need the configured five-day idle
cleanup or thread deletion, with all native guards still satisfied. T3 Code's
settings and their limits are in the homelab `workstation.md`.
