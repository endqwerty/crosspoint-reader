#pragma once
#include <PathIndexEntry.h>

#include <cstdint>
#include <span>
#include <string>
class ZipFile {
 public:
  explicit ZipFile(const std::string&) {}
  bool open() { return true; }
  void close() {}
  bool getInflatedFileSize(const char*, size_t* size) {
    *size = 100;
    return true;
  }
  int fillUncompressedSizes(std::span<const PathIndexEntry> t, std::span<uint32_t> sizes) {
    for (const auto& item : t) sizes[item.index] = 100;
    return static_cast<int>(t.size());
  }
};
