#include <gtest/gtest.h>

#include "util/QrCapacity.h"

namespace {
// ISO/IEC 18004: modules left for data and error correction after the function patterns.
int rawCodewords(const int version) {
  int modules = (16 * version + 128) * version + 64;
  if (version >= 2) {
    const int alignment = version / 7 + 2;
    modules -= (25 * alignment - 10) * alignment - 55;
    if (version >= 7) modules -= 36;
  }
  return modules / 8;
}
}  // namespace

TEST(QrCapacity, PicksTheSmallestVersionThatHoldsTheText) {
  for (size_t bytes = 1; bytes <= QrCapacity::BYTES_ECC_LOW.back(); ++bytes) {
    const int version = QrCapacity::versionFor(bytes);
    ASSERT_GE(QrCapacity::BYTES_ECC_LOW[version - 1], bytes);
    if (version > 1) {
      ASSERT_LT(QrCapacity::BYTES_ECC_LOW[version - 2], bytes);
    }
  }
  EXPECT_EQ(QrCapacity::versionFor(0), 1);
  EXPECT_EQ(QrCapacity::versionFor(QrCapacity::BYTES_ECC_LOW.back() + 1), 40);
}

TEST(QrCapacity, TextNeverExceedsTheLibrarysCodewordBuffer) {
  for (int version = 1; version <= 40; ++version) {
    const int headerBits = version < 10 ? 12 : 20;
    const int textCodewords = (QrCapacity::BYTES_ECC_LOW[version - 1] * 8 + headerBits + 7) / 8;
    EXPECT_LT(textCodewords, rawCodewords(version)) << "version " << version;
  }
}

// The former limits chose version 4 up to 114 bytes, 10 up to 395, 20 up to 1066 and 30 up to 2110.
TEST(QrCapacity, FormerOverfullLengthsGetALargerVersion) {
  EXPECT_GT(QrCapacity::versionFor(79), 4);
  EXPECT_GT(QrCapacity::versionFor(114), 4);
  EXPECT_GT(QrCapacity::versionFor(272), 10);
  EXPECT_GT(QrCapacity::versionFor(395), 10);
  EXPECT_GT(QrCapacity::versionFor(859), 20);
  EXPECT_GT(QrCapacity::versionFor(1733), 30);
}
