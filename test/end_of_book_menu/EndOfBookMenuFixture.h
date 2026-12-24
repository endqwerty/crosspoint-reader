#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>

struct CrossPointSettings {
#include "PowerActions.inc"
  enum { OFF = 0 };
  uint8_t shortPwrBtn = IGNORE;
  uint8_t longPressButtonBehavior = OFF;
};
inline CrossPointSettings SETTINGS;

struct MappedInputManager {
  enum class Button { Back, Confirm, Down, NavPrevious, NavNext };
  std::set<Button> released;
  bool powerClick = false;
  bool wasReleased(Button button) const { return released.count(button) != 0; }
  bool wasPressed(Button) const { return false; }
  bool wasPowerSingleClick() const { return powerClick; }
  unsigned long getHeldTime() const { return 0; }
};

namespace ReaderUtils {
constexpr unsigned long GO_HOME_MS = 1000;
}

struct ButtonNavigator {
  static int previousIndex(int index, int count) { return (index + count - 1) % count; }
  static int nextIndex(int index, int count) { return (index + 1) % count; }
};

struct EndOfBookOptions {
  enum class Action { None, Redraw, OpenBook, GoHome, LastPage };
  struct Route {
    bool routed = false;
    explicit operator bool() const { return routed; }
  };
  struct FollowOn {
    std::string path;
  };
  struct App {
    bool invalidated() const { return false; }
  } app;
  FollowOn followOns[1]{{"/next.epub"}};
  size_t followOnCount = 1;
  std::atomic<int> selector{0};
  int tappedRow = -1;

  Route routeTouch(const MappedInputManager&) const { return {}; }
  Action handleMenuInput(const MappedInputManager& input, std::string* openPath);
};
