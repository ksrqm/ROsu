#pragma once

#include <filesystem>
#include <string>
#include <string_view>

inline std::string path_to_utf8(const std::filesystem::path& p)
{
    const std::u8string u8 = p.u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

inline std::filesystem::path utf8_to_path(std::string_view s)
{
    return std::filesystem::path(
        std::u8string_view(reinterpret_cast<const char8_t*>(s.data()), s.size()));
}