#include "BookStateMove.h"

#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <LibraryBookState.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <functional>
#include <iterator>
#include <string_view>

#include "BookmarkUtil.h"
#include "ClippingStore.h"

std::string getBookCachePath(const std::string& path, const std::string& identitySourcePath) {
  if (FsHelpers::hasReflowableBookExtension(std::string_view(path))) {
    // Only the book's own lookup may move a path-only cache from older firmware to the new key.
    return identitySourcePath == path ? Epub::findCachePath(path, "/.crosspoint")
                                      : Epub::makeCachePath(path, "/.crosspoint", identitySourcePath);
  }
  if (!FsHelpers::hasXtcExtension(path)) return "";
  return std::string("/.crosspoint/xtc_") + std::to_string(std::hash<std::string>{}(path));
}

namespace {
constexpr int STATE_PATH_COUNT = 4;
constexpr const char* BOOK_SIDECAR_SUFFIXES[] = {".key", ".rights", ".meta.json"};
constexpr size_t BOOK_SIDECAR_COUNT = std::size(BOOK_SIDECAR_SUFFIXES);

bool hasReadingState(const library::BookState& state) {
  return state.favorite || state.reading != library::ReadingState::Unread;
}

// Path-keyed state beside a book: reader cache, then bookmark primary, backup and staging files.
void getStatePaths(const std::string& bookPath, const std::string& identitySourcePath, const bool withBookmarks,
                   std::string (&paths)[STATE_PATH_COUNT]) {
  paths[0] = getBookCachePath(bookPath, identitySourcePath);
  if (!withBookmarks) return;
  paths[1] = BookmarkUtil::getBookmarkPath(bookPath);
  paths[2] = paths[1] + ".bak";
  paths[3] = paths[1] + ".new";
}

// The move owns a bounded set of paths only while it runs. Keeping this
// transaction on the heap avoids a large task-stack frame.
class RenameState {
 public:
  // includeClippings moves the clipping stores of a book renamed outside the device;
  // an on-device move leaves them to ClippingStore::moveBook.
  // identitySourcePath is the book file as it exists while the move runs; it names both cache directories.
  RenameState(const std::string& oldPath, const std::string& newPath, const std::string& identitySourcePath,
              const bool includeBookSidecars, const bool includeClippings = false)
      : oldKey(library::bookStateKey(oldPath)), newKey(library::bookStateKey(newPath)) {
    const bool withBookmarks = FsHelpers::hasReflowableBookExtension(std::string_view(oldPath));
    if (includeClippings && withBookmarks) {
      oldBook = oldPath;
      newBook = newPath;
    }
    getStatePaths(oldPath, identitySourcePath, withBookmarks, oldPaths);
    getStatePaths(newPath, identitySourcePath, withBookmarks, newPaths);
    withSections = withBookmarks && oldPaths[0] != newPaths[0];
    if (includeBookSidecars && withBookmarks) {
      for (size_t i = 0; i < BOOK_SIDECAR_COUNT; ++i) {
        oldSidecars[i] = oldPath + BOOK_SIDECAR_SUFFIXES[i];
        newSidecars[i] = newPath + BOOK_SIDECAR_SUFFIXES[i];
      }
    }
  }
  ~RenameState() {
    if (committed) return;
    if (clippingsMoved && !ClippingStore::moveStores(newBook, oldBook)) {
      LOG_ERR("BookMove", "Failed to roll back clippings: %s", oldBook.c_str());
    }
    for (size_t i = BOOK_SIDECAR_COUNT; i-- > 0;) {
      if (sidecarsMoved[i] && !Storage.rename(newSidecars[i].c_str(), oldSidecars[i].c_str())) {
        LOG_ERR("BookMove", "Failed to roll back book sidecar: %s", oldSidecars[i].c_str());
      }
    }
    for (int i = STATE_PATH_COUNT - 1; i >= 0; --i) {
      if (moved[i] && !Storage.rename(newPaths[i].c_str(), oldPaths[i].c_str())) {
        LOG_ERR("BookMove", "Failed to roll back rename state: %s", oldPaths[i].c_str());
      }
    }
    if (stateWritten && !library::writeBookState(newKey, previousState)) {
      LOG_ERR("BookMove", "Failed to restore rename target reading state");
    }
  }
  bool prepare() {
    for (size_t i = 0; i < BOOK_SIDECAR_COUNT; ++i) {
      if (!newSidecars[i].empty() && oldSidecars[i] != newSidecars[i] && Storage.exists(newSidecars[i].c_str())) {
        LOG_ERR("BookMove", "Rename sidecar target already exists: %s", newSidecars[i].c_str());
        return false;
      }
    }
    for (int i = 0; i < STATE_PATH_COUNT; ++i) {
      if (!newPaths[i].empty() && oldPaths[i] != newPaths[i] && Storage.exists(newPaths[i].c_str())) {
        LOG_ERR("BookMove", "Rename state target already exists: %s", newPaths[i].c_str());
        return false;
      }
    }
    library::BookState state;
    if (!library::readBookState(oldKey, state) || !library::readBookState(newKey, previousState)) {
      LOG_ERR("BookMove", "Cannot read rename reading state");
      return false;
    }
    if (oldKey != newKey && hasReadingState(previousState)) {
      LOG_ERR("BookMove", "Rename target already has reading state");
      return false;
    }
    if (!library::writeBookState(newKey, state)) {
      LOG_ERR("BookMove", "Cannot preserve rename reading state");
      return false;
    }
    stateWritten = oldKey != newKey;
    if (withSections && !dropSections()) return false;
    for (int i = 0; i < STATE_PATH_COUNT; ++i) {
      if (oldPaths[i].empty() || oldPaths[i] == newPaths[i] || !Storage.exists(oldPaths[i].c_str())) continue;
      if (!Storage.rename(oldPaths[i].c_str(), newPaths[i].c_str())) {
        LOG_ERR("BookMove", "Failed to move rename state: %s", oldPaths[i].c_str());
        return false;
      }
      moved[i] = true;
    }
    for (size_t i = 0; i < BOOK_SIDECAR_COUNT; ++i) {
      if (oldSidecars[i].empty() || oldSidecars[i] == newSidecars[i] || !Storage.exists(oldSidecars[i].c_str()))
        continue;
      if (!Storage.rename(oldSidecars[i].c_str(), newSidecars[i].c_str())) {
        LOG_ERR("BookMove", "Failed to move book sidecar: %s", oldSidecars[i].c_str());
        return false;
      }
      sidecarsMoved[i] = true;
    }
    if (!oldBook.empty() && ClippingStore::hasStores(oldBook)) {
      if (!ClippingStore::moveStores(oldBook, newBook)) {
        LOG_ERR("BookMove", "Failed to move clippings: %s", oldBook.c_str());
        return false;
      }
      clippingsMoved = true;
    }
    return true;
  }
  void commit() { committed = true; }

 private:
  // Cached pages hold absolute image paths under the old cache directory, so a moved
  // book lays its sections out again. They go before anything moves: a partial
  // delete leaves only pages that are still valid at the unchanged path.
  bool dropSections() {
    const std::string sections = oldPaths[0] + "/sections";
    if (!Storage.exists(sections.c_str()) || Storage.removeDir(sections.c_str())) return true;
    LOG_ERR("BookMove", "Cannot drop cached sections: %s", sections.c_str());
    return false;
  }

  std::string oldPaths[STATE_PATH_COUNT], newPaths[STATE_PATH_COUNT];
  bool moved[STATE_PATH_COUNT]{};
  std::string oldSidecars[BOOK_SIDECAR_COUNT], newSidecars[BOOK_SIDECAR_COUNT];
  bool sidecarsMoved[BOOK_SIDECAR_COUNT]{};
  std::string oldBook, newBook;  // set only when the clipping stores move with the state
  bool clippingsMoved = false;
  uint64_t oldKey, newKey;
  library::BookState previousState;
  bool stateWritten = false;
  bool withSections = false;
  bool committed = false;
};
}  // namespace

bool isBookPathFree(const std::string& path, const std::string& identitySourcePath) {
  if (Storage.exists(path.c_str())) return false;
  std::string paths[STATE_PATH_COUNT];
  const bool withBookmarks = FsHelpers::hasReflowableBookExtension(std::string_view(path));
  getStatePaths(path, identitySourcePath, withBookmarks, paths);
  if (std::any_of(std::begin(paths), std::end(paths), [](const std::string& statePath) {
        return !statePath.empty() && Storage.exists(statePath.c_str());
      })) {
    return false;
  }
  if (withBookmarks) {
    for (const char* suffix : BOOK_SIDECAR_SUFFIXES) {
      paths[0].assign(path).append(suffix);
      if (Storage.exists(paths[0].c_str())) return false;
    }
    if (ClippingStore::hasStores(path)) return false;
  }
  library::BookState state;
  return library::readBookState(library::bookStateKey(path), state) && !hasReadingState(state);
}

bool relinkBookState(const std::string& oldPath, const std::string& newPath) {
  if (oldPath == newPath || Storage.exists(oldPath.c_str()) || !Storage.exists(newPath.c_str())) return false;
  const bool withBookmarks = FsHelpers::hasReflowableBookExtension(std::string_view(oldPath));
  std::string oldPaths[STATE_PATH_COUNT], newPaths[STATE_PATH_COUNT];
  // The old book is gone: its cache is found only if the renamed file kept its size and timestamp.
  getStatePaths(oldPath, newPath, withBookmarks, oldPaths);
  getStatePaths(newPath, newPath, withBookmarks, newPaths);
  const uint64_t oldKey = library::bookStateKey(oldPath);
  library::BookState oldState, newState;
  if (!library::readBookState(oldKey, oldState) || !library::readBookState(library::bookStateKey(newPath), newState)) {
    return false;
  }
  bool hasOldState = hasReadingState(oldState);
  bool newHasState = hasReadingState(newState);
  for (int i = 0; i < STATE_PATH_COUNT; ++i) {
    hasOldState = hasOldState || (!oldPaths[i].empty() && Storage.exists(oldPaths[i].c_str()));
    newHasState = newHasState || (!newPaths[i].empty() && Storage.exists(newPaths[i].c_str()));
  }
  if (withBookmarks) {
    hasOldState = hasOldState || ClippingStore::hasStores(oldPath);
    newHasState = newHasState || ClippingStore::hasStores(newPath);
  }
  if (!hasOldState) return false;
  if (newHasState) {
    LOG_DBG("BookMove", "Keeping existing state at %s; not relinking %s", newPath.c_str(), oldPath.c_str());
    return false;
  }
  auto state = makeUniqueNoThrow<RenameState>(oldPath, newPath, newPath, false, true);
  if (!state) {
    LOG_ERR("BookMove", "OOM: relink state");
    return false;
  }
  if (!state->prepare()) return false;
  state->commit();
  if (!library::removeBookState(oldKey)) LOG_ERR("BookMove", "Old reading state not removed: %s", oldPath.c_str());
  return true;
}

bool moveBookWithState(const std::string& oldPath, const std::string& newPath) {
  if (!Storage.exists(oldPath.c_str())) {
    LOG_ERR("BookMove", "Book source is missing: %s", oldPath.c_str());
    return false;
  }
  if (Storage.exists(newPath.c_str())) {
    LOG_ERR("BookMove", "Book target already exists: %s", newPath.c_str());
    return false;
  }
  auto state = makeUniqueNoThrow<RenameState>(oldPath, newPath, oldPath, true);
  if (!state) {
    LOG_ERR("BookMove", "OOM: move state");
    return false;
  }
  if (!state->prepare()) return false;
  if (!ClippingStore::moveBook(oldPath, newPath)) {
    LOG_ERR("BookMove", "Failed to move book: %s -> %s", oldPath.c_str(), newPath.c_str());
    return false;
  }
  state->commit();
  // The record now lives under the new path; a later book at the old path must not inherit it.
  const uint64_t oldKey = library::bookStateKey(oldPath);
  if (oldKey != library::bookStateKey(newPath) && !library::removeBookState(oldKey)) {
    LOG_ERR("BookMove", "Old reading state not removed: %s", oldPath.c_str());
  }
  return true;
}
