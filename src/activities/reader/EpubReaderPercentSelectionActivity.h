#pragma once

#include <cstddef>

#include "MappedInputManager.h"
#include "activities/Activity.h"
#include "components/UiAppHost.h"
#include "util/ButtonNavigator.h"

class EpubReaderPercentSelectionActivity final : public Activity, private UiAppHost {
 public:
  // Whole-percent selector for jumping within a book, or a book-page selector when bookPages is set.
  explicit EpubReaderPercentSelectionActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, int initialValue,
                                              bool bookPages = false, int maxPage = 1);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  static void percentScreen(UiScreen& screen, void* user);
  static void onKeypadEvent(const freeink::ui::ActionEvent& event, void* user);
  void buildPercentScreen(UiScreen& screen);
  void buildKeypad(UiScreen& screen);
  void handleKey(int value, bool fromTouch = false);
  void moveKeypadFocus(int row, int column);
  void cancel();
  void confirm();
  const char* title() const;
  void formatReadout(char* out, size_t size) const;

  // Current percent (0-100), or book page (1-maxPage) when bookPages is set.
  int percent = 0;
  bool bookPages = false;
  int maxPage = 1;

  ButtonNavigator buttonNavigator;

  bool keypadActive = false;
  bool hasTyped = false;
  int8_t keypadFocus = 0;

  void adjustPercent(int delta);
};
