add_executable(ReaderFontSizesTest ReaderFontSizesTest.cpp ${REPO_ROOT}/src/ReaderFontSizes.cpp)
target_include_directories(ReaderFontSizesTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/stubs ${REPO_ROOT}/src ${REPO_ROOT}/lib/EpdFont)
target_link_libraries(ReaderFontSizesTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(ReaderFontSizesTest)

set(SETTINGS_SOURCE ${REPO_ROOT}/src/CrossPointSettings.cpp)
crosspoint_extract_functions(font_id ${SETTINGS_SOURCE} "int CrossPointSettings::getReaderFontId() const"
  "int CrossPointSettings::getReaderFontId(const uint8_t pointSize) const")
# This render-loop getter must stay allocation-free.
if(font_id MATCHES "getFontRegistry|readerFontPointSizes|std::vector|new |malloc\\(|makeUnique")
  message(FATAL_ERROR "Reader font getter must use only built-in IDs and allocation-free snapping")
endif()
crosspoint_extract_functions(line_compression ${SETTINGS_SOURCE} "float CrossPointSettings::getReaderLineCompression() const")
crosspoint_extract_between(line_multipliers ${REPO_ROOT}/src/ReaderLineSpacing.h
  "inline constexpr float LINE_SPACING_MULTIPLIERS[]" "static_assert(")
crosspoint_extract_between(line_json ${SETTINGS_SOURCE}
  "  // \"lineSpacing\" saves predate the 1.0 option" "  // Front button remap")
crosspoint_extract_between(family_json ${SETTINGS_SOURCE}
  "  // Font family — uses dynamic getter" "  // These controls use board-specific")
crosspoint_extract_between(sd_json ${SETTINGS_SOURCE}
  "  // SD card font family name — not in SettingsList, load manually" "  // Dictionary folder name")
crosspoint_extract_between(font_enum ${REPO_ROOT}/src/CrossPointSettings.h
  "  enum FONT_FAMILY {" "  static constexpr uint8_t BUILTIN_FONT_COUNT")
crosspoint_extract_between(line_enum ${REPO_ROOT}/src/CrossPointSettings.h
  "  enum LINE_COMPRESSION {" "  enum PARAGRAPH_ALIGNMENT {")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/ReaderFontPolicyProduction.inc "${line_multipliers}\n${font_id}\n${line_compression}\n")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/ReaderFontPolicyEnums.inc
  "${font_enum}\n  static constexpr uint8_t BUILTIN_FONT_COUNT = FONT_FAMILY_COUNT;\n${line_enum}\n")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/ReaderFontFamilyJson.inc "${family_json}\n")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/ReaderFontSdJson.inc "${sd_json}\n")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/ReaderLineSpacingJson.inc "${line_json}\n")
add_executable(ReaderFontPolicyTest ReaderFontPolicyTest.cpp ${REPO_ROOT}/src/ReaderFontSizes.cpp)
target_include_directories(ReaderFontPolicyTest PRIVATE ${CMAKE_CURRENT_BINARY_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/stubs ${REPO_ROOT}/src ${REPO_ROOT}/lib/EpdFont)
target_link_libraries(ReaderFontPolicyTest PRIVATE crosspoint_test_common ArduinoJson GTest::gtest_main)
gtest_discover_tests(ReaderFontPolicyTest)
