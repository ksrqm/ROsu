#include "src/core/Beatmap/OsuFolder.h"

#include <cstdlib>
#include <system_error>

std::filesystem::path detectOsuFolder()
{
#ifdef _WIN32
    wchar_t* localAppData = nullptr;
    std::size_t len = 0;
    if (_wdupenv_s(&localAppData, &len, L"LOCALAPPDATA") == 0 && localAppData != nullptr) {
        const std::filesystem::path base(localAppData);
        std::free(localAppData);

        const std::filesystem::path candidate = base / L"osu!";
        std::error_code ec;
        if (!base.empty() && std::filesystem::is_directory(candidate, ec)) {
            return candidate;
        }
    }
#endif
    return {};
}

std::filesystem::path songsDirectory(const std::filesystem::path& osuFolder)
{
    return osuFolder / "Songs";
}
