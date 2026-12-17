#pragma once

#include "src/core/Beatmap/Beatmap.h"

#include <string_view>

// Parses the text of an .osu file. Throws std::runtime_error (with the line number)
// when a TimingPoints / HitObjects / Difficulty line is malformed.
Beatmap parseBeatmap(std::string_view text);
