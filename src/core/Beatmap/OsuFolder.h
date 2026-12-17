#pragma once

#include <filesystem>

// %LOCALAPPDATA%\osu! when it exists (the default osu!stable install location), otherwise empty.
std::filesystem::path detectOsuFolder();

// <osu folder>\Songs
std::filesystem::path songsDirectory(const std::filesystem::path& osuFolder);
