#pragma once

#include <Epub/PagePrefetchPolicy.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "../reader_ble_stub/ReaderBleStub.h"
#include "ReaderNavigationHistory.h"
#include "ReaderProgressState.h"

#define LOG_ERR(...) \
  do {               \
  } while (0)
#define LOG_DBG(...) \
  do {               \
  } while (0)
#define tr(value) #value
inline constexpr int UI_12_FONT_ID = 0;
namespace pluginevents {
inline bool endOfBookReplacer = false;
inline bool anyEndOfBookReplacer() { return endOfBookReplacer; }
}  // namespace pluginevents

namespace EpdFontFamily {
inline constexpr int BOLD = 1;
}
inline unsigned long millis() { return 1000; }
struct ReaderRenderSpec {
  int fontId = 1;
};
namespace BoardConfig {
inline struct {
  int statusBarOffsetY = 0;
} ACTIVE;
inline bool isEegoA4() { return false; }
}  // namespace BoardConfig
struct IncrementalDisplay {
  void controllerIdle() {}
};
inline IncrementalDisplay display;
struct IncrementalStatusBarSpec {
  bool textLaneVisible(bool) const { return true; }
};
struct IncrementalSettings {
  IncrementalStatusBarSpec statusBarSpec() const { return {}; }
  uint8_t screenMargin = 0;
  int getReaderFontId() const { return 1; }
  ReaderRenderSpec readerRenderSpec(int, int) const { return {}; }
};
inline IncrementalSettings SETTINGS;
struct IncrementalHeap {
  size_t freeHeap = 128 * 1024;
  size_t largest = 64 * 1024;
  mutable int freeReads = 0, largestReads = 0;
  size_t getFreeHeap() const {
    ++freeReads;
    return freeHeap;
  }
  size_t getMaxAllocHeap() const {
    ++largestReads;
    return largest;
  }
};
inline IncrementalHeap ESP;
struct HalMemory {
  struct HeapStats {
    size_t freeBytes;
    size_t largestBlockBytes;
  };
  static HeapStats getDefaultHeap() { return {ESP.getFreeHeap(), ESP.getMaxAllocHeap()}; }
};
// idlePrewarmTick() and backgroundBuildTick() hold a power lock while they work.
struct HalPowerManager {
  struct Lock {
    static inline int held = 0;
    Lock() { ++held; }
    ~Lock() { --held; }
    Lock(const Lock&) = delete;
    Lock& operator=(const Lock&) = delete;
  };
};
struct RenderLock {
  static inline bool busy = false;
  static inline bool failTryAcquire = false;
  enum class Mode { Blocking, Try };
  static inline unsigned tryAttempts = 0, peekCalls = 0;
  explicit RenderLock(Mode mode = Mode::Blocking) {
    if (mode == Mode::Try) ++tryAttempts;
  }
  bool ownsLock() const { return !busy && !failTryAcquire; }
  static bool peek() {
    ++peekCalls;
    return busy;
  }
};
struct GfxRenderer {
  struct FontCache {
    int releases = 0;
    int scans = 0, prewarms = 0, accumulatingScans = 0;
    int lookahead = 1;
    bool prewarmOk = true;
    struct Scope {
      FontCache* owner;
      bool endScanAndPrewarm() {
        ++owner->prewarms;
        return owner->prewarmOk;
      }
    };
    Scope createPrewarmScope(bool accumulate = false) {
      ++scans;
      if (accumulate) ++accumulatingScans;
      return {this};
    }
    int getIdleLookaheadPages(int) const { return lookahead; }
    void releaseSdFontCaches() { ++releases; }
  } fonts;
  std::map<int, int> ttfFonts;
  const std::map<int, int>& getTtfFonts() const { return ttfFonts; }
  FontCache* getFontCacheManager() { return &fonts; }
  struct FrameBufferLoan {
    explicit FrameBufferLoan(GfxRenderer&) {}
  };
  uint32_t loans = 0;
  uint32_t frameBufferLoanCount() const { return loans; }
  bool committed = true;
  int errors = 0;
  int emptyChapters = 0;
  int displays = 0;
  void clearScreen() {}
  bool frameAvailable = true;
  int scannedPages = 0;
  bool hasFrameBuffer() const { return frameAvailable; }
  int getScreenWidth() const { return 480; }
  int getScreenHeight() const { return 800; }
  void getOrientedViewableTRBL(int* t, int* r, int* b, int* l) const { *t = *r = *b = *l = 0; }
  void drawCenteredText(int, int, const char* text, bool, int) {
    if (std::string(text) == "STR_EMPTY_CHAPTER")
      ++emptyChapters;
    else
      ++errors;
  }
  void displayBuffer() { ++displays; }
  bool displayCommitted() const { return committed; }
};
struct UITheme {
  static uint8_t getReaderStatusBarHeight() { return 10; }
  static int getStatusBarOffsetY(const GfxRenderer&) { return BoardConfig::ACTIVE.statusBarOffsetY; }
  struct Metrics {
    int statusBarVerticalMargin = 0;
  };
  int indexingPopups = 0;
  int buildErrors = 0;
  static UITheme& getInstance() {
    static UITheme instance;
    return instance;
  }
  uint8_t getStatusBarHeight() const { return 10; }
  uint8_t getProgressBarHeight() const { return 2; }
  Metrics getMetrics() const { return {}; }
  void drawButtonHints(GfxRenderer&, const char*, const char*, const char*, const char*) { ++backHints; }
  int backHints = 0;
  void drawPopup(GfxRenderer&, const char* message) {
    if (std::string(message) == "STR_INDEXING") ++indexingPopups;
    if (std::string(message) == "STR_INDEX_FAILED") ++buildErrors;
  }
};
#define GUI UITheme::getInstance()
struct IncrementalStorage {
  enum class Cache { None, Partial, Complete };
  Cache cache = Cache::None;
  int totalPages = 100;
  int cachedPages = 0;
  int buildsStarted = 0;
  int fontReleasesAtStart = -1;
  int stateReads = 0;
  int chunks = 0;
  int pagesBuilt = 0;
  int chunksAtFullClock = 0;
  int largestChunk = 0;
  int pageReads = 0;
  int lastPageRead = -1;
  size_t idleReadHeapCost = 0;
  int retainAttempts = 0, retainedPages = 0, prefetchReleaseChecks = 0;
  bool startFails = false;
  bool chunkFails = false;
  bool allocationFails = false;
  bool readFails = false;
  int pagesAtOffset = 1;
};
inline IncrementalStorage* activeStorage = nullptr;
inline bool contactClosed = false;
inline bool buttonContactClosed() { return contactClosed; }
struct IncrementalGpio {
  bool touch = false;
  bool hasTouch() const { return touch; }
  bool isTouchHeldAt(float&, float&) const { return touch; }
};
inline IncrementalGpio gpio;
struct MappedInputManager {
  enum class Button { Back, Confirm, Left, Right, Up, Down, Power };
};
struct Epub {
  struct Spine {
    std::string href = "chapter.xhtml";
  };
  int getSpineItemsCount() const { return 3; }
  Spine getSpineItem(int) const { return {}; }
  size_t getCumulativeSpineItemSize(int spine) const { return (spine + 1) * 200000; }
};
struct Page {
  void render(GfxRenderer& renderer, int, int, int) { ++renderer.scannedPages; }
  uint32_t visibleTextOffset = 0;
  std::vector<int> footnotes;
  std::vector<int> links;
};
struct Section {
  IncrementalStorage& storage = *activeStorage;
  int currentPage = 0;
  int pageCount = 0;
  int built = 0;
  bool building = false;
  bool partial = false;
  bool complete = false;
  GfxRenderer& renderer;
  Section(const std::shared_ptr<Epub>&, int, GfxRenderer& renderer) : renderer(renderer) {}
  bool loadSectionFile(const ReaderRenderSpec&) {
    partial = storage.cache == IncrementalStorage::Cache::Partial;
    complete = storage.cache == IncrementalStorage::Cache::Complete;
    pageCount = complete ? storage.totalPages : storage.cachedPages;
    return partial || complete;
  }
  bool isPartial() const { return partial; }
  bool isBuilding() const {
    ++storage.stateReads;
    return building;
  }
  bool isBuildComplete() const { return complete; }
  bool hasHtmlCache() const { return true; }
  int estimatedTotalPages() const { return storage.totalPages; }
  template <typename Callback = std::nullptr_t>
  bool startBuild(const ReaderRenderSpec&, Callback = nullptr) {
    storage.fontReleasesAtStart = renderer.fonts.releases;
    ++storage.buildsStarted;
    if (storage.startFails) return false;
    building = true;
    complete = false;
    built = 0;
    return true;
  }
  bool loanOnBuild = false;
  bool buildSomeMore(int budget, bool (*)() = nullptr) {
    if (loanOnBuild) ++renderer.loans;
    ++storage.chunks;
    if (HalPowerManager::Lock::held > 0) ++storage.chunksAtFullClock;
    storage.largestChunk = std::max(storage.largestChunk, budget);
    if (storage.chunkFails) {
      building = false;
      return false;
    }
    const int pages = std::min(budget, storage.totalPages - built);
    built += pages;
    storage.pagesBuilt += pages;
    pageCount = std::max(pageCount, built);
    if (built == storage.totalPages) {
      complete = true;
      building = partial = false;
      pageCount = built;
    }
    return true;
  }
  std::optional<uint16_t> getPageForAnchor(const std::string&) const { return 4; }
  std::optional<uint16_t> findAnchor(const std::string&) const { return 4; }
  std::optional<uint16_t> findUnindexedAnchor(const std::string&) const { return std::nullopt; }
  // As in Section: during a build only the pages laid out so far are known.
  std::optional<uint16_t> findAnchorDuringBuild(const std::string&) const {
    return built > 4 ? std::optional<uint16_t>(4) : std::nullopt;
  }
  // Pages [offset / 100, offset / 100 + pagesAtOffset) start at the same offset, as
  // consecutive image-only pages do. As in Section, a running build knows only the pages
  // laid out so far, and the plain lookup returns the last known page at the offset. A partial
  // cache does not know offsets past its last page.
  std::optional<uint16_t> getPageForVisibleTextOffset(uint32_t offset) const {
    int page = static_cast<int>(offset / 100) + storage.pagesAtOffset - 1;
    if (building) page = std::min(page, built - 1);
    if (partial && !building && offset > static_cast<uint32_t>(pageCount - 1) * 100) return std::nullopt;
    if (page < 0) return std::nullopt;
    return page;
  }
  std::optional<uint16_t> getResumePageForVisibleTextOffset(uint32_t offset, int savedPage) const {
    const int first = static_cast<int>(offset / 100);
    if (savedPage >= first && savedPage < first + storage.pagesAtOffset && (!building || savedPage < built)) {
      return savedPage;
    }
    return getPageForVisibleTextOffset(offset);
  }
  bool buildReachedVisibleTextOffset(uint32_t offset) const { return built > static_cast<int>(offset / 100); }
  bool buildReachedResumePage(uint32_t offset, int savedPage) const {
    const int first = static_cast<int>(offset / 100);
    return built - 1 >= first + storage.pagesAtOffset || (built - 1 >= first && savedPage < built);
  }
  void abandonBuild() { building = false; }
  void clearCache() {}
  void releasePrefetchedPageIfLowMemory(size_t, size_t) { ++storage.prefetchReleaseChecks; }
  bool retainPrefetchedPage(int, std::unique_ptr<Page>, size_t freeHeap, size_t largestBlock) {
    ++storage.retainAttempts;
    if (building || !PagePrefetchPolicy::hasHeadroom(freeHeap, largestBlock)) return false;
    ++storage.retainedPages;
    return true;
  }
  std::unique_ptr<Page> loadPage(int page) {
    ++storage.pageReads;
    storage.lastPageRead = page;
    ESP.freeHeap -= std::min(ESP.freeHeap, storage.idleReadHeapCost);
    if (storage.readFails) return nullptr;
    auto result = std::make_unique<Page>();
    result->visibleTextOffset = page * 100;
    return result;
  }
};
template <typename T, typename... Args>
std::unique_ptr<T> makeUniqueNoThrow(Args&&... args) {
  if (activeStorage->allocationFails) return nullptr;
  return std::make_unique<T>(std::forward<Args>(args)...);
}
struct EpubReaderActivity {
  IncrementalStorage storage;
  std::shared_ptr<Epub> epub = std::make_shared<Epub>();
  std::unique_ptr<Section> section;
  GfxRenderer renderer;
  ReaderProgressState progressState;
  std::optional<ReaderProgressState::Position> displayedPosition;
  bool finishedScreenShown = false;
  bool lastSavedAtEnd = false;
  bool onLastPageOfBook() const { return false; }
  int currentSpineIndex = 1;
  int nextPageNumber = 0;
  std::optional<uint16_t> pendingPageJump;
  bool pendingLastPageJump = false;
  std::optional<uint32_t> pendingOffsetJump;
  std::optional<uint32_t> cachedVisibleTextOffset;
  std::optional<uint32_t> currentPageVisibleOffset;
  int cachedSpineIndex = 1;
  int cachedChapterTotalPageCount = 0;
  std::string pendingAnchor;
  bool pendingPercentJump = false;
  float pendingSpineProgress = 0.5f;
  bool pendingBuildError = false;
  bool pendingSyncSaveError = false;
  int pendingManualTurn = 0;
  ReaderNavigationHistory navigationHistory;
  bool bookFinished = false;
  bool automaticPageTurnActive = false;
  unsigned long lastPageTurnTime = 0;
  int8_t pendingTurnDirection = 0;
  struct {
    bool valid = false;
  } pagePrerender;
  bool pageShownWithGrays = false;
  uint8_t pageLoadRetryCount = 0;
  static constexpr uint8_t MAX_PAGE_LOAD_RETRIES = 3;
  bool partialRebuildStartFailed = false;
  int buildViewportWidth = 0, buildViewportHeight = 0;
  bool buildHeapPaused = false;
  bool buildPopupPending = false;
#include "ReaderIncrementalConstants.h"
  int pagesUntilFullRefresh = 7;
  std::vector<int> currentPageFootnotes, currentPageLinks;
  int currentPageLinkMarginLeft = 0, currentPageLinkMarginTop = 0;
  unsigned long lastRenderCompleteMs = 0;
  int idlePrewarmSpine = -1, idlePrewarmPage = -1, idlePrewarmOffset = 0;
  bool idlePrewarmBackward = false;
  int updates = 0, renderedPage = -1, saves = 0, savedPage = -1;
  EpubReaderActivity() {
    activeStorage = &storage;
    ESP = {};
    GUI = {};
    RenderLock::busy = RenderLock::failTryAcquire = false;
    RenderLock::tryAttempts = RenderLock::peekCalls = 0;
    bleturner::heapHeld = false;
    contactClosed = false;
    gpio.touch = false;
  }
  struct Input {
    struct Labels {
      const char *btn1, *btn2, *btn3, *btn4;
    };
    Labels mapLabels(const char* a, const char* b, const char* c, const char* d) { return {a, b, c, d}; }
    bool isPressed(MappedInputManager::Button) const { return false; }
  } mappedInput;
  bool pageRendered = false;
  void markPageRendered() { pageRendered = true; }
  void requestUpdate() { ++updates; }
  void discardOverlayPage() {}
  void settleOverlayRefresh() {}
  void updateBookmarkFlag() {}
  void renderStatusBar() {}
  void renderContents(std::unique_ptr<Page>, int, int, int, int) { renderedPage = section->currentPage; }
  bool saveProgress(int, int page, int) {
    ++saves;
    savedPage = page;
    return true;
  }
  enum class Overlay { None, Test };
  Overlay overlay = Overlay::None;
  bool pageBufferStale = false;
  void runIdlePrewarm() { idlePrewarmTick(); }
  void idlePrewarmTick();
  bool backgroundBuildWanted() const;
  bool buildTickHeapGate();
  bool resolvePendingSectionJump();
  void advanceSectionBuild();
  // One idle loop frame: start a deferred partial extension, then advance the build.
  void idleTick() {
    advanceSectionBuild();
    backgroundBuildTick();
  }
  int backgroundBuildFailedSpine = -1;
  bool anyButtonPressed() const;
  bool backgroundBuildTick();
  int roomRequests = 0;
  bool makeRoomForChapterBuild() {
    ++roomRequests;
    return true;
  }
  void showBuildPopup(GfxRenderer&, int&);
  bool skipLoopDelay();
  void renderBook();
  bool applyDeferredReposition();
  void clearDeferredReposition();
  void clearPendingNavigation();
  bool pageTurn(bool);
  bool pageTurnLocked(bool);
  bool skipPages(int);
  bool isAtEndOfBook() const;
  void onReturnFromEndOfBook();
};
