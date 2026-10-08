#include "PercentSelectionFixture.h"

namespace {

EpubReaderPercentSelectionActivity pages(const int maxPage, const int page) {
  EpubReaderPercentSelectionActivity activity;
  activity.bookPages = true;
  activity.maxPage = maxPage;
  activity.percent = page;
  return activity;
}

}  // namespace

TEST(PercentSelection, PageStepsClampAtBothEnds) {
  auto activity = pages(3, 1);
  activity.adjustPercent(-10);
  EXPECT_EQ(activity.percent, 1);
  activity.adjustPercent(10);
  EXPECT_EQ(activity.percent, 3);
}

TEST(PercentSelection, PercentStepsKeepWrapping) {
  EpubReaderPercentSelectionActivity activity;
  activity.percent = 90;
  activity.adjustPercent(10);
  EXPECT_EQ(activity.percent, 100);
  activity.adjustPercent(1);
  EXPECT_EQ(activity.percent, 1);
  activity.percent = 0;
  activity.adjustPercent(-1);
  EXPECT_EQ(activity.percent, 99);
  activity.confirm();
  EXPECT_EQ(activity.result.percent, 99);
  EXPECT_EQ(activity.result.page, 0);
}

TEST(PercentSelection, KeypadAcceptsPagesUpToTheLastPage) {
  auto activity = pages(250, 40);
  activity.handleKey(2);
  activity.handleKey(5);
  activity.handleKey(0);
  EXPECT_EQ(activity.percent, 250);
  activity.handleKey(1);
  EXPECT_EQ(activity.percent, 250);
  activity.handleKey(kOk);
  EXPECT_EQ(activity.result.page, 250);
  EXPECT_EQ(activity.result.percent, 0);
  EXPECT_EQ(activity.finishes, 1);
}

TEST(PercentSelection, KeypadStopsAtOneHundredPercent) {
  EpubReaderPercentSelectionActivity activity;
  activity.percent = 30;
  activity.handleKey(1);
  activity.handleKey(0);
  activity.handleKey(0);
  activity.handleKey(5);
  EXPECT_EQ(activity.percent, 100);
}

TEST(PercentSelection, TypedPageZeroOpensTheFirstPage) {
  auto activity = pages(50, 12);
  activity.handleKey(0);
  EXPECT_EQ(activity.percent, 0);
  activity.confirm();
  EXPECT_EQ(activity.result.page, 1);
}
