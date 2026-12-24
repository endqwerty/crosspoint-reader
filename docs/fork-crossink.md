# CrossInk as a feature source

[CrossInk](https://github.com/uxjulia/CrossInk) (remote `crossink`, fetch only)
is a single-maintainer fork of CrossPoint. It does not take pull requests, merges
upstream only occasionally and has replaced fonts, themes, network code and much
of the reader, so it is read for ideas and ported by hand, never merged or
rebased onto. Evaluated at `crossink/main` 9914146e (v1.6.1, 2026-10-04).

Port rules: re-implement against this tree's current upstream code, keep the
upstream interfaces, count RAM, and add the CrossInk author as `Co-Authored-By`
only when code was actually adapted.

## Ported

| Feature | Here | Notes |
| --- | --- | --- |
| Auto page turn in seconds | `AutoTurnIntervals.h`, reader menu and More panel | 5 to 120 s instead of 1/3/6/12 pages per minute. CrossInk also remembers the interval per book and has a stepper dialog; this keeps the existing popup. |
| EPUB image sizing | `CssParser`, `CssStyle.h`, `ChapterHtmlSlimParser` image layout | From `2e9d3ba9d` (CrossInk #996, itself inspired by matcha-reader PR 206) and the CSS and image-sizing parts of `dbfaf99ee`, by Julia Nguyen <julia@uxj.io> (`Co-Authored-By`). Image `width`/`height` accept `vh` and `vw` (`auto` now comes from upstream `#5020`); with both set, the image fits inside that box with its proportions kept, where CSS would stretch it. Section cache 79, CSS cache 21, now 24. CrossInk's Cppcheck and storage-migration changes were not taken. |
| Stable page numbers | `lib/Epub/Epub/ReferencePages.h`, status bar, Go to Page | CrossInk needs pre-processed EPUBs (`META-INF/crossink/optimizer-v1.json`); this derives pages from the uncompressed spine bytes already in `book.bin`, so it works on any book. See [fork-reader.md](fork-reader.md). |
| Power on the end-of-book menu | `EndOfBookOptions.cpp`, `powerClickConfirms()` | Idea from `b488c00de` (CrossInk #1040), re-implemented: Power confirms only when it is bound to a reader shortcut, which is inactive on that menu. |

## Already in upstream or this fork

Strikethrough, `<hr>` section breaks, Focus Reading, paragraph indentation
(CrossInk's "Force Paragraph Indents" is the same idea; upstream's setting
applies to every paragraph), tilt page turn, touch controls, a cover grid
theme, bookmarks, moving finished books to `/Read`. Upstream is porting
CrossInk's configurable controls itself (`official/feature/crossink-controls-port`);
take them from the next sync rather than from CrossInk.

Checked 2026-12-24 from the v2.1.0 list
([#76](https://github.com/endqwerty/crosspoint-reader/issues/76)):

- Word spaces before quotation marks (`6c92c7844`): upstream's
  `TokenBoundary::isJustifiableGap()` already stretches a word space whatever
  character follows it.
- Recent-book entry saved after the first page (`2a1d32f8a`): upstream's
  `rememberBookOnceRendered()`.
- EPUB images in Night Mode (`213629744`): upstream `#4934` keeps them visible,
  dithered to black and white on panels that skip the gray pass. CrossInk's gray
  tones on the X4 Pro are not ported.

## Declined

- Split chapter page counts on PSRAM devices. [Julia Nguyen's `1191207ff`](https://github.com/uxjulia/CrossInk/commit/1191207ffddd0195dcfe2f6ea88e0f6e7da65ce2)
  finishes indexing the other parts of a chapter that Inky groups in
  `META-INF/x-locations.json`. This fork counts pages per spine item and
  ignores that manifest. Supporting combined counts would require a new
  grouping feature. The patch changes no page layout or cache format, so
  there is no reason to invalidate cached sections.
- Return path from chapter headings (`1c9699d73`): part of CrossInk's footnote
  preview, which this fork does not have.
- Single text refresh when a book opens (`76afd7def`) and no flash when
  selecting text (`fced6396f`): both avoid a cleaning refresh and may leave
  ghosting on the X4 Pro, which only a real device can show. Revisit on a report.
- Guide dots (2026-10-08): not wanted.
- Time left, reading stats, stats sleep screen and two-device sync, bookmarks
  and clips/highlights additions (2026-10-08): not wanted.
- Marking books finished, the 99% finished prompt, Recent Books 3x3 grid: low
  value for the owner; revisit only on request.
- Minimal and Dashboard themes, Lexend/Bitter/Inter fonts (built-in fonts are
  Libron and Noto Sans, others load from the SD card, see
  [fork-libron-font.md](fork-libron-font.md)), dictionary, USB
  serial transfer, frontlight schedule, firmware flasher changes.
- Pinned favorite sleep image: possible later UI work, not done.
