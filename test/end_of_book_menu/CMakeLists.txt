set(END_OF_BOOK_SOURCE ${REPO_ROOT}/src/activities/reader/EndOfBookOptions.cpp)
crosspoint_extract_functions(menu_input ${END_OF_BOOK_SOURCE}
  "bool powerClickConfirms("
  "EndOfBookOptions::Action EndOfBookOptions::handleMenuInput(")
crosspoint_extract_between(power_actions ${REPO_ROOT}/src/CrossPointSettings.h "  enum SHORT_PWRBTN {" "  enum ")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/PowerActions.inc "${power_actions}")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/EndOfBookMenuProduction.cpp
  "#include \"EndOfBookMenuFixture.h\"\n${menu_input}\n")
add_executable(EndOfBookMenuTest EndOfBookMenuTest.cpp ${CMAKE_CURRENT_BINARY_DIR}/EndOfBookMenuProduction.cpp)
target_include_directories(EndOfBookMenuTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(EndOfBookMenuTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(EndOfBookMenuTest)
