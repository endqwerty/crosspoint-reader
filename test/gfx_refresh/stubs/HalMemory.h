#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>

namespace HalMemory {
using PsramBuffer = std::unique_ptr<uint8_t[]>;
inline PsramBuffer allocatePsram(size_t bytes) { return PsramBuffer(new (std::nothrow) uint8_t[bytes]); }
}  // namespace HalMemory
