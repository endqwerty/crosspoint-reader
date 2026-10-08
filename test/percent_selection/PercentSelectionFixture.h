#pragma once

#include <gtest/gtest.h>

#include <algorithm>

struct RenderLock {};

namespace fui {
struct ActionEvent {
  int value = 0;
};
}  // namespace fui

inline constexpr int kDelete = -1;
inline constexpr int kOk = -2;
inline constexpr int kNoFocus = -1;

struct PercentResult {
  int percent;
  int page = 0;
};

struct EpubReaderPercentSelectionActivity {
  struct App {
    void clearTapFlash() {}
  } app;
  int percent = 0;
  bool bookPages = false;
  int maxPage = 1;
  bool hasTyped = false;
  int keypadFocus = kNoFocus;
  int updates = 0;
  int finishes = 0;
  PercentResult result{-1, -1};

  void requestUpdate() { ++updates; }
  void finish() { ++finishes; }
  void setResult(PercentResult value) { result = value; }
  void adjustPercent(int delta);
  static void onKeypadEvent(const fui::ActionEvent& event, void* user);
  void handleKey(int value, bool fromTouch = false);
  void confirm();
};
