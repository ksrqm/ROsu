#pragma once

#include "src/core/RenderSettings/RenderSettings.h"

namespace gui {

    // Rysuje okno ustawien. `open` = widocznosc (X w rogu ja zeruje).
    // Zwraca true, gdy uzytkownik cos zmienil w tej klatce.
    bool renderSettingsWindow(RenderSettings& s, bool& open);

}