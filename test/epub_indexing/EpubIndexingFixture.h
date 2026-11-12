#pragma once
#include <Arduino.h>
#include <BookMetadataCache.h>
#include <ContentOpfParser.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <TocNavParser.h>
#include <TocNcxParser.h>
#include <Utf8.h>
#include <ZipFile.h>

#include <cstring>
#include <memory>
#include <string_view>
#include <vector>

#include "Archive.h"

// Epub.cpp routes TXT/Markdown through Txt; these tests only load EPUBs.
class Txt {
 public:
  static bool isTxtOrMd(std::string_view) { return false; }
  static bool validateCache(const std::string&, const std::string&, size_t) { return false; }
  static bool buildTxtCache(const std::string&, const std::string&, std::unique_ptr<BookMetadataCache>&) {
    return false;
  }
};
inline uint32_t millis() { return 0; }
class CssParser {
 public:
  enum class CacheStatus { Invalid, Partial, Complete };
  enum class CacheLoadResult { Invalid, LowMemory, Complete };
  enum class ParseResult { Error, Partial, Complete };
  explicit CssParser(const std::string&) {}
  CacheStatus inspectCache() { return CacheStatus::Complete; }
  CacheLoadResult loadFromCache() { return CacheLoadResult::Complete; }
  void deleteCache() {}
  void clear() {}
  static bool sectionCacheIsStale(CacheStatus, CacheLoadResult, ParseResult) { return false; }
};
namespace CacheSource {
inline void record(const std::string&, const std::string&) {}
}  // namespace CacheSource

class Epub {
 public:
  std::string filepath = "/book.epub", cachePath = "/cache", contentBasePath;
  // These fixtures open every book as a plain ZIP; no entry is protected.
  bool openProtection() { return true; }
  bool discardStaleCache() { return true; }
  std::string tocNavItem, tocNcxItem;
  std::vector<std::string> cssFiles;
  std::unique_ptr<BookMetadataCache> bookMetadataCache;
  std::unique_ptr<CssParser> cssParser;
  void* decryptor = nullptr;
  bool load(bool buildIfMissing = true, bool skipLoadingCss = true);
  struct SyncMetadata {
    std::string isbn, asin, series;
    std::optional<float> seriesIndex;
  };
  bool loadSyncMetadata(SyncMetadata&);
  struct LibraryMetadata {
    std::string title, author, series, seriesIndexText, titleSort, authorSort, uuid;
  };
  bool parseContentOpf(BookMetadataCache::BookMetadata&, bool writeSpine = true, bool metadataOnly = false,
                       ZipFile* zip = nullptr, bool normalizeLookup = false, LibraryMetadata* libraryOut = nullptr,
                       bool* noCoverPathFound = nullptr);
  bool parseTocNavFile(ZipFile* sharedZip) const;
  bool parseTocNcxFile(ZipFile* sharedZip) const;
  const std::string& getCachePath() const { return cachePath; }
  const std::string& getBasePath() const { return contentBasePath; }
  bool findContentOpfFile(std::string* path, ZipFile*) const {
    *path = "OEBPS/content.opf";
    return true;
  }
  bool getItemSize(const std::string& path, size_t* size) const { return index_test::size(path, size); }
  bool readItemContentsToStream(const std::string& path, Print& target, size_t chunk, bool shortOk = false) const {
    return index_test::stream(path, target, chunk, shortOk);
  }
  uint8_t* readItemContentsToBytes(const std::string&, size_t*, bool) const { return nullptr; }
  void setupCacheDir() const {}
  void discoverCssFilesFromZip(ZipFile* = nullptr) {}
  CssParser::ParseResult parseCssFiles(CssParser::CacheStatus) { return CssParser::ParseResult::Complete; }
};
