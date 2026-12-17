#pragma once

#include "src/GUI/MapLookup/MapLookup.h"

namespace gui {

    // Card with the beatmap found for the loaded replay (or why it was not found).
    // Draws nothing when the lookup is idle.
    void renderBeatmapInfo(const MapLookup& lookup);

}
