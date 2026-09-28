#pragma once

// Central directory model: entries in archive order with their inflated sizes.
// fillUncompressedSizes scans from the start and stops once every target is
// matched, like lib/ZipFile, and counts its scans.
#include <HeapCap.h>
#include <PathIndexEntry.h>

#include <algorithm>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

struct ZipModel {
  std::vector<std::pair<std::string, uint32_t>> entries;
  size_t scans = 0;
  size_t failScan = 0;
};
inline ZipModel zipModel;

class ZipFile {
 public:
  explicit ZipFile(const std::string&) {}
  bool open() { return true; }
  bool close() { return true; }

  int fillUncompressedSizes(std::span<const PathIndexEntry> targets, std::span<uint32_t> sizes) {
    if (targets.empty()) return 0;
    if (++zipModel.scans == zipModel.failScan) return -1;
    int matched = 0;
    const int count = static_cast<int>(targets.size());
    for (const auto& [name, size] : zipModel.entries) {
      const auto key = PathIndexEntry::of(name);
      auto it = std::lower_bound(targets.begin(), targets.end(), key);
      for (; it != targets.end() && it->hash == key.hash && it->len == key.len; ++it) {
        if (it->index < sizes.size()) {
          sizes[it->index] = size;
          matched++;
        }
      }
      if (matched >= count) break;
    }
    return matched;
  }

  bool getInflatedFileSize(const char* name, size_t* size) {
    for (const auto& [entryName, entrySize] : zipModel.entries) {
      if (entryName == name) {
        *size = entrySize;
        return true;
      }
    }
    return false;
  }
};
