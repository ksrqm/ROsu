#include "src/GUI/MapLookup/MapLookup.h"

#include "src/core/Beatmap/BeatmapIndex.h"
#include "src/core/Beatmap/BeatmapParser.h"
#include "src/core/Beatmap/OsuFolder.h"
#include "src/core/FileUtils/osrLoader.h"

#include <chrono>
#include <exception>
#include <system_error>
#include <utility>

MapLookup::~MapLookup()
{
    cancelAndWait();
}

void MapLookup::cancelAndWait()
{
    if (future_.valid()) {
        cancel_ = true;
        future_.wait();
        future_ = {};
    }
}

void MapLookup::reset()
{
    cancelAndWait();
    state_ = MapState::Idle;
    beatmap_.reset();
    path_.clear();
    folder_.clear();
    error_.clear();
    done_ = 0;
    total_ = 0;
}

void MapLookup::start(const std::string& beatmapHash,
                      const std::filesystem::path& osuFolder,
                      const std::filesystem::path& cacheFile)
{
    reset();
    folder_ = osuFolder;

    std::error_code ec;
    const std::filesystem::path songs = songsDirectory(osuFolder);
    if (osuFolder.empty() || !std::filesystem::is_directory(songs, ec)) {
        state_ = MapState::NoFolder;
        return;
    }
    if (beatmapHash.empty()) {
        state_ = MapState::NotFound;
        return;
    }

    cancel_ = false;
    state_ = MapState::Searching;

    future_ = std::async(std::launch::async, [this, beatmapHash, songs, cacheFile]() {
        Result result;
        try {
            BeatmapIndex index;
            const BeatmapIndexStats stats = index.build(
                songs, cacheFile,
                [this](size_t done, size_t total) {
                    done_ = done;
                    total_ = total;
                    return !cancel_.load();
                });

            if (stats.cancelled) {
                result.state = MapState::Idle;
                return result;
            }

            const auto found = index.find(beatmapHash);
            if (!found) {
                result.state = MapState::NotFound;
                return result;
            }

            const std::vector<uint8_t> bytes = loadFile(*found);
            result.beatmap = parseBeatmap(std::string_view(
                reinterpret_cast<const char*>(bytes.data()), bytes.size()));
            result.path = *found;
            result.state = MapState::Found;
        }
        catch (const std::exception& e) {
            result.state = MapState::Error;
            result.error = e.what();
        }
        return result;
    });
}

void MapLookup::poll()
{
    if (!future_.valid()) return;
    if (future_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;

    Result result = future_.get();
    future_ = {};
    state_ = result.state;
    beatmap_ = std::move(result.beatmap);
    path_ = std::move(result.path);
    error_ = std::move(result.error);
}
