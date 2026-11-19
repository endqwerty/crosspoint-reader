#pragma once

#include <functional>
#include <map>
#include <string>

#include "HalStorage.h"

struct FakeMetadata {
  std::string title = "Title";
  std::string author = "Author";
  std::string series;
  std::string seriesIndexText;
  bool success = true;
  std::string titleSort;
  std::string authorSort;
  std::string uuid;
};

inline std::map<std::string, FakeMetadata> bookMetadata;

class Epub {
  std::string path;

 public:
  Epub(const std::string& path, const char*) : path(path) {}

  // Same key as production: path hash, then the identity file's size and timestamp (0 when absent).
  static std::string makeCachePath(const std::string& filepath, const std::string& cacheDir,
                                   const std::string& identitySourcePath) {
    const auto it = fake::files.find(identitySourcePath);
    const bool found = it != fake::files.end() && it->second && !it->second->directory;
    return cacheDir + "/epub_" + std::to_string(std::hash<std::string>{}(filepath)) + "_" +
           std::to_string(found ? it->second->bytes.size() : 0) + "_" + std::to_string(found ? it->second->time : 0);
  }

  // The fake card holds no path-only caches from older firmware, so lookup is the key.
  static std::string findCachePath(const std::string& filepath, const std::string& cacheDir) {
    return makeCachePath(filepath, cacheDir, filepath);
  }

  bool loadMetadata(std::string& title, std::string& author) {
    ++fake::parses;
    const auto& metadata = bookMetadata[path];
    if (!metadata.success) return false;
    title = metadata.title;
    author = metadata.author;
    return true;
  }

  struct LibraryMetadata {
    std::string title;
    std::string author;
    std::string series;
    std::string seriesIndexText;
    std::string titleSort;
    std::string authorSort;
    std::string uuid;
  };

  bool loadMetadata(LibraryMetadata& out) {
    ++fake::parses;
    out = LibraryMetadata{};
    const auto& metadata = bookMetadata[path];
    if (!metadata.success) return false;
    out.title = metadata.title;
    out.author = metadata.author;
    out.series = metadata.series;
    out.seriesIndexText = metadata.seriesIndexText;
    out.titleSort = metadata.titleSort;
    out.authorSort = metadata.authorSort;
    out.uuid = metadata.uuid;
    return true;
  }
};
