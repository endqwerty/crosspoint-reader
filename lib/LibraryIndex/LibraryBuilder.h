#pragma once

// Builds the CLX1 index from the SD card.
//
// The walk derives filename fallbacks and can read title and author metadata from
// EPUBs. Fresh metadata is reused from the previous index.
//
// Shape of the build, and why:
//
//   * One walker probes for an unchanged library, then stages a rebuild if needed.
//     Records stream to staging in discovery order. Prior matches stay in memory
//     through reconciliation; fallible sort arrays are released between phases.
//   * Duplicate directory entries are dropped. A damaged FAT can hand the same
//     file out twice — measured on a real card: 6 of 75 entries were duplicate
//     dirents resolving to one inode — and without this the shelf shows phantom
//     books that cannot be opened.
//   * Unreadable book entries are skipped. Unreadable directories fail the
//     scan so a transient card error cannot install an incomplete index.
//   * Install is write-then-rename, so an interrupted build leaves the previous
//     index untouched rather than a half-written one.

#include <cstdint>
#include <string>
#include <string_view>

#include "LibraryFormat.h"

namespace library {

// Directory levels below the scan root that are walked. The measured corpus is
// two deep (genre/author/book); the cap exists because a corrupted FAT can
// contain a directory that contains itself — also measured on the same card —
// and an uncapped walk would never return.
inline constexpr int LIBRARY_MAX_DEPTH = 5;

// Duplicate identities remembered while one directory is enumerated. The
// fixed, fallible allocation is 8 KiB at this cap; unlike std::vector it cannot
// grow into abort() when a damaged or unusually flat directory is scanned.
inline constexpr uint16_t LIBRARY_MAX_DEDUP_KEYS = 1024;

struct BuildStats {
  uint16_t books = 0;
  uint16_t folders = 0;
  uint16_t duplicatesDropped = 0;
  uint16_t unreadableSkipped = 0;
  bool limitsReached = false;
  uint32_t walkMs = 0;
  // Reconciliation against the previous index. Their sum over a rebuild with no
  // card changes should be: unchanged == books, everything else zero.
  uint16_t unchanged = 0;  // same full path: keeps its place in "Recently added"
  uint16_t added = 0;      // matched nothing, not even by size
  uint16_t renamed = 0;    // matched a leftover entry by size alone
  uint16_t removed = 0;    // previous entry no book claimed
  uint16_t enriched = 0;   // took its title or author from the book rather than the filename
  uint16_t parsed = 0;     // EPUB metadata reads performed by this build
  uint16_t metadataReused = 0;
  uint16_t uuidRenamed = 0;  // UUID-verified renames journaled for the rename handler (0 without one)
  uint16_t relinked = 0;     // of those, how many the rename handler reported as handled
  uint16_t series = 0;       // distinct series across the card
  uint16_t inSeries = 0;     // books belonging to one; the rest are standalones
  bool indexReplaced = false;
  bool ranksDegraded = false;
  bool dedupDegraded = false;
};

// Walk `rootPath`, write `/.crosspoint/library.idx`, and report what happened.
// The previous index, including its monotonic "recently added" counter, is read
// internally so callers cannot accidentally split one rebuild state across two
// file opens.
// `readMetadata` makes the walk prefer the title and author held inside each
// book over its filename. Unchanged metadata is reused from the prior index;
// changed EPUBs are parsed to the end of <metadata>, before the manifest,
// without building the reader's spine, TOC, CSS, or section caches.
//
// `onRenamed`, when given, is called after the new index is installed for each
// book that vanished from one path and appeared at another with the same book
// UUID, so path-keyed reading state can follow it. Renames matched by size
// alone are never reported: a wrong match would hand one book another's state.
// It returns whether it handled the pair.
using RenameHandler = bool (*)(const std::string& oldPath, const std::string& newPath);
bool buildLibraryIndex(const char* rootPath, BuildStats& stats, bool readMetadata = false,
                       RenameHandler onRenamed = nullptr);

// Live index path, shared by the builder and activity.
const char* libraryIndexPath();

// A successful book transfer marks the retained index stale. The next Library
// entry rebuilds it through the normal reconciliation path.
bool markLibraryIndexDirty();
bool isLibraryIndexDirty();

// Whether `path` passes the walk's filter: a book extension, and no hidden,
// system, or root-level generated file. Bare names are treated as root files.
bool isLibraryBookFile(std::string_view path);

}  // namespace library
