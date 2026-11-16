set(LINK_SOURCE ${REPO_ROOT}/src/activities/reader/EpubReaderActivity.cpp)
crosspoint_extract_functions(methods ${LINK_SOURCE}
  "void EpubReaderActivity::navigateToHref("
  "void EpubReaderActivity::saveLinkStack("
  "void EpubReaderActivity::loadLinkStack("
  "void EpubReaderActivity::restoreSavedPosition(")
crosspoint_extract_functions(footnote_select ${LINK_SOURCE} "void EpubReaderActivity::openFootnoteSelect(")
crosspoint_extract_functions(percent_jump ${LINK_SOURCE}
  "void EpubReaderActivity::jumpToPercent("
  "void EpubReaderActivity::jumpToByteOffset("
  "void EpubReaderActivity::applyProgressChange(")
crosspoint_extract_between(progress_load ${LINK_SOURCE} "  bool progressLoaded = false;\n  HalFile f;"
  "  loadLinkStack();")
crosspoint_extract_functions(clear_pending ${LINK_SOURCE} "void EpubReaderActivity::clearPendingNavigation()")
crosspoint_extract_between(progress_result ${LINK_SOURCE} "                         [this, reopenMenuOnCancel](const ActivityResult& result) {\n                           loadCachedBookmarks();"
  "\n                         });")
crosspoint_extract_between(chapter_result ${LINK_SOURCE} "          [this](const ActivityResult& result) {\n            if (result.isCancelled) {\n              openReaderMenu();\n              return;"
  "          });")
crosspoint_extract_between(toc_select ${LINK_SOURCE} "      const auto item = epub->getTocItem(panelIndex);"
  "    } else if (overlay == Overlay::More) {")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/ReaderLinkNavigationProduction.cpp
  "#include \"ReaderLinkNavigationFixture.h\"\n${methods}\n${footnote_select}\n${percent_jump}\n${clear_pending}\n"
  "void EpubReaderActivity::loadSavedProgress() {\n${progress_load}\n}\n"
  "void EpubReaderActivity::returnFromProgress(const ActivityResult& result) {\nconst bool reopenMenuOnCancel = true;\n"
  "auto handler = ${progress_result}\n};\nhandler(result);\n}\n"
  "void EpubReaderActivity::returnFromChapter(const ActivityResult& result) {\nauto handler = ${chapter_result}\n};\nhandler(result);\n}\n"
  "void EpubReaderActivity::selectToc() {\n${toc_select}\n}\n")

add_executable(ReaderLinkNavigationTest ReaderLinkNavigationTest.cpp
  ${CMAKE_CURRENT_BINARY_DIR}/ReaderLinkNavigationProduction.cpp)
target_include_directories(ReaderLinkNavigationTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
  ${REPO_ROOT}/src/activities/reader)
target_link_libraries(ReaderLinkNavigationTest PRIVATE GTest::gtest_main)
gtest_discover_tests(ReaderLinkNavigationTest)

set(CHAPTER_SOURCE ${REPO_ROOT}/src/activities/reader/EpubReaderChapterSelectionActivity.cpp)
crosspoint_extract_functions(chapter_activate ${CHAPTER_SOURCE} "void EpubReaderChapterSelectionActivity::activateIndex(")
file(APPEND ${CMAKE_CURRENT_BINARY_DIR}/ReaderLinkNavigationProduction.cpp "\n${chapter_activate}\n")
