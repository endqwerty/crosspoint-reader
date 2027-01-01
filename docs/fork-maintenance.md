# Fork maintenance: tests and upstream imports

This document covers two maintenance concerns of the X4 Pro reading fork: the
host test policy that guards local changes, and the record of how upstream
CrossPoint `develop` work has been imported, adapted, deferred or rejected.
Repository workflow (linear patch series, rebasing, publication rules) lives in
`docs/FORK.md` and `docs/fork/`; open planning lives in the
[fork issue queue](https://github.com/endqwerty/crosspoint-reader/issues/15).
Current firmware and its evidence live in the build share's `FLASH-LATEST.md`.
Byte layouts are in `docs/file-formats.md`.

## Host test suite

### Layout and running

- All host tests live under `test/`, one directory per suite, registered with
  `add_subdirectory()` in `test/CMakeLists.txt`. GoogleTest is fetched with
  FetchContent (tag pinned in that file). The build is C++20, warnings
  `-Wall -Wextra -pedantic`, default `Release`.
- `crosspoint_test_common` exposes the repository root and `lib/` as include
  paths. Suites add their own `stubs/` directory for HAL, Arduino, SDK or
  FreeRTOS seams.
- `test/cmake/FirmwareExpat.cmake` builds the vendored `lib/expat` with the
  `XML_GE` and `XML_CONTEXT_BYTES` values read from `platformio.ini`. Configuration
  fails unless each flag is defined exactly once there. Parser tests must link
  `FirmwareExpat`, never a host-installed Expat, and use the real HTML entity table.
- Commands are in `test/README`:
  `cmake -S test -B build/test`, `cmake --build build/test`,
  `ctest --test-dir build/test --output-on-failure --timeout 60 -j 2`.
- CI (`.github/workflows/ci.yml`, job `unit-tests`) runs the suite twice, with
  `CROSSPOINT_TEST_SANITIZERS` `OFF` and `ON`, using Ninja, bounded parallelism
  (`-j 2`) and a 60-second per-test timeout. Bounded parallelism keeps sanitizer
  memory predictable; the timeout catches deadlocks.
- Some suites have their own runners or READMEs: `test/refresh_sequences/run.py`
  (compiles the production FreeInkDisplay and SSD1677/UC8179/UC8279 drivers
  against SDK host stubs, supports `--sanitize`), `test/test_list_viewport.py`,
  `test/sdfat_cache/` (real SdFat 2.3.1 from a hash-pinned archive patched by the
  production hook), and `test/parser_failure/harness` (focused parser harness;
  its cases are also registered in the normal root build).
- The SDK has separate host runners under `freeink-sdk/libs/*/*/test/host/`
  (display `run_pro.py`, `run_uc8279.py`, `run_uc8253_power.py`; FreeInkUI,
  FreeInkFont including GPOS/ligature, InputManager, FreeInkBook). Integrations
  touching display, UI or fonts run them in addition to the reader suite.

### Compiling production code into tests

Tests exercise shipping code, not copied algorithms. Where a whole translation
unit cannot link on the host, the suite extracts complete production functions
at CMake configure time and compiles them against narrow fixtures:

- Whole functions: `crosspoint_extract_functions(<out_var> <file> <signature>...)`
  in `test/cmake/ProductionExtract.cmake`. Each signature is the exact text that
  starts one definition (`"void Foo::bar("`, `"int Foo::count() const"`), and
  the result is each definition from the start of its signature's line to its
  closing brace, in the order given. The work is done by
  `test/cmake/extract_functions.py`, a small lexer with brace matching that
  skips comments, string, character and raw-string literals and digit
  separators, and handles nested lambdas and constructor initializer lists.
  Declarations, calls, `= default`/`= delete`, control statements and lambdas
  are not definitions. A signature must match exactly one definition, so an
  overload needs enough parameter text to tell it apart. Because no end marker
  names the next function, renaming, inserting or reordering neighbours does
  not affect the result. A suite that needs a new production helper still fails
  explicitly: the helper is not extracted, so the build reports it as undefined.
  The Python extractors for `file_browser`, `library_ui`, `sleep_grayscale` and
  `sleep_quick_resume` import the same module. Its tests, including edits to a
  temporary copy of `EpubReaderActivity.cpp`, run as the `production_extract`
  ctest.
- Snippets that are not whole functions:
  `crosspoint_extract_between(<out_var> <file> <start_marker> <end_marker>)`
  in the same file. It requires the start marker to be present and unique and
  the end marker (or `EOF`) to follow it. It is kept for 34 calls: 21 statement
  ranges inside a function (for example `reader_page_recovery` and
  `reader_navigation`), 10 constants, enums and structs, two in-class
  declaration blocks in `Section.h`, and the `render_lock` file tail. The Python
  extractors keep three such snippets: the sleep refresh constant block and
  `BwFrameKeeper` class in `sleep_grayscale`, and the `SleepActivity::onEnter`
  prefix in `sleep_quick_resume`. These still break when the next statement or
  declaration they name as an end marker changes, and an edit inside the range
  is picked up without notice. Several `test/test_*.py` suites still split
  production text on markers in Python.
- Limits of `extract_functions.py`: it is not a C++ parser. It fails rather than
  guesses on unterminated comments or literals, braces that do not balance,
  braces that differ between `#if` branches, and a definition that starts on an
  earlier line than its signature (template header, attribute, return type on
  its own line); put those lines in the signature. Macros that expand to braces
  and classes or structs are not supported. Signatures are matched as exact
  text on token boundaries, so a whitespace or parameter-name change in the
  signature fails configure; that is the intended signal to update the
  signature.
- Whole-file compilation with hardware seams: the refresh-sequence runner
  copies production driver sources beside SDK host stubs. The SDK's own bus
  suite covers its current bus contract.

Rules: configuration must fail (`SEND_ERROR`, `FATAL_ERROR` or raised exception)
when a marker is missing, appears more than once where one is expected, or braces
cannot be balanced, so a moved boundary cannot silently test stale code. Both
shared helpers use `SEND_ERROR`, so one configure reports every moved marker;
after an upstream rebase, `cmake -S test -B <dir>` lists them all before anything
is compiled. Source files and the extractor are added to
`CMAKE_CONFIGURE_DEPENDS` (or `DEPENDS` for build-time extraction) so edits
re-extract. Stubs supply only owned
fields, storage and dependency seams; they must not implement the policy under
test. Real dependencies are linked where possible (LibraryText, SDK ListNav and
FreeInkUI geometry, SectionPageReader, Page/TextBlock serialization).

### Fault injection and failing tests

- Fault-injection tests must prove the fault fired (nonzero fault counter or
  exactly-once injection) and then check that valid committed data survived or
  the failure was reported. A returned boolean alone is not sufficient; tests
  also verify a later clean retry and the integrity of previously committed data.
- A newly discovered production defect stays a normal failing test. Never mark it
  `WILL_FAIL`, disable it, invert it or weaken its expectation to make the suite
  green.
- Parser allocation faults use `ScopedAllocationFailure`
  (`test/chapter_html_slim_parser`, documented in `test/parser_failure/README.md`): it replaces only the executable's nothrow object/array
  `new`, is scoped to the current thread, fails one selected allocation by
  kind/size, and backs successes with the original allocator so matching
  `delete` remains valid. GTest, STL and Expat allocations are not failed, so
  infrastructure failure cannot masquerade as a parser bug. An observation-only
  scope counts allocations so exhaustive loops can fail each checked allocation
  in turn.
- Storage doubles can persist a partial write, fail a seek, and fail both
  install and rollback renames. The host rename refuses an existing destination,
  matching SdFat's `O_CREAT | O_EXCL` behavior. Read errors return `-1` as HalFile
  and both SdFat backends do; zero-byte reads are tested separately as a
  defensive stall case.
- Test-only allocators, vectors and trackers add no firmware heap, stack or
  persistent data.

### Contracts enforced by the fault suites

These came from a critical audit and are fixed in production; the tests stay as
ordinary regressions:

1. Parser allocation failure is an error. A failed TextBlock, text arena, PageLine,
   Page, rule or image allocation latches a one-byte failure state;
   `parseStep()` returns `Error`, `finishParse()` cannot report success, and
   Section refuses to commit (`Section.cpp` checks `finishParse()` and I/O
   failure). A partially consumed paragraph is not retried in place; callers
   discard the build and reparse. Tests compare visible words against a
   fault-free parse (`test/chapter_html_slim_parser`).
2. Page and cache writes are checked, and a failed rebuild never destroys the
   committed cache: footer/header writes and seeks, publication rename and
   append-cursor restore all propagate failure; truncated style/coordinate
   fields and oversize ruby lengths are rejected on decode
   (`test/section_persistence`, `test/epub_page_turn`).
3. Library recovery keeps a valid backup until the live index or its replacement
   validates (`test/library_builder`, `test/library_index_file`).
4. Display behavior follows the upstream SDK. X4 Pro no longer has the fork's
   BUSY-failure latch or failed-frame detection. SDK host tests cover upstream
   bus and panel sequences, without a physical-device guarantee.
5. Fixed-size link and footnote fields are serialized as the string plus zero
   padding, so unspecified tail bytes are never persisted (`test/epub_page_turn`).

### Sanitizer builds

`-DCROSSPOINT_TEST_SANITIZERS=ON` adds `-fsanitize=address,undefined
-fno-omit-frame-pointer` to compile and link, including refresh-sequence
subprocesses and the SdFat dependency (no suppressions). It requires GCC or
Clang. Run with `UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`. Integrations
use LLVM 22 ASan/UBSan locally alongside the native Release build. Sanitizers
find instrumented host memory errors only; they do not model ESP32 heap size,
alignment faults, RTOS scheduling or physical SD/display behavior.

### Heap model and calibration

`test/huge_book_index/HeapCap.{h,cpp}` is a single-threaded host heap model shared
by the huge-book index, EPUB indexing, library staging and library UI tests.

- Replacement `operator new` is counted in every build. Throwing `new` past the
  cap is served but recorded as an abort risk; nothrow `new` can be refused by
  byte cap, largest-block limit or selected call (nth-nothrow injection).
- Under ASan, public sanitizer allocator hooks are installed once (failing closed
  if installation fails) so libc++ and C allocations that bypass replacement
  `new` are also charged. Without this, libc++ string growth on the LLVM/macOS
  host was invisible (zero bytes and zero calls for multi-KiB reservations). The
  backing `malloc` of explicit `new` is excluded from the hook to avoid double
  counting. Frees after counting stops (libc++ teardown, `realloc`, nested
  fixture exclusions) still release tracked blocks. Slot bookkeeping is static,
  never allocates, and scans only the occupied span.
- Hook-observed allocations have already been served and cannot be refused;
  they are reported separately as uninjected budget/block-limit overruns. Abort
  risks, injected refusals and uninjected overruns are distinct categories and
  must not be reported as equivalent simulated failures. Fragmentation injection
  applies to replacement `new` only; raw C-allocator failure is not injected.
- `heapcap::Untracked` excludes fixture storage (fake SD card, fake ZIP) from
  device-heap accounting. `observesMalloc()` reports which accounting mode ran;
  compare peaks only between runs using the same mode.
- Calibration tests (`HeapCapTest.cpp`) read reserved buffers through the
  opaque `observeByte()` probe so optimizers cannot drop them, and require both
  observed bytes and call counts to pass positive controls. Library UI tests use
  this shared counter and keep a cold-buffer positive control and zero-allocation
  warm-loop assertions.
- Large-book budget scenarios (for example 5,000 chapters under a 110 KiB
  budget, `OPEN_HEAP` in `HugeBookIndexTest.cpp`) require the expected outcome or
  refusal path, no abort risk, zero uninjected overruns, cache-byte parity and
  cleanup. At very small block limits (256 or 1,024 bytes) some libc++/C
  allocations are still uninjected, so passing does not prove every C allocation
  fails safely there.

### Coverage boundaries

Host tests do not establish ESP32 peak heap, allocator overhead or fragmentation,
throwing-new/STL failure everywhere, flash-cache-disabled ISR execution, real
FreeRTOS interleavings, SD power-loss or sector-level durability, SD latency,
panel timing, BUSY electrical behavior or optical ghosting. Host `unsigned long`
width differs from ESP32, so millisecond-counter rollover is not covered. Report
host operation counts separately from device measurements, and never present a
host result as a hardware improvement.

## Upstream integration policy

Upstream owns public interfaces, platform support, defaults and interaction
conventions. Local work is a small, removable layer of adaptations on current
upstream interfaces, not an alternate core.

1. Fetch and inspect official `develop` and its SDK pin before touching an
   overlapping area; review existing upstream changes and open PRs before
   choosing an implementation.
2. Prefer the accepted upstream implementation. Retire duplicate local helpers,
   settings and behavior when they conflict. Do not keep private copies of whole
   upstream activities or custom panel waveforms without device evidence.
3. Keep a departure only when a concrete reading or failure-recovery requirement
   justifies it and tests cover it. Revisit every retained departure on the next
   integration. Do not trade failure recovery for a smaller diff unless upstream
   provides equivalent protection.
4. Migrate saved settings explicitly and invalidate incompatible caches instead
   of silently reinterpreting them. When upstream and the fork both use the same
   cache version number for different layouts, the combined layout takes a new
   number so both old variants are rejected and rebuilt. Reading positions,
   bookmarks and Library state keep their own formats across layout bumps.
5. Preserve meaningful tests from the previous revision and new upstream tests.
   Keep an explicit comparison against the upstream test registry and the clean
   upstream tree. A behavior change needs a documented replacement assertion,
   never a skipped test (examples: NFC tests run both string and in-place
   variants; ditherer OOM tests target the single consolidated scratch allocation;
   upstream's leading-word-preservation test replaces the article-stripping test).
6. Keep local features lazy and bounded: no always-resident search index or
   reading background task; failure paths for allocation, read and write; input
   and refresh state transitions tested.
7. Build the X4 Pro image once after the final executable edit and publish only
   after every gate passes against the same source (see `docs/fork/builds.md`).
   Compatibility with future upstream revisions is a recurring review, not a
   property any build can prove.
8. Local planning does not change the maintainers' `ROADMAP.md` or `SCOPE.md`.
   Avoid parallel implementations while an overlapping upstream PR is under
   review; recheck its status before starting related work.

## Upstream import log

Bases in order: RC02 source `6c83eddbf3feeb375cef20fe702f7c99e5d38703` (SDK
`2cca22fe`), then `develop` at `6f94d1ad` (SDK `13418e09`), `b88b653a` (SDK
`deb62ab7`), `1d61100f` and `4a6283db` (SDK `111fdcc7`). Later bases and the
SDK patch history are recorded in the
[pre-issues handoff](https://github.com/endqwerty/crosspoint-reader/blob/75e2cb47f2784d246a03abebf34e03e37a600d96/WIP.md).
Use live Git refs and the reader's submodule pin for current source identity;
subsequent imports carry their validation in the task issue and pull request.

### Adopted as upstream implements it

- Rendering/EPUB: single ownership of rendered blocks (with bounded prefetch
  and layout-cache accounting kept); hidden-content and list-marker parsing, with
  search offsets agreeing on hidden text and generated markers; bookmark
  renaming; EPUB/CSS parsing fixes; progressive JPEG scan fix; the 512-byte
  title/author/language metadata bound (complete UTF-8 kept; three fixed boolean
  guards stop later callbacks resuming a truncated field, no allocation).
- Spacing and typography: word/character spacing controls (#3528), font-table
  deduplication (#3616), per-pixel glyph rendering (#3633; the local bitmap
  helper is retired, raster byte-comparison tests remain), Portuguese
  hyphenation (#3643), Korean word-space justification (#3700), SD-font cache
  fixes and release on reader exit (#3581, #3585, #3699), WordStore with its
  reclaim-and-retry behavior.
- UI and input: list layout, queued selection, measured paging, first/last wrap,
  held-tab switching; File Browser lazy `rowProvider` rows (#3600), NFC filename
  composition (#3630) and Rename (#3572); Home button shortcuts (#3516); footnote
  navigation (#3682); popup sliders (#3669); touch swipe/tap controls (#3586); list
  scrolling (#3668, #3693); Cover Grid theme (#3657, #3670); unified header, status
  band and Back arrow (#3689); RTL tap zones (#3709); landscape toolbar and vector
  font sizes (#3748: every whole point 8-22 for vector fonts, existing limits for
  built-in bitmap and `.cpfont` sizes).
- Platform: TrueType on PSRAM boards (#3646), power/frontlight fixes, image
  scratch allocation consolidation, library refresh markers (#3608), main-loop
  contention fix (#3652; `src/main.cpp` and `RenderLock.h` match upstream, the
  local scheduling patch is retired), unreadable-book wake recovery (#3724: clear
  the remembered book before parsing, restore it only after rendering), Quick
  Resume display polarity and FAST moon refresh, removal of the startup loading
  icon (#3671), batched visible-offset lookup reads (#3899; the local 16-entry
  chunk loop is retired).
- Display: UC8279 RC02 text-AA waveform restoration, absolute image-bank selection
  and lifecycle resets; UC8179 distinct light/dark gray waveforms (custom overlay
  exception retired); UC8279 X4 regional window refresh follows upstream SDK
  `adc73104` (the fork's custom regional window is retired). The optional SSD1677 fast-DU shortcut is upstream code and
  stays disabled. The fork adds no waveform bytes or timing shortcuts.
- Library normalization (#3749): leading words are preserved in title and series
  sorting/search; the article-stripping API is removed, not kept as an option.
  `The Earthsea` and `Earthsea` are distinct series.
- Arrival order uses upstream file modification time, with the fork's persistent
  `firstSeen` as tie-break and fallback. The per-book 4-byte timestamp array is
  fallible; on OOM ordering falls back to `firstSeen`.
- Upstream's compact author keys and recent-row identity lookup API are kept.

### Adapted (local behavior layered on upstream)

- Failure handling: checked parser callbacks and cache writes stay fallible
  rather than recording incomplete pages; this extends upstream interfaces while
  accepting upstream spacing settings. If WordStore's retry also fails, the parser
  latches the error before a table or rule can replace the empty block and hide
  the dropped word; neither complete nor partial caches commit.
- Display transactions use the upstream SDK result. X4 Pro reports success
  without the old fork BUSY-failure latch. Activity suspension still settles
  pending refreshes under the render lock. The remember-once marker and the
  end-of-book screen use the driver's result, which cannot detect X4 Pro BUSY
  failures. See `fork-storage-display.md`.
- Footnote and dictionary snapshots take the existing render lock and release it
  before navigation or child launch; popup slider input holds it while
  dispatching. The single-footnote shortcut copies its href temporarily rather
  than borrowing from the render task's link vector or truncating it into a fixed
  buffer.
- Sleep images check grayscale capability and fall back to the decoded
  monochrome frame before any unsupported plane upload.
- File Browser: recursive search and opening-key release handling extend
  upstream's flow; Rename also moves bookmark sidecars and favorite/reading state
  with rollback and invalidates the warm Library session. Rename's temporary state
  is heap-owned for the user action only (too large for the task stack).
- Find in Book initializes only when opened; its scan pump defers upstream input
  actions and releases parser/framebuffer ownership before handling Home.
- Library: Recent (reading history) is a separate tab from arrival order.
  Full author identity is a separate helper used for collision-safe grouping at
  build time. Names-only Authors/Series drill-down, Favorites/status filters and
  group counts live inside upstream's header: Back routes through the shared
  handler with drill-down stages, and the right-hand action slot opens Options
  (including Refresh). Local fold revisions force a one-time metadata rebuild
  that keeps `firstSeen` and reading positions. The fork retains the dark boot
  splash independently of upstream Quick Resume.
- Chapter destinations outside the spine are rejected before changing position,
  section ownership or history, so bad TOC data cannot mark a book finished
  (addresses the failure class in upstream issue 3457).

### Imported before upstream merged them

- `#3438` (2026-12-17, unreviewed upstream, head `23facbe2`): `setup()`
  sets the serial read timeout to 20 ms, so a stray RX byte without a newline
  no longer stalls the main loop for one second in the `CMD:` handler's
  `readStringUntil('\n')`. Imported unchanged; the author measured it on an
  X4 Pro. Drop the fork's copy when upstream merges it.

- `#4280` (2026-12-19, unreviewed upstream, head `441dd46d`): a screen
  pushed over the book and closed during a chapter build no longer ends the
  Bluetooth radio's build hold. Before, the radio started mid-build, the
  background build waited on the radio, and page turns stopped at the last
  built page ("Bluetooth still busy"). The hold now ends only when the reader
  calls `afterPaint()` (build finished, or reader destroyed). Imported
  unchanged; reported and tested on an X4 Pro. Drop the fork's copy when
  upstream merges it.

- `#4239` (2026-12-23, open upstream, head `0c35d456`): only its back-link
  rule, rewritten for `ReaderNavigationHistory`
  ([fork-reader.md](fork-reader.md#links-footnotes-and-history)). The fork
  already cleared the history on explicit jumps. Not taken: removing `links.bin`
  when KOReader sync applies a remote position. On merge, compare its
  `LinkBackStack.h` with the fork's history and prefer upstream's.
- `#4933` (2026-12-23, open upstream, head `6b807369`): fewer multiplications
  and a row `memcpy()` when drawing EPUB JPEGs, with bit-identical pixels.
  Imported unchanged. Drop the fork's copy when upstream merges it.
- `#4868` (2027-01-01, open upstream, head `83d32f28`), in part: a QR code uses
  the smallest version that holds its text, has the 4-module light border, and
  stays dark-on-light in Night Mode. The old limits were too high, so many page
  lengths gave unreadable codes, and 100 to 114 or 344 to 395 bytes wrote past
  the QR library's stack buffer. Not taken: splitting long pages into several
  codes, and the QR button in text selection (a new feature). Instead, text is cut
  at 2953 bytes (version 40), or at 1732 (version 30) on builds with the 8 KB
  render stack; the PR stops at version 20. When upstream merges it, take its code
  and drop `QrCapacity.h` and `test/qr_capacity`.
- `#5034` (2026-12-31, approved but open upstream, head `b2ecc692`): the bottom
  margin of a block and the top margin of the next one overlap, as in CSS,
  instead of adding up, and a container's bottom margin follows its last line.
  The parser code is unchanged except for the fork's error returns. Upstream's
  section version 87 is the fork's 91. Drop the fork's copy when upstream
  merges it, but keep the section version at 91 or higher, and raise it if the
  merged code differs from this head.
  A separate fork fix (`std::max(0, ...)` on the image's bottom
  margin) stays unless upstream has it too: a negative margin there let an image
  run off the page.
- `#5022` (2026-12-30, open upstream, head `ea15d171`): small text (`font-size:
  0.75em`) in an SD-card font is drawn at its own size when PSRAM has room for
  the font tables. The check looked only at internal RAM, so with a UI font from
  the card the text could be drawn at the reader size over the next word.
  Imported unchanged; the host test is the fork's. Drop the fork's copy when
  upstream merges it.
- `#4873` (2026-12-26, open upstream, head `0520ef45`): the first line of a
  hanging indent stays inside the text area when the 2em inset cap trimmed the
  margin it hangs into (timelines, glossaries). The code is unchanged;
  the section cache version is bumped here too, and one test callback
  returns a value, as the fork's layout callback requires. Drop the
  fork's copy when upstream merges it.
- `#4996` (2026-12-27, head `92fc2390`; closed unmerged the same day): a chapter
  with a named HTML entity such as `&nbsp;` opens without a DOCTYPE, or with
  `<!DOCTYPE html>`, instead of failing to index. The patch to the vendored
  Expat is unchanged; the host tests already build that Expat, so its test
  build changes were not needed. The fork's in-book search turns the same
  switch on, for entities in attributes. Search still refuses a DOCTYPE with
  declarations of its own (`<!DOCTYPE html [...]>`), which the reader opens.
  Since 2026-12-28 the fork's nav and NCX parsers turn it on too and keep the
  entity's text in the label ([fork-epub-indexing.md](fork-epub-indexing.md#toc-selection-and-fallback)).
  Known limit: an entity inside an attribute is dropped, so the IDs
  `caf&eacute;` and `caf` become the same link target. The maintainer wants
  Expat to never report an undeclared entity, with no switch. When upstream
  merges that, drop the Expat patch and the `XML_SetSkipUndeclaredEntities`
  calls, and keep the TOC label handlers unless upstream has its own.

The fork's own fix for bookmarks matching the neighbouring chapter's edge page
(2026-12-23) covers the reported case of upstream `#4941`, which is still under
discussion against `#4898`. Take whichever upstream merges.

Earlier imports: at the 2026-12-22 sync, `#4822` merged upstream
(`d1039deb9`) with the same code, and the fork dropped its copy. At the
2026-12-16 sync, `#4636` merged upstream
(`194689295`) with a plain `preventAutoSleep()` hook. The fork keeps three
additions on top: the open toolbar menu, which pauses Auto Turn, no longer
keeps the device awake; the flag is atomic because the render task clears it;
and a pending chapter jump keeps building while Auto Turn is on. At the
2026-11-27 sync, `#4603` merged upstream
(`fb72db961`). The fork keeps its own copy because its builder replaces
upstream's walk: each level keeps its directory handle open, and a directory
read error still fails the build and keeps the previous index. As upstream
does, a folder whose name SdFat trims is reopened by path and skipped when
that path cannot be opened. Upstream's merged
version also stopped re-reading a book's own staged record for its author
spelling; the fork's emit pass already skips that read and fetches only the
author fields for other spellings. At the 2026-11-16 sync, `#4472` merged upstream
(`3c42dfdef`); the three source hunks imported from it (exact spine path
match, ruby text storage, KOReader read errors) were dropped and the fork keeps
only their host tests (`test/epub_href_resolve`, `test/koreader_document_id`).
Limit of the upstream match: links are stored relative to their chapter, so
the exact match only hits when the link's path equals the spine path (OPF at
the archive root); other cross-file links read every spine entry before using
the first file-name match.

At the 2026-11-10 sync, `#4263` merged upstream; its duplicate WebDAV
credential-store protection commit was dropped. Upstream now supplies the
protection for 8.3 aliases and names SdFat trims.

Dropped at the 2026-11-08 sync: `#4329` and `#4373` merged upstream, and
upstream `#4379` replaced the per-word prewarming that the `#4255` adaptation
changed with one prewarm scope per page redraw.

The line-break gap window from #3814 is not in this list: that PR was closed
unmerged, so the fork keeps it as its own code (see `docs/fork-layout.md`).

### Deferred or not adopted

- Metadata-sort proposals (#3651 publisher `file-as` ordering, #3707
  language-specific title articles/search): no parallel local implementation
  while under review. Recheck #3695 before redesigning reader controls.
- TrueType on PSRAM boards is adopted as-is, but upstream still has allocations
  that can abort after its preflight check; a measured, upstream-compatible
  reliability fix is separate work. Tests check the non-PSRAM compile guard only.
- Connectivity and media workflows are carried unmodified and not customized.
- Later decisions (adopted, partially adopted, deferred, watch-only and
  rejected PRs) are in the feature docs and the
  [upstream tracker](https://github.com/endqwerty/crosspoint-reader/issues/13).

## Known gaps

- Library rebuild selection now follows stable book identity, as described in
  `docs/fork-library.md`. Remaining relink recovery limitations are tracked in
  [#12](https://github.com/endqwerty/crosspoint-reader/issues/12).
- Host coverage limits above apply to every integration; device checks after an
  import start with anti-aliasing off and cover reading, menus, sleep/wake, cache
  rebuilds and Library views.

## Attribution

Adopted upstream work with human authors as recorded in the fork's integration
notes:

- #3652, avoid main-loop contention: Sung-jin Brian Hong <serialx@serialx.net>
- #3748, landscape toolbar and vector font sizes: Uri Tauber <uritaube@gmail.com>
- #3724, unreadable-book wake recovery: Ninos Yomo
  <32492083+SurayaAtouraya@users.noreply.github.com>
- #3749, preserve leading words in Library sorting/search: Uri Tauber
- #4263, WebDAV credential-store protection: jstader
  <47798010+jstader@users.noreply.github.com>
- #4472, spine path match, ruby storage and KOReader read errors: Justin
  Mitchell <justin@jmitch.com>
- #4636, keep the device awake during Auto Turn: A1ZES
  <71651738+A1ZES@users.noreply.github.com>

Other upstream PRs named above, with authors from the upstream commits in the
base history:

- #3633 font rendering overhead, #3528 spacing controls, #3630 NFC rows, #3581 and
  #3585 SD-font fixes, #3699 SD-font release, #3700 Korean justification:
  Sung-jin Brian Hong <serialx@serialx.net>
- #3586 swipe/tap controls, #3689 headers, #3669 popup sliders, #3657 and #3670
  Cover Grid, #3693 touch list scrolling, #3646 TrueType on PSRAM, #3600 File
  Browser rows, #3671 startup icon, Quick Resume polarity and FAST moon refresh:
  Justin Mitchell <justin@jmitch.com>
- #3682 footnote navigation, #3572 rename, #3608 library refresh, #3709 RTL tap
  zones: Uri Tauber <uritaube@gmail.com>
- #3643 Portuguese hyphenation: Mauricio Juba <type0labs.dev@gmail.com>
- #3616 font-table deduplication: Eszter Schuffert
  <30467951+eszter007@users.noreply.github.com>
- #3668 settings list scrolling: Phạm Bình An
  <111893501+brianhuster@users.noreply.github.com>
- #3516 Home button shortcuts, #3575 frontlight state: Julia <julia@uxj.io>
- #3089 X4 Pro frontlight/Home key: julian
  <489233+naydichev@users.noreply.github.com>
- #2332 image heap fragmentation: Leopoldo Pla Sempere
  <leopoldoplasempere@gmail.com>
