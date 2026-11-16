# Value, keypad and result logic of the Go to % / Go to Page dialog.
set(PERCENT_SOURCE ${REPO_ROOT}/src/activities/reader/EpubReaderPercentSelectionActivity.cpp)
crosspoint_extract_functions(percent_methods ${PERCENT_SOURCE}
  "void EpubReaderPercentSelectionActivity::adjustPercent("
  "void EpubReaderPercentSelectionActivity::onKeypadEvent("
  "void EpubReaderPercentSelectionActivity::handleKey("
  "void EpubReaderPercentSelectionActivity::confirm(")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/PercentSelectionProduction.cpp
  "#include \"PercentSelectionFixture.h\"\n${percent_methods}\n")
add_executable(PercentSelectionTest PercentSelectionTest.cpp ${CMAKE_CURRENT_BINARY_DIR}/PercentSelectionProduction.cpp)
target_include_directories(PercentSelectionTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(PercentSelectionTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(PercentSelectionTest)
