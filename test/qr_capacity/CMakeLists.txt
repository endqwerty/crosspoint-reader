add_executable(QrCapacityTest QrCapacityTest.cpp)
target_include_directories(QrCapacityTest PRIVATE ${REPO_ROOT}/src)
target_link_libraries(QrCapacityTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(QrCapacityTest)
