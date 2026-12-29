#pragma once

#include <cstdint>
#include <optional>

// Back navigation is shared by ordinary links and temporary footnote excursions.
// The loop task owns the positions; the landing fields are guarded by the render lock.
class ReaderNavigationHistory {
 public:
  enum class Jump { Link, Footnote };
  struct Position {
    int spineIndex;
    int pageNumber;
    Jump jump;
    int pageCount;
    std::optional<uint32_t> visibleTextOffset;
  };

  static constexpr int CAPACITY = 3;
  // links.bin entries. Files from upstream and older builds have no text offset.
  static constexpr int ENTRY_BYTES = 8;
  static constexpr int PAGE_ONLY_ENTRY_BYTES = 4;
  static constexpr uint32_t NO_TEXT_OFFSET = UINT32_MAX;

  bool empty() const { return count == 0; }
  int size() const { return count; }
  void clear() {
    count = 0;
    landingPending = false;
    landing.reset();
  }
  // Oldest first; index must be below size().
  const Position& at(int index) const { return positions[index]; }

  void push(int spineIndex, int pageNumber, Jump jump, int pageCount = 0,
            std::optional<uint32_t> visibleTextOffset = std::nullopt) {
    if (count == CAPACITY) {
      // Keep the outermost note's resume point even when nested navigation fills the history.
      const int evict = positions[0].jump == Jump::Footnote ? 1 : 0;
      for (int i = evict; i < count - 1; ++i) positions[i] = positions[i + 1];
      --count;
    }
    positions[count++] = {spineIndex, pageNumber, jump, pageCount, visibleTextOffset};
  }

  std::optional<Position> pop() {
    if (empty()) return std::nullopt;
    return positions[--count];
  }

  // A link was just followed: the next committed page is where it landed.
  void expectLanding() { landingPending = true; }
  // The reader moved on before that page was shown.
  void cancelExpectedLanding() { landingPending = false; }
  // Render task: a page is on the panel.
  void recordLanding(int spineIndex, int pageNumber, std::optional<uint32_t> visibleTextOffset = std::nullopt) {
    if (!landingPending) return;
    landingPending = false;
    landing = Landing{spineIndex, pageNumber, visibleTextOffset};
  }
  // Loop task: landing on a page a recorded jump started from is a return, such as a note's own
  // back link. Drop that jump and every later one, as repeated Back presses would.
  // Returns whether any were dropped.
  bool settleLanding() {
    if (!landing) return false;
    int kept = count - 1;
    while (kept >= 0 && !landing->shows(positions[kept])) --kept;
    landing.reset();
    if (kept < 0) return false;
    count = kept;
    return true;
  }

  const Position* footnoteOrigin() const {
    for (int i = 0; i < count; ++i) {
      if (positions[i].jump == Jump::Footnote) return &positions[i];
    }
    return nullptr;
  }

 private:
  struct Landing {
    int spineIndex;
    int pageNumber;
    std::optional<uint32_t> visibleTextOffset;
    // After a reflow the same page number can hold other text.
    bool shows(const Position& position) const {
      return position.spineIndex == spineIndex && position.pageNumber == pageNumber &&
             (!position.visibleTextOffset || !visibleTextOffset || position.visibleTextOffset == visibleTextOffset);
    }
  };
  Position positions[CAPACITY]{};
  int count = 0;
  bool landingPending = false;
  std::optional<Landing> landing;
};
