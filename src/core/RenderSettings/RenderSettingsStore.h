#pragma once

#include "src/core/RenderSettings/RenderSettingsStore.h"

#include <filesystem>
#include <string>
#include <string_view>

struct SettingsLoadResult {
    RenderSettings settings{};
    bool loaded_from_file = false;
    std::string error_message{};
};

namespace SettingsStorage {

    [[nodiscard]] std::filesystem::path default_path();

    [[nodiscard]] SettingsLoadResult load(const std::filesystem::path& file_path);

    [[nodiscard]] bool save(
        const std::filesystem::path& file_path,
        const RenderSettings& settings,
        std::string* error_message = nullptr);

    [[nodiscard]] SettingsLoadResult from_json_string(std::string_view json_text);
    [[nodiscard]] std::string to_json_string(const RenderSettings& settings);

}