#pragma once

#include "src/core/Beatmap/Beatmap.h"

#include <atomic>
#include <cstddef>
#include <filesystem>
#include <future>
#include <optional>
#include <string>

enum class MapState
{
    Idle,       // no replay loaded
    Searching,  // background thread is indexing / looking
    Found,
    NotFound,   // Songs scanned, no map with this hash
    NoFolder,   // osu! folder not set or has no Songs folder
    Error       // map found but could not be read / parsed
};

// Finds the beatmap of a replay (by MD5) in the osu! Songs folder on a background thread,
// so the window never freezes. Call poll() once per frame.
class MapLookup
{
public:
    MapLookup() = default;
    ~MapLookup();

    MapLookup(const MapLookup&) = delete;
    MapLookup& operator=(const MapLookup&) = delete;

    // Cancels a running lookup (waits for it) and starts a new one.
    void start(const std::string& beatmapHash,
               const std::filesystem::path& osuFolder,
               const std::filesystem::path& cacheFile);

    // Cancels a running lookup (waits for it) and goes back to Idle.
    void reset();

    // Picks up the result of the background thread. Cheap, call every frame.
    void poll();

    [[nodiscard]] MapState state() const noexcept { return state_; }
    [[nodiscard]] size_t done() const noexcept { return done_.load(); }
    [[nodiscard]] size_t total() const noexcept { return total_.load(); }
    [[nodiscard]] const std::optional<Beatmap>& beatmap() const noexcept { return beatmap_; }
    [[nodiscard]] const std::filesystem::path& path() const noexcept { return path_; }
    [[nodiscard]] const std::string& error() const noexcept { return error_; }
    [[nodiscard]] const std::filesystem::path& lookedInFolder() const noexcept { return folder_; }

private:
    struct Result
    {
        MapState state = MapState::Idle;
        std::optional<Beatmap> beatmap;
        std::filesystem::path path;
        std::string error;
    };

    void cancelAndWait();

    std::future<Result> future_;
    std::atomic<bool> cancel_{ false };
    std::atomic<size_t> done_{ 0 };
    std::atomic<size_t> total_{ 0 };

    MapState state_ = MapState::Idle;
    std::optional<Beatmap> beatmap_;
    std::filesystem::path path_;
    std::filesystem::path folder_;   // folder used for the last lookup
    std::string error_;
};
