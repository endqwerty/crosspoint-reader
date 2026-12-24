# Library: offline index, browsing, search and book state

The Library is an SD-backed, offline catalog of every book on the card. It sorts,
groups, filters and searches thousands of books without opening them and without
holding a book collection, cover images or per-book strings in RAM. Favorites and
reading status live in separate per-book sidecars. Browse Files separately offers a
bounded recursive filename search that needs no index.

The byte layouts of `library.idx` (CLX1) and the book-state records are defined in
[file-formats.md](file-formats.md); this document does not repeat them.

## User-visible behavior

### Tabs, options and book actions

- Four tabs: **Recent** (reading history), **Added**, **Title**, and a last tab that
  is **Author** or **Series** (`SETTINGS.libraryGroupBySeries`). Recent entries whose
  files have disappeared are pruned on entry, after the refresh, so renamed books
  are relinked first. Recent hides store entries the Library would not list, such
  as `crash_report.txt` at the card root (upstream `#4471`). Home still keeps the
  current book on its first card even when the Library does not list it.
- Library Options opens from the header icon or by holding Confirm while the tab
  strip has focus ("Hold: Options"): Grouping (Title, Author, Series, Added, Recent),
  Filter (All, Favorites, Unread, Reading, Finished), Reverse sort, Refresh library.
- Holding a book row (or Confirm) opens book actions: Favorite/Unfavorite, Mark
  Unread/Reading/Finished, Delete (confirmed), Book details, and either Show groups
  (Title letter index) or Remove from recents.
- Indexed tabs support text search and ascending/descending order. The search
  keyboard accepts at most 48 bytes.
- Titles, authors and series come from EPUB package metadata when "use metadata"
  is enabled; otherwise, or when a book has no title, the filename stem is used.
  The filename itself is never altered and remains the path used to open the book.
- Status line text: "Could not rebuild the index" after a failed rebuild, "Library
  (some files excluded)" for a partial scan, "Library (unsorted)" when ranks are
  degraded.

### Recent persistence

Reopening the front entry with unchanged metadata, or applying an identical
metadata update, skips JSON serialization and SD writes after the list has been
saved successfully. Reordering, changed metadata, removal, path changes and
pruning mark the list pending. A failed save leaves it pending, so an unchanged
reopen retries persistence. Explicit saves still write; loading marks the list
pending conservatively because parsing can normalize or truncate entries.
The tracking flag adds no heap allocation or second copy of the list.

### Author and Series directories

- Author and Series open as directories: one name per row, no titles or subtitles.
  Selecting a name opens only that group's books; the header shows the selected
  name. Back returns to that name and its previous viewport.
- Books without author metadata are grouped under **Unknown author**; books without
  a series under **Standalone books**. Both remain reachable through Title and
  Added.
- Series children show their volume numbers. Fractional positions (e.g. 2.5) sort
  between integers; unnumbered books sort after numbered siblings.
- Author headings show the chosen spelling's curated author sort (e.g. "Le Guin,
  Ursula K.") unless the sort is written only in capitals while the name is not.
  Otherwise the heading is formed by moving the segment after the last ASCII space
  to the front with ", " (whole UTF-8 segments are moved). Names with no usable
  last space are shown unchanged.
- After a search, an opened author shows a heading above its books. Tapping it lists
  every book by that author (shelf filter still applied); tapping it again or going
  back returns to the matches at the same position. This is upstream's author view
  (`#5037`), placed inside the directory because search results here list names, not
  books. Changing the tab, grouping, sort direction, filter or query ends it.
- Search and shelf filters apply before grouping, so a group contains only matching
  books. Back from a child returns to the filtered directory; a further Back clears
  a text query. Changing a filter or sort direction or deleting a book returns to
  the rebuilt directory. An unfiltered favorite/status change keeps the group open.
  Opening a book leaves the Library; navigation is not persisted across reader
  sessions.

### Search

Library search matches the stored folded title prefix first, then the full title
(including the displayed title when a curated title sort differs), author, and
series name. Reading-state filters are evaluated for every text candidate.
Matching folds case and Latin accents and applies Unicode NFC/NFD normalization.

### Book details

Book details shows the full displayed title and absolute SD path, wrapped across
pages (previous/next buttons or vertical swipes). Back returns to the same shelf,
group, filter and selection; Open enters the book. It reads no book content and
triggers no metadata rescan. It addresses upstream issue 1170 (long filenames).

### Refresh and retained selection

- Reconciliation runs on the first Library entry after boot, after known SD
  mutations (a persistent `/.crosspoint/library.dirty` marker set by Browse Files
  deletes, web uploads and OPDS downloads), when the index is invalid or its
  metadata mode differs from the setting, or through **Refresh library**. Other
  entries reuse the validated index.
- Files copied to the card while the device stays powered on require Refresh
  library. After editing the card on a computer, eject safely, reinsert and reopen
  Library; external deletions are not otherwise detected.
- Explicit refresh remembers the selected book by exact SD path. After the rebuild
  the selection follows that book in the current order and filter; expanded
  Author/Series views follow it into its current group (with updated headings);
  collapsed directories stay collapsed; Title letter groups keep their letter.
- If the book is gone or no longer matches, selection moves to its next neighbor
  from the previous view, or the previous neighbor if it was last (expanded views
  only consider neighbors in the same group). Otherwise a valid nearby row is
  chosen; empty views focus the tabs. Refresh never opens a book.
- A failed rebuild keeps the old valid index and the selection within it, and
  leaves the session stale for retry.

### Reading state

- Opening a book marks it Reading. Leaving the reader while at the end of the book
  (not from a footnote) marks it Finished. Unmarked books can be classified manually
  or by opening them.
- State is keyed by the raw complete path. Renames performed through Browse Files
  on the device, and the "Move finished books to /Read" move, carry the state
  sidecar (with bookmark/cache files and protected-book `.key`/`.rights` files)
  and roll back on failure; the book's clipping store moves with it
  (`ClippingStore::moveBook`)
  (`moveBookWithState()` in `src/util/BookStateMove.cpp`). The /Read destination
  skips names that already have leftover cache/bookmark files or nondefault
  Library reading/favorite marks. Unreadable marks also block reuse. A readable
  Unread/nonfavorite record is available, including a record left by resetting
  marks. The move transaction checks again before any state writes, so direct
  Browse Files renames have the same protection.
- Protection sidecars participate in the same move transaction, before the
  EPUB itself; old reading-state cleanup happens only after all moves succeed.
  Destination sidecars block reuse. This also keeps a sidecar failure from
  requiring a second book move into a path whose old marks could remain.
  The transaction stores a fixed pair of old/new sidecar paths on its existing
  checked heap allocation, avoiding larger stack arrays or allocations during
  rollback. External UUID relinking does not move protection sidecars.
- Both a device move and an external relink (below) delete the book's cached
  `sections/` folder before anything moves: cached pages store image paths under
  the old cache folder. If the delete fails the move fails, and pages that
  survive a partial delete are still valid at the unchanged path; a retry
  finishes the job. A move that fails later keeps its cache at the old path
  without sections. Each chapter is laid out again when it is next opened;
  `book.bin`, reading progress and extracted images are kept.
- Books renamed or moved outside the device (a Calibre re-export after a title or
  author edit) keep their state when the book names a UUID (see "Relinking after
  external renames" below); a file without a UUID does not.

### Relinking after external renames

The Library refresh already pairs a vanished entry with a new one by book UUID (a
size match is the fallback and only keeps the "Added" position). For each pair
matched by UUID, `buildLibraryIndex` journals the old path during reconciliation
(`/.crosspoint/library.stage.r`, removed on every exit), and once the new index is
installed calls the caller's `RenameHandler` with the old path and the new path
read back from the installed record, which must carry the same UUID. Size-only
matches are never reported: a wrong pairing would give one book another's
bookmarks and progress.

The handler used by the Library and Home refreshes (`relinkRenamedBook`,
`src/util/LibraryRelink.cpp`) calls `relinkBookState()`
(`src/util/BookStateMove.cpp`), which moves the reader cache, the bookmark files,
the clipping store (`ClippingStore::moveStores`, all of its `.bak`, `.tmp`,
`.deleted` and `.migrate.bak` files) and the reading state to the new path with
rollback on failure (a rollback that itself fails on the card is logged and can
leave some store files at the new path), deletes the old reading state, repoints the Recent entry and
the open-book path. It relinks only when the old book is gone, the new book
exists, the old path has state (clippings count) and the new path has none: state
already built at the new path, including a clipping store, is left alone and the
old state stays orphaned. A relink never moves the clippings of the book the
reader has loaded. `isBookPathFree` also treats leftover clippings as used, so
the /Read move picks another name. The Library entry runs the refresh before pruning missing
Recent entries, so a renamed book stays in Recent.

Cost: one journal record per UUID rename (about 20 bytes plus the old path) on SD,
nothing kept in RAM, and a handful of existence checks per renamed book. Not
covered: books without a UUID, and a rename plus a same-UUID copy elsewhere (the
first match wins).

The journal is temporary: a failed relink after index installation can lose its
retry mapping. Removing old-path marks after a committed move is best effort;
failed cleanup can leave stale marks. Durable replay and power-loss recovery
are separate work in [issue #12](https://github.com/endqwerty/crosspoint-reader/issues/12).

### Copying a Calibre export

Use `scripts/sync-calibre-library.sh` with a dedicated books folder. It resolves
existing destination aliases before rejecting source/destination overlap,
device-cache paths and card roots. A missing final books folder is supported
when its parent exists. Dry runs do not create that folder.

With `--delete`, deletion is a second rsync pass that copies nothing and runs
only when the copy pass succeeded (GNU rsync's `--delete-after` deletes even
after a failed copy). Temporary fixtures on Apple openrsync and GNU rsync verify
that a failed receiver write or destination conflict retains the old renamed
EPUB, and successful transfers precede deletions. This is not a power-loss transaction. Hidden files and
non-EPUB sidecars are excluded; the existing AppleDouble cleanup still runs
after a successful sync. UUID rename notices describe the firmware's relinking
conditions, not a guarantee of recovery. Eject the card safely before reading.

### End-of-book suggestions

The "Continue with" menu on a book's last page (EPUB and XTC readers) offers up to
three books from the Library index, so it works when every book sits in its own
folder (Calibre's `Author/Title/file.epub` layout), where a sibling-file scan
finds nothing (`lib/LibraryIndex/LibraryFollowOns.cpp`, used by
`EndOfBookOptions`):

1. The later volumes of the book's series, in series order (fractional positions
   included).
2. If none, the same author's later titles in author order. Books with no author
   identity (initials-only names) get none.
3. If the index has no answer (not built, book not indexed, nothing follows), the
   earlier behavior: later files in the same folder, in file-browser order.

While the menu shows, a short Power click bound to a reader shortcut (Footnotes,
Create Clipping, Bookmark, Sync, Reader Menu) opens the selected row, because
those shortcuts are inactive there. Boards where one pin is both Back and Power
keep Back. Other Power actions are unchanged.

Finished books and files no longer on the card are skipped. The menu is built once
per reader session at the end of the book from the index as last built; it does
not trigger a rebuild. Series membership needs an index built with book metadata
on. Cost: one index open, two bounded record scans to locate the book (the second
only for the author fallback) and at most 16 rows examined after it; nothing
library-sized stays resident.

### Browse Files: "Search folders and files"

- The first Browse Files row. Enter prefixes of one or more filename words; the
  open folder and all subfolders are searched, matching folder names and supported
  filenames (ASCII case and Latin accents ignored). Results show relative paths, so
  duplicate names stay distinct. Tapping a folder browses it; a file opens it.
- Back cancels an in-progress scan or clears completed results. Cancelling the
  keyboard keeps the query; entering a folder clears it; empty input restores
  normal browsing. Search stays available with no results.
- Book contents and metadata are not inspected. A matching parent does not make its
  children match. The firmware picker is unchanged.
- The search row is indexed separately from results; opening, deletion,
  return-to-folder selection and the firmware picker account for that offset. The
  query is drawn in the full-width subtitle slot (a trailing value slot overflowed
  the row with long queries).

## Index design

### Build pipeline (`LibraryBuilder`)

- **Shared traversal** over the card (`.epub`, `.txt`, `.md`, `.xtc`; hidden entries,
  macOS `._*` sidecars and the root folders `fonts`, `dictionaries`, `plugins`,
  `sleep` and `sleep-overlay` in any letter case excluded), at most five folder
  levels below the root (a corrupted FAT can contain a self-referencing
  directory). Each level keeps its directory handle open while it walks its
  subfolders, so a folder-per-author card is not reopened and re-seeked after
  each one (upstream `#4603`, adapted: an unreadable folder still fails the
  build). The probe checks for changes without staging. A rebuild walks
  again and streams records into
  `/.crosspoint/library.stage` in discovery order. The prior matching table stays
  in memory through reconciliation; full metadata records are not retained.
- **Duplicate dirents** are dropped using a fixed 1,024-key, fallible 8 KiB
  buffer per directory. If allocation fails or the cap is exceeded, the build
  continues with `DEDUP_DEGRADED`; a damaged FAT may then show duplicates but no
  real book disappears.
- **Metadata** parsing stops at the end of `<metadata>`, before the manifest; no
  spine, TOC, CSS or section cache is built. Changed EPUBs are parsed from the
  package, never from a stale path-keyed reader cache. Metadata is reused only when
  the path fingerprint, size, nonzero FAT timestamp, format/fold version, metadata
  mode and expected extraction status all match.
- **Title fallback** is materialized only when metadata supplied no title; reused
  records keep their stored folded key without rebuilding the stem.
- **Unchanged library**: a read-only probe uses the same walker and metadata reuse
  checks as a rebuild. When the probe runs and every record reuses metadata,
  counts match and no limit or unreadable entry was seen, no staging file is
  opened and the live index stays
  byte-for-byte unchanged. Cached metadata and series reads still validate the
  previous index. Recovery and stale-file cleanup run before the probe.
  A mismatch restarts the staging walk after resetting counts and prior matches.
  Read or directory failures abort without replacing the index. The probe is
  skipped when no prior index exists, that index is partial, or duplicate-key
  allocation failed. Refresh remains a freshness check, not a forced reread.
- **Reconciliation** with the prior index reads all prior records contiguously
  (temporarily storing `nameOff` in the `PriorEntry::pathHash` slot), then resolves
  path hashes in a second pass, then sorts. This avoids alternating between the
  record and name-blob regions. Books whose path is new are matched first by book
  UUID (never pairing two different UUIDs), then by exact file size, to keep their
  place in Added; otherwise they are new. Arrival order uses file modification
  time with `firstSeen` breaking ties.
- **Install** is write-then-rename: `library.new` is written and verified against
  `selfSize`, the previous index moves to `library.bak`, and a failed rename rolls
  back. An interrupted install is recovered on the next build. Any staging, sort
  allocation (where not degradable), read/seek or short-read failure leaves the
  previous index in place.
- Long phases call `delay(1)` every 32 work units so the idle task runs; the
  reconciliation pass counts two reads per unit to keep that cadence.

### Author identity, spelling vote and surname order

- Each record's author key is upstream's (`#3856`): an 8-byte sum of the hashes of
  the name's cleaned, folded words, ignoring initials, so "Victor Hugo" and "Hugo
  Victor" group together without merging unrelated authors that share a word. It
  replaced the fork's own fingerprint on 2026-12-30.
- A per-run vote (up to 16 spellings) chooses one display spelling per identity.
  The canonical source maps to itself; unknown/initials-only authors and degraded
  spelling allocation keep self-mappings. The surname sort key is computed only at
  canonical positions and then copied to the other members (all canonical keys are
  filled before copying, so sources may precede or follow destinations).
- Surname order uses its own 12-byte prefix, then canonical identity, then title
  ordinal, keeping each author's books contiguous even when surnames share a prefix.
- Output passes reuse the current staged record when it supplies its own chosen
  spelling; otherwise they read only the adjacent author length and 128-byte author
  field (a compile-time layout assertion protects that adjacency). Author cleanup is
  still applied to cached names, because a valid name truncated at 128 bytes can
  expose a trailing space.
- The fold/sort revision is bumped whenever folding or ordering changes; an older
  revision rebuilds once while preserving `firstSeen` and reading positions.

### Series

- Uses upstream's Calibre series precedence and explicitly series-typed EPUB 3
  collections/refinements. Untyped collections are not inferred to be series.
  Eight bounded candidate slots retain declaration/refinement order without
  a growing vector. The sync parser caps metadata at 512 bytes; the Library
  adapter ignores series longer than 255 bytes before composing or hashing them,
  so sync's truncated prefix cannot merge unrelated Library identities.
  The Library collapses XML whitespace in the selected name; an empty result
  has no series, without changing upstream's source precedence. Numeric positions
  follow upstream's finite floating-point interpretation: comma fractions,
  suffixes such as `3 of 7`, and trailing-space numbers are rejected. The adapter
  rounds nonnegative positions to hundredths and clamps to 655.34 without a
  scientific-notation text round-trip; negative positions are treated as no position.
  Fold revision 7 reparses cached metadata while preserving arrival history.
- Series identity is a digest of the full normalized name persisted before display
  truncation, so unrelated series sharing a long prefix do not merge. The ordering
  key is a 16-byte folded prefix plus that digest; this is deterministic but not
  full lexicographic order for names sharing 16 bytes, and not collision-proof
  against adversarial names.
- Series data is not added to reader Page/Section objects. Standalone-only
  libraries allocate no series maps or keys. Malformed series references stop
  installation rather than being converted to standalone books.

### Read side (`LibraryIndexFile`)

- Holds one file handle and header and reads individual fixed 128-byte records.
- **Rank cache**: a fixed 32-entry (64-byte) member window batches adjacent
  Author/Added/Series ranks; Title order is arithmetic. Both directions share the
  window; absolute offsets distinguish the tables. It is published only after a
  complete fill and discarded on close and on any failed seek/read. A random access
  can read up to 64 bytes for one rank.
- **Folder paths**: resolving folder N uses a fresh 64-byte stack window for nearby
  length bytes, never extending past the folder section or the current 512-byte
  sector. The selected folder reuses bytes already in that window and reads only
  its remaining suffix. The complete path is assembled in the caller's output
  string, with at most 511 bytes of content (255 folder + slash + 255 filename).
  Existing capacity is retained; there are no temporary folder/name strings or
  persistent folder caches. Root/trailing slashes use `joinLibraryPath` semantics.
  Failures leave the returned path empty.
- **Field reads** (`readFields`): one 64-byte stack buffer combines short fields
  and length bytes; spans of at least 64 bytes remaining are read directly into the
  pre-sized output string. Length checks precede copying; failure clears all
  outputs.
- **Read contracts**: `readAuthor` and `readSourceAuthor` return true for a valid
  empty value and false only for malformed records, closed handles or I/O failure.
  `readTitle` keeps false-on-empty because callers use it for filename fallback.
  Every caller (heading, drill-down, search, grouping) must check the return value;
  an unreadable author must never be shown as Unknown author.
- **Recent lookup** (`recentRowsFor`): up to 16 identities in two chunked passes
  with a fallible temporary 4 KiB buffer; no lookup cache is kept.
- **Refresh anchors** (`rowsForPaths`): at most two paths. One checked 4 KiB chunk
  is reused for 32-record and permutation reads. The first pass uses filename length
  and old size to avoid most hash reads; a second pass covers changed-size records
  so in-place edits are still found. Hash matches are confirmed against the full
  path; permutations are checked for out-of-range, duplicate and missing ordinals
  before results are published.

### UI side (`LibraryListActivity`)

- One render lock is held across input dispatch (index seeks, tab changes,
  filter/group maps, touch callbacks). Activity-result callbacks lock independently
  because the manager invokes them unlocked. Changed row maps invalidate old touch
  routing.
- The index handle is released while a child activity (menu, details, keyboard)
  is open and reopened on return.
- **Grouping** (`buildGroupStarts`) reads every book's ordinal and series reference
  but validates the shared series entry only once per contiguous run; disjoint runs
  revalidate, and no validation state survives a rebuild. Distinct identities with
  identical labels stay separate. A missing or corrupt reference, or a failed author
  read, aborts grouping and shows "Library view unavailable". Group scans yield every
  32 books.
- **Search** (`filterBooks`) remembers the last consulted series ID and its match
  result within one pass; this resets for every new pass. `foldInto` reuses a
  caller-owned output string (input must not alias the output; empty input clears
  it). Partial results are discarded on any read failure.
- Only the selected group's caption and the visible window's row strings are
  materialized. The author heading is built in place in the retained row string
  (reserve final size, rotate, insert) with no temporaries.
- **Details** prepares its text only when opened: one exact-size nothrow buffer,
  capped at 8 KiB; oversized or embedded-NUL input fails visibly rather than being
  shortened. Paging borrows spans of that buffer. It uses the SDK TextArea, whose
  walker measures complete codepoints and wraps at the same 220-byte bound used for
  drawing, so no bytes become unreachable and oversized glyphs still progress.

### Book state (`LibraryBookState`)

- One 16-byte record per book under `/.crosspoint/library-state/`, separate from
  the rebuildable index. A missing record means unread and not favorite. Corrupt
  records fail rather than silently resetting.
- Writes use exact-sized path buffers and no extra heap; they validate a closed
  `.new`, recover a valid `.bak` before replacing a corrupt main record, and install
  by rename with rollback. Unchanged state is not written.

### Refresh session (`LibrarySession`)

Two atomic 32-bit generations. A build captures `refreshToken()` before scanning
and reports `reconciled(success, token)`; a mutation that arrives during a
successful build leaves refresh pending. The persistent dirty marker is cleared
only if no newer invalidation occurred. After the cover-grid Home successfully
builds and reopens a missing index, it reports completion the same way. Library
can then skip its initial session scan. A newer invalidation, dirty marker,
invalid index or metadata-mode change still requires a refresh.

## Memory and I/O budgets

These are allocation bounds, not measured device peaks. File handles, firmware
state, allocator overhead and temporary strings are additional.

| Item | Bound | Lifetime |
| --- | --- | --- |
| Prior-index reconciliation | 16 B/book (64 KiB at 4,096) | Released before sorting |
| UUID match table | per unmatched prior entry | Rebuild only |
| Duplicate keys | 8 KiB | Walk only |
| Open directory handles | one per walked level (at most six) plus the entry being read | Walk only |
| Title / author sort keys | 14 B/book each (57,344 B), phase-local, sequential | Rebuild only |
| Series sort keys | 24 B/series book (98,304 B max) | Rebuild only |
| Worst-case simultaneous series-phase arrays | 147,456 B (series keys, three u16 series maps, title order, arrival order, resolved `firstSeen`) | Rebuild only |
| Modification-time array | 4 B/book; falls back to `firstSeen` if unavailable | Rebuild only |
| Staging record, name buffer | one heap `StagedEntry`, 512 B | Probe and rebuild |
| Rank cache | 64 B + bookkeeping inside the index object | While Library open |
| Filter row map, group-start map | u16 per row, 8 KiB each max | Released with the activity |
| Refresh / Recent lookup chunk | 4 KiB | Per call |
| Details text | ≤ 8 KiB | Details activity |
| Browse Files search | 256 results, 256 pending dirs, 16 KiB path bytes each, 1,024 B max path; ~44 KiB during a scan on 32-bit | Search activity |

Design reasons:

- Sort arrays and staging records exceed the task stack budget; static storage
  would pin scarce DRAM, so they are fallible heap allocations released between
  phases. The metadata parser is also heap-allocated because its bounded staging
  tables exceed the stack.
- The fixed 128-byte record lets record *k* be found at `recordStart + 128k` and 32
  records tile a 4 KiB aligned read; series data lives in separate sections rather
  than widening the record.
- The refresh snapshot holds two strings only during refresh; fixed stack copies
  would exceed the C3 stack and member buffers would retain memory outside refresh.
- Browse Files search reserves both work vectors to their bounds up front, walks
  iteratively (queued relative paths, no recursion), and holds at most one directory
  handle and one entry handle. Each input-loop pass does at most eight steps and
  stops after 20 ms; one SD call can still block. Traversal never holds the render
  lock; the sorted list is published under the lock. Results keep raw SD bytes for
  opening and deletion; NFC is applied only to display copies. Every scanner close
  is guarded by a valid-handle check (closing a default `HalFile` asserts).

Nothing in the Library runs during active reading: no background task, no search
heap, no periodic scan. All Library allocations are released when the activity is
destroyed to open a book.

## Failure handling

- Unreadable book entries are skipped and mark the index partial; an unreadable
  directory aborts the scan and keeps the previous index, with a rebuild error shown.
- `LIMITS_REACHED` marks a partial scan (another eligible book beyond 4,096, depth
  beyond five, or a skipped entry). Exactly 4,096 books is not partial.
- Sort allocation failure sets `RANKS_DEGRADED`: affected orders fall back to walk
  order and the header says "unsorted"; tabs remain touch-reachable.
- Deleting the last book installs an empty index.
- Allocation, index-read or degraded-sort failures in grouping or search show an
  unavailable view rather than a partial directory or unrelated books; Title and
  Added navigation remain available.
- Refresh lookup failures (OOM, short read, seek error, malformed permutation or
  path offset) publish no partial result.

## Limits and known gaps

- Hard ceiling of 4,096 books (u16 ordinals), pending an external-sort design.
- Entering Library after a card change enumerates the card and writes staging
  files; metadata reuse avoids EPUB parsing, not all SD I/O, so large cards take
  longer to open. A late mismatch or removal adds almost a full directory walk.
  Books with unknown timestamps or failed metadata extraction keep paying for a
  probe prefix on each refresh. The 750-book host fixture avoids 759,750 staging
  bytes on an unchanged refresh; a last-book modification increases directory
  entries visited from 1,578 to 3,156. These are storage-fake operation counts,
  not device timings. The probe adds no per-book allocation and shares the
  existing freshness rules; it does not reconstruct staged records from a
  separate saved traversal.
- A same-size replacement that preserves its FAT timestamp reuses stale metadata
  until the index is reset.
- State and progress follow raw paths; external renames and moves keep them only for books that name a UUID.
- Series and author digests are probabilistic identities.
- The HAL does not distinguish end-of-directory from an entry read failure, so that
  SD error is invisible to the Browse Files walker. Unreadable directories, skipped
  subtrees (pending limit) or a result limit (stops at the first excess match) show
  "Partial results. Try a smaller folder."; truncated or unreadable names are
  skipped.
- Not established by host tests: physical SD latency, e-ink/touch behavior, peak
  device heap and largest free block (target > 50 KiB free during repeated Library
  and search entry/exit on X4 Pro).

## Code and tests

Code:

- `lib/LibraryIndex/` — `LibraryFormat.{h,cpp}`, `LibraryBuilder.{h,cpp}`,
  `LibraryIndexFile.{h,cpp}`, `LibraryText.{h,cpp}`, `LibraryBookState.{h,cpp}`,
  `LibraryFollowOns.{h,cpp}`, `LibrarySession.h`
- `lib/Epub/Epub/parsers/ContentOpfParser.{h,cpp}`, `lib/Epub/Epub.cpp` (metadata-only
  parse)
- `src/activities/library/` — `LibraryListActivity`, `LibraryMenuActivity`,
  `LibraryBookDetailsActivity`
- `lib/FolderSearch/FolderSearch.h`, `src/activities/home/FileBrowserActivity.cpp`
- `src/activities/reader/EpubReaderActivity.cpp` (Reading/Finished marks, /Read move)
- `src/activities/reader/EndOfBookOptions.{h,cpp}` (end-of-book suggestions)
- `src/util/BookStateMove.{h,cpp}` (book move with cache, bookmarks and state; relink after an external rename)
- `src/util/LibraryRelink.{h,cpp}` (rename handler for the Library refresh)
- SDK TextArea wrapping lives in `freeink-sdk`.

Host tests (`test/`): `library_format`, `library_index_file`, `library_builder`
(including `LibraryStagingTest.cpp`, which compiles the production builder TU to
reach `stageRecord`), `library_text`, `library_book_state`, `library_ui`,
`library_details`, `library_follow_ons` (real index builds with one folder per book), the `LibraryRenameRelinkTest` cases in `library_builder`, the `RelinkBookStateTest` cases in `file_browser`,
`content_opf_parser`, `folder_search`, `file_browser`.

`test/library_index_file` links the real text/path helpers and checks path bytes
against `joinLibraryPath`, including root, trailing slashes, UTF-8, maximum-length
names, scan boundaries and every read/seek failure. Path allocation checks reuse
one output string and include a cold maximum-length path as a positive control;
they use the shared heap counter's ASan hooks when sanitized.

`test/library_ui` extracts production methods (e.g. `readAuthor`, grouping,
filtering, refresh capture/restore, `formatAuthorHeading`) through `extract.py`;
changes to the index source regenerate the extraction, so UI tests exercise the
real read contracts rather than duplicated logic. Allocation-count tests include a
positive control so a blind counter fails; under ASan they use the allocator hook
because libc++ dylib allocations bypass the operator-new counter.
`test/library_details` extracts the production UITheme safe-area helper so its four
orientation checks exercise the real calculation.

## Attribution

- **Series metadata and indexing** adapt upstream
  [PR #3059](https://github.com/crosspoint-reader/crosspoint-reader/pull/3059),
  reviewed head `8a51da298ca19a6b69290b05012970a080974c6b`, by
  **Kenton Hamaluik <kenton@hamaluik.ca>**. Retain this human co-author.
- **Indexed Library**: [PR #2878](https://github.com/crosspoint-reader/crosspoint-reader/pull/2878)
  is oreglio's original indexed Library implementation (later split into smaller PRs);
  [PR #2885](https://github.com/crosspoint-reader/crosspoint-reader/pull/2885) is the
  standalone text core merged into the Library integration branch;
  [PR #3366](https://github.com/crosspoint-reader/crosspoint-reader/pull/3366) is
  Uri Tauber's Library integration, integrated at head
  `ad949bdd2c43d85fe53d81e08bb73a7874b1c25f` (upstream as `652ae0d8`).
  `lib/LibraryIndex/LibraryText.{h,cpp}`, its original host tests and
  `utf8DecomposedBase()` were first reused from PR #3366's head
  `9601f6f0ba9891ad5a6b7de13b19b418ae65322b` under the project's MIT license.
  Human authors verified from Git: Uri Tauber `uritaube@gmail.com`, Aurelien Sorce /
  oreglio `aurelien.sorce@gmail.com`, Leopoldo Pla Sempere
  `leopoldoplasempere@gmail.com`, and Justin Mitchell `justin@jmitch.com`.
  The Browse Files search integration and `FolderSearch` tests are local additions.
- **Larger keyboard** formerly used by Library and Browse Files search:
  [PR #3506](https://github.com/crosspoint-reader/crosspoint-reader/pull/3506), head
  `5a07daadfcb76d9c38097cb6f7a4e8bb0e03bbf1`, by Justin Mitchell `justin@jmitch.com`.
  Superseded by upstream's keyboard redesign (#3755); the fork now uses upstream's
  keyboard unchanged.
- **Always Next taps**, integrated alongside the Library:
  [PR #3513](https://github.com/crosspoint-reader/crosspoint-reader/pull/3513), head
  `f41d313b9c21ad71806b5d70f26ed6aef66d9db7`, by piJoe `git@r3l.dev`.
  Superseded by upstream's tap zones (#4820); the fork no longer migrates the old
  "tap always next" setting.
- **Calibre title/author sort and book UUID** parsing rules follow upstream PR #3757;
  the fork commit credits **Nolan Hawkins <nolanhhawkins@gmail.com>** (from the
  commit trailer; not listed in the revision docs).
- Prior art reviewed but not imported: [CrossVi](https://github.com/tvhdc/crossvi)
  (X3/X4 firmware with Library search); upstream PRs #3651 (file-as sorting) and
  #3707 (language-aware articles).
