#include <gtest/gtest.h>

#include "GestureMigration.h"

namespace {
tap_zones::Grid gridFor(bool nextTaps, bool prevTaps, bool inverted) {
  tap_zones::Grid grid;
  tap_zones::fromLegacyTaps(grid.data(), nextTaps, prevTaps, inverted);
  return grid;
}
}  // namespace

TEST(SettingsMigration, CombinedTouchModesBecomeSwipesAndTapZones) {
  struct Case {
    uint8_t mode;
    bool swipes;
    tap_zones::Grid grid;
  };
  for (const Case& expected : {Case{1, false, gridFor(true, true, false)}, Case{2, true, tap_zones::DEFAULTS},
                               Case{3, false, gridFor(true, true, true)}}) {
    SCOPED_TRACE(expected.mode);
    JsonDocument doc;
    doc["touchReaderControls"] = expected.mode;
    GestureMigration settings;
    EXPECT_TRUE(settings.apply(doc));
    EXPECT_EQ(settings.touchReaderControls, settings.TOUCH_READER_ON);
    EXPECT_EQ(settings.nextPageSwipe, expected.swipes);
    EXPECT_EQ(settings.prevPageSwipe, expected.swipes);
    EXPECT_EQ(settings.tapZones, expected.grid);
  }
}

TEST(SettingsMigration, DirectionalGesturesWinOverTheCombinedMode) {
  JsonDocument doc;
  doc["touchReaderControls"] = 3;
  doc["pageTurnGesture"] = 1;
  doc["previousPageGesture"] = 2;
  GestureMigration settings;
  EXPECT_TRUE(settings.apply(doc));
  EXPECT_FALSE(settings.nextPageSwipe);
  EXPECT_TRUE(settings.prevPageSwipe);
  EXPECT_EQ(settings.tapZones, gridFor(true, false, false));
}

TEST(SettingsMigration, OnlyTheSwipeUpMenuGestureCarriesOver) {
  for (uint8_t mode = 0; mode <= 2; ++mode) {
    SCOPED_TRACE(mode);
    JsonDocument doc;
    doc["tapForReaderMenu"] = mode;
    GestureMigration settings;
    EXPECT_TRUE(settings.apply(doc));
    EXPECT_EQ(settings.menuSwipeUp, mode == 2);
  }
}

TEST(SettingsMigration, MissingOffAndInvalidLegacyValuesDoNotResave) {
  for (const char* json :
       {"{}", "{\"touchReaderControls\":0}", "{\"touchReaderControls\":5}", "{\"touchReaderControls\":255}",
        "{\"touchReaderControls\":256}", "{\"touchReaderControls\":-1}", "{\"touchReaderControls\":\"3\"}",
        "{\"touchReaderControls\":true}", "{\"touchReaderControls\":null}"}) {
    SCOPED_TRACE(json);
    JsonDocument doc;
    ASSERT_FALSE(deserializeJson(doc, json));
    GestureMigration settings;
    settings.touchReaderControls = settings.TOUCH_READER_OFF;
    EXPECT_FALSE(settings.apply(doc));
    EXPECT_EQ(settings.touchReaderControls, settings.TOUCH_READER_OFF);
    EXPECT_EQ(settings.tapZones, tap_zones::DEFAULTS);
  }
}

TEST(SettingsMigration, MigratedSettingsDoNotMigrateAgain) {
  JsonDocument doc;
  doc["touchReaderControls"] = 1;
  doc["pageTurnGesture"] = 1;
  doc["nextPageSwipe"] = 1;
  doc["prevPageSwipe"] = 0;
  doc["tapForReaderMenu"] = 2;
  doc["menuSwipeUp"] = 0;
  GestureMigration settings;
  EXPECT_FALSE(settings.apply(doc));
  EXPECT_EQ(settings.tapZones, tap_zones::DEFAULTS);
  EXPECT_FALSE(settings.menuSwipeUp);
}
