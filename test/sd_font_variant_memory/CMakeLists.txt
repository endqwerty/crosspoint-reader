crosspoint_extract_functions(variant ${REPO_ROOT}/src/SdCardFontSystem.cpp
  "bool SdCardFontSystem::loadCpfontVariant(")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/SdFontVariantProduction.inc "${variant}\n")
add_executable(SdFontVariantMemoryTest SdFontVariantMemoryTest.cpp)
target_include_directories(SdFontVariantMemoryTest PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(SdFontVariantMemoryTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(SdFontVariantMemoryTest)
