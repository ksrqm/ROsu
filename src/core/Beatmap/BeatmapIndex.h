#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>

struct BeatmapIndexStats
{
    size_t files = 0;       // .osu files found
    size_t hashed = 0;      // files that had to be read and hashed this time
    size_t fromCache = 0;   // files whose hash came from the cache (same size and modification time)
    bool cancelled = false;
};

// Maps MD5 hash -> path of the .osu file, for every map in the osu! Songs folder.
// Hashing thousands of files is slow, so the result is cached in a small text file
// (path, size, modification time, md5) and only new or changed files are hashed again.
class BeatmapIndex
{
public:
    // Called after every file: (done, total). Return false to stop (the index stays incomplete
    // and the cache is not written).
    using ProgressFn = std::function<bool(size_t done, size_t total)>;

    // Songs layout: Songs/<beatmap set folder>/<difficulty>.osu
    BeatmapIndexStats build(const std::filesystem::path& songsDir,
                            const std::filesystem::path& cacheFile = {},
                            const ProgressFn& progress = {});

    [[nodiscard]] std::optional<std::filesystem::path> find(const std::string& md5Hex) const;
    [[nodiscard]] size_t size() const noexcept { return byHash_.size(); }

private:
    std::unordered_map<std::string, std::filesystem::path> byHash_;
};
