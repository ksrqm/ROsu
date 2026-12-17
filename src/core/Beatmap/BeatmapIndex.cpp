#include "src/core/Beatmap/BeatmapIndex.h"

#include "src/core/FileUtils/osrLoader.h"
#include "src/core/Hash/Md5.h"
#include "src/core/PathUtils.h"

#include <cstdint>
#include <exception>
#include <fstream>
#include <sstream>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

namespace {

    constexpr const char* kCacheHeader = "ROsuBeatmapIndex\t1";

    struct CacheEntry {
        uint64_t size = 0;
        int64_t mtime = 0;
        std::string md5;
    };

    // relative path with '/' separators, as UTF-8 (the cache key)
    std::string relativeKey(const fs::path& rel)
    {
        const std::u8string u8 = rel.generic_u8string();
        return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
    }

    bool isOsuFile(const fs::path& p)
    {
        std::string ext = p.extension().string();
        for (char& c : ext) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        return ext == ".osu";
    }

    std::unordered_map<std::string, CacheEntry> loadCache(const fs::path& cacheFile)
    {
        std::unordered_map<std::string, CacheEntry> cache;
        if (cacheFile.empty()) {
            return cache;
        }

        std::ifstream in(cacheFile, std::ios::binary);
        if (!in) {
            return cache;
        }

        std::string line;
        if (!std::getline(in, line) || line != kCacheHeader) {
            return cache;   // missing or from another version: start over
        }

        // size \t mtime \t md5 \t relative path
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            const size_t t1 = line.find('\t');
            const size_t t2 = (t1 == std::string::npos) ? t1 : line.find('\t', t1 + 1);
            const size_t t3 = (t2 == std::string::npos) ? t2 : line.find('\t', t2 + 1);
            if (t3 == std::string::npos) {
                continue;   // damaged line - ignore it
            }

            try {
                CacheEntry e;
                e.size = std::stoull(line.substr(0, t1));
                e.mtime = std::stoll(line.substr(t1 + 1, t2 - t1 - 1));
                e.md5 = line.substr(t2 + 1, t3 - t2 - 1);
                if (e.md5.size() != 32) {
                    continue;
                }
                cache[line.substr(t3 + 1)] = std::move(e);
            }
            catch (const std::exception&) {
                continue;
            }
        }
        return cache;
    }

    void saveCache(const fs::path& cacheFile, const std::unordered_map<std::string, CacheEntry>& cache)
    {
        std::error_code ec;
        if (cacheFile.has_parent_path()) {
            fs::create_directories(cacheFile.parent_path(), ec);
        }

        fs::path tmp = cacheFile;
        tmp += ".tmp";

        {
            std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
            if (!out) {
                return;   // the cache is only an optimisation
            }
            out << kCacheHeader << '\n';
            for (const auto& [key, e] : cache) {
                out << e.size << '\t' << e.mtime << '\t' << e.md5 << '\t' << key << '\n';
            }
            if (!out.good()) {
                out.close();
                fs::remove(tmp, ec);
                return;
            }
        }

        fs::rename(tmp, cacheFile, ec);
        if (ec) {
            fs::remove(tmp, ec);
        }
    }

    // Songs/<set>/<file>.osu  (two levels only: storyboard sub-folders can hold thousands of files)
    std::vector<fs::path> listBeatmapFiles(const fs::path& songsDir)
    {
        std::vector<fs::path> files;
        std::error_code ec;

        for (fs::directory_iterator setIt(songsDir, ec), end; !ec && setIt != end; setIt.increment(ec)) {
            std::error_code e1;
            if (!setIt->is_directory(e1)) {
                continue;
            }

            std::error_code e2;
            for (fs::directory_iterator fileIt(setIt->path(), e2); !e2 && fileIt != end; fileIt.increment(e2)) {
                std::error_code e3;
                if (fileIt->is_regular_file(e3) && isOsuFile(fileIt->path())) {
                    files.push_back(fileIt->path());
                }
            }
        }
        return files;
    }

} // namespace

BeatmapIndexStats BeatmapIndex::build(const fs::path& songsDir, const fs::path& cacheFile, const ProgressFn& progress)
{
    BeatmapIndexStats stats;
    byHash_.clear();

    const std::vector<fs::path> files = listBeatmapFiles(songsDir);
    stats.files = files.size();

    const std::unordered_map<std::string, CacheEntry> oldCache = loadCache(cacheFile);
    std::unordered_map<std::string, CacheEntry> newCache;
    newCache.reserve(files.size());

    size_t done = 0;
    for (const fs::path& file : files) {
        ++done;

        std::error_code ec;
        const std::string key = relativeKey(fs::relative(file, songsDir, ec));
        const uint64_t size = static_cast<uint64_t>(fs::file_size(file, ec));
        const std::error_code sizeEc = ec;
        const int64_t mtime = static_cast<int64_t>(fs::last_write_time(file, ec).time_since_epoch().count());

        if (!sizeEc && !ec) {
            CacheEntry entry;
            entry.size = size;
            entry.mtime = mtime;

            const auto cached = oldCache.find(key);
            if (cached != oldCache.end() && cached->second.size == size && cached->second.mtime == mtime) {
                entry.md5 = cached->second.md5;
                ++stats.fromCache;
            }
            else {
                try {
                    entry.md5 = md5Hex(loadFile(file));
                    ++stats.hashed;
                }
                catch (const std::exception&) {
                    entry.md5.clear();   // unreadable file - skip it
                }
            }

            if (!entry.md5.empty()) {
                byHash_.emplace(entry.md5, file);   // first one wins when the same map is in two folders
                newCache[key] = std::move(entry);
            }
        }

        if (progress && !progress(done, stats.files)) {
            stats.cancelled = true;
            return stats;
        }
    }

    // rewrite the cache only when something changed (new, changed or deleted files)
    if (!cacheFile.empty() && (stats.hashed > 0 || newCache.size() != oldCache.size())) {
        saveCache(cacheFile, newCache);
    }

    return stats;
}

std::optional<fs::path> BeatmapIndex::find(const std::string& md5Hex) const
{
    const auto it = byHash_.find(md5Hex);
    if (it == byHash_.end()) {
        return std::nullopt;
    }
    return it->second;
}
