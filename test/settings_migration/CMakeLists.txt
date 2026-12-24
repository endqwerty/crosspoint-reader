# Compile the production legacy gesture migration with real ArduinoJson. The
# generic settings loader and SD persistence are outside this focused fixture.
crosspoint_extract_between(gesture_enums ${REPO_ROOT}/src/CrossPointSettings.h
  "  enum TOUCH_READER_CONTROLS" "  // Reader taps live in the tap-zone grid")
crosspoint_extract_between(migration ${REPO_ROOT}/src/CrossPointSettings.cpp
  "  // Saves before the tap-zone grid kept page turns" "  if (doc[\"sleepTimeoutMinutes\"].isNull()")
crosspoint_extract_between(grid_restore ${REPO_ROOT}/src/CrossPointSettings.cpp
  "  if (migratedTapGrid &&" "#endif")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/GestureMigration.h
  "#pragma once\n#include <ArduinoJson.h>\n#include <cstdint>\n#include \"util/TapZones.h\"\nstruct GestureMigration {\n"
  "${gesture_enums}\n"
  "uint8_t touchReaderControls = TOUCH_READER_ON;\n"
  "uint8_t nextPageSwipe = 1;\nuint8_t prevPageSwipe = 1;\nuint8_t menuSwipeUp = 0;\n"
  "tap_zones::Grid tapZones = tap_zones::DEFAULTS;\n"
  "bool apply(const JsonDocument& doc) {\nbool needsResave = false;\n${migration}\n${grid_restore}\nreturn needsResave;\n}\n};\n")
add_executable(SettingsMigrationTest SettingsMigrationTest.cpp)
target_include_directories(SettingsMigrationTest PRIVATE ${CMAKE_CURRENT_BINARY_DIR} ${REPO_ROOT}/src)
target_link_libraries(SettingsMigrationTest PRIVATE crosspoint_test_common ArduinoJson GTest::gtest_main)
gtest_discover_tests(SettingsMigrationTest)
