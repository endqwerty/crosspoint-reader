#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#define LOG_DBG(...) (void)0

struct Esp {
  size_t largestInternalBlock = 0;
  size_t getMaxAllocHeap() const { return largestInternalBlock; }
  size_t getFreeHeap() const { return largestInternalBlock; }
} ESP;

struct HalMemory {
  struct HeapStats {
    size_t largestBlockBytes;
  };
  inline static size_t largestPsramBlock = 0;
  static HeapStats getPsramHeap() { return {largestPsramBlock}; }
};

struct GfxRenderer {};
struct SdCardFontFamilyInfo {
  std::string name;
};
struct SdCardFontManager {
  int loads = 0;
  int getFontId(const std::string&, uint8_t) const { return 0; }
  void unloadFont(GfxRenderer&, int) {}
  bool loadFamilyVariant(const SdCardFontFamilyInfo&, GfxRenderer&, uint8_t, int) { return ++loads > 0; }
};

struct SdCardFontSystem {
  struct CpfontVariant {
    int fontId;
    uint32_t lastUse;
  };
  static constexpr size_t MAX_CPFONT_VARIANTS = 4;
  bool loadCpfontVariant(const SdCardFontFamilyInfo& family, uint8_t pointSize, int fontId);
  GfxRenderer renderer;
  GfxRenderer* renderer_ = &renderer;
  SdCardFontManager manager_;
  std::vector<CpfontVariant> cpfontVariants_;
  uint32_t variantClock_ = 0;
};

#include "SdFontVariantProduction.inc"

namespace {
constexpr size_t KB = 1024;

bool loadsVariant(const size_t internalBlock, const size_t psramBlock) {
  ESP.largestInternalBlock = internalBlock;
  HalMemory::largestPsramBlock = psramBlock;
  SdCardFontSystem fonts;
  const bool loaded = fonts.loadCpfontVariant({"Bitter"}, 10, 7);
  EXPECT_EQ(fonts.manager_.loads, loaded ? 1 : 0);
  return loaded;
}
}  // namespace

// A refused size is drawn at the reader size in the space laid out for the small one.
TEST(SdFontVariantMemory, LoadsWhenEitherHeapHasRoom) {
  EXPECT_TRUE(loadsVariant(46 * KB, 7000 * KB));
  EXPECT_TRUE(loadsVariant(60 * KB, 0));
  EXPECT_FALSE(loadsVariant(46 * KB, 0));
  EXPECT_FALSE(loadsVariant(46 * KB, 40 * KB));
}
