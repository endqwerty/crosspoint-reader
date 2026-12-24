#include <gtest/gtest.h>

#include "EndOfBookMenuFixture.h"

using Action = EndOfBookOptions::Action;
using Button = MappedInputManager::Button;

namespace {
Action clickPower(const uint8_t setting, std::string* path = nullptr, const int selected = 0) {
  SETTINGS = {};
  SETTINGS.shortPwrBtn = setting;
  EndOfBookOptions menu;
  menu.selector = selected;
  MappedInputManager input;
  input.powerClick = true;
  return menu.handleMenuInput(input, path);
}
}  // namespace

TEST(EndOfBookMenu, PowerSetToAReaderShortcutOpensTheSelection) {
  for (const uint8_t setting :
       {CrossPointSettings::FOOTNOTES, CrossPointSettings::CREATE_CLIPPING, CrossPointSettings::PWR_BOOKMARK,
        CrossPointSettings::PWR_SYNC, CrossPointSettings::PWR_READER_MENU}) {
    SCOPED_TRACE(setting);
    std::string path;
    EXPECT_EQ(clickPower(setting, &path), Action::OpenBook);
    EXPECT_EQ(path, "/next.epub");
    EXPECT_EQ(clickPower(setting, nullptr, 1), Action::GoHome);
  }
}

TEST(EndOfBookMenu, PowerActionsHandledElsewhereDoNotConfirm) {
  for (const uint8_t setting :
       {CrossPointSettings::IGNORE, CrossPointSettings::SLEEP, CrossPointSettings::PAGE_TURN,
        CrossPointSettings::FORCE_REFRESH, CrossPointSettings::PWR_CONFIRM, CrossPointSettings::PWR_FRONTLIGHT}) {
    SCOPED_TRACE(setting);
    EXPECT_EQ(clickPower(setting), Action::None);
  }
}

TEST(EndOfBookMenu, BackSharingThePowerPinStillReturnsToTheLastPage) {
  SETTINGS = {};
  SETTINGS.shortPwrBtn = CrossPointSettings::FOOTNOTES;
  EndOfBookOptions menu;
  MappedInputManager input;
  input.powerClick = true;
  input.released = {Button::Back};
  EXPECT_EQ(menu.handleMenuInput(input, nullptr), Action::LastPage);
}

TEST(EndOfBookMenu, PowerReleasedWithDownDoesNotConfirm) {
  SETTINGS = {};
  SETTINGS.shortPwrBtn = CrossPointSettings::FOOTNOTES;
  EndOfBookOptions menu;
  MappedInputManager input;
  input.powerClick = true;
  input.released = {Button::Down};
  EXPECT_EQ(menu.handleMenuInput(input, nullptr), Action::None);
}
