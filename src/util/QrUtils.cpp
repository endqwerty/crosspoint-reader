#include "QrUtils.h"

#include <Logging.h>
#include <Memory.h>
#include <Utf8.h>
#include <VectorFontSupport.h>
#include <qrcode.h>

#include <algorithm>

#include "CrossPointSettings.h"
#include "QrCapacity.h"

namespace {
// qrcode_initBytes() needs 11 KB of stack at version 40 and 6.7 KB at version 30.
// Only vector-font builds give the render task 16 KB (ActivityManager::begin()).
#if CROSSPOINT_VECTOR_FONTS
constexpr int MAX_VERSION = 40;
#else
constexpr int MAX_VERSION = 30;
#endif
constexpr size_t MAX_BYTES = QrCapacity::BYTES_ECC_LOW[MAX_VERSION - 1];
}  // namespace

void QrUtils::drawQrCode(const GfxRenderer& renderer, const Rect& bounds, const std::string& textPayload) {
  size_t len = textPayload.length();
  if (len > MAX_BYTES) {
    len = utf8SafeTruncateBuffer(textPayload.data(), static_cast<int>(MAX_BYTES));
  }

  const uint8_t version = QrCapacity::versionFor(len);
  const uint16_t bufferSize = qrcode_getBufferSize(version);
  auto qrcodeBytes = makeUniqueNoThrow<uint8_t[]>(bufferSize);
  if (!qrcodeBytes) {
    LOG_ERR("QR", "OOM: %u-byte QR buffer", static_cast<unsigned>(bufferSize));
    return;
  }

  QRCode qrcode;
  // The library only reads the text; its C signature omits const.
  auto* data = reinterpret_cast<uint8_t*>(const_cast<char*>(textPayload.data()));
  if (qrcode_initBytes(&qrcode, qrcodeBytes.get(), version, ECC_LOW, data, static_cast<uint16_t>(len)) != 0) {
    LOG_ERR("QR", "Cannot encode %u bytes as QR version %u", static_cast<unsigned>(len),
            static_cast<unsigned>(version));
    return;
  }

  constexpr int QUIET_ZONE_MODULES = 4;
  const int modules = qrcode.size + 2 * QUIET_ZONE_MODULES;
  const int px = std::max(1, std::min(bounds.width, bounds.height) / modules);
  const int boxSize = modules * px;
  const int boxX = bounds.x + (bounds.width - boxSize) / 2;
  const int boxY = bounds.y + (bounds.height - boxSize) / 2;

  // Night Mode inverts the panel, and many scanners reject light-on-dark codes,
  // so draw inverted there to keep dark modules on a light box.
  const bool darkInk = SETTINGS.screenInverted == 0;
  renderer.fillRect(boxX, boxY, boxSize, boxSize, !darkInk);
  for (uint8_t cy = 0; cy < qrcode.size; cy++) {
    for (uint8_t cx = 0; cx < qrcode.size; cx++) {
      if (qrcode_getModule(&qrcode, cx, cy)) {
        renderer.fillRect(boxX + px * (cx + QUIET_ZONE_MODULES), boxY + px * (cy + QUIET_ZONE_MODULES), px, px,
                          darkInk);
      }
    }
  }
}
