#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace QrCapacity {

// ISO/IEC 18004 byte-mode capacity at error correction level L, versions 1 to 40.
// The qrcode library does not check the length: a version that is too small gives
// an unreadable code and can write past the library's stack buffer.
inline constexpr std::array<uint16_t, 40> BYTES_ECC_LOW = {17,   32,   53,   78,   106,  134,  154,  192,  230,  271,
                                                           321,  367,  425,  458,  520,  586,  644,  718,  792,  858,
                                                           929,  1003, 1091, 1171, 1273, 1367, 1465, 1528, 1628, 1732,
                                                           1840, 1952, 2068, 2188, 2303, 2431, 2563, 2699, 2809, 2953};

// Smallest version that holds `bytes`; text over the last entry does not fit any.
constexpr uint8_t versionFor(const size_t bytes) {
  const auto it = std::lower_bound(BYTES_ECC_LOW.begin(), BYTES_ECC_LOW.end() - 1, bytes);
  return static_cast<uint8_t>(it - BYTES_ECC_LOW.begin() + 1);
}

}  // namespace QrCapacity
