#include "src/core/RenderSettings/SettingsStorage.h"

#include <cstdlib>
#include <exception>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>
#include <system_error>

namespace {

    using json = nlohmann::json;

    constexpr int kSettingsFormatVersion = 1;

    std::string path_to_utf8(const std::filesystem::path& p) {
        const std::u8string u8 = p.u8string();
        return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
    }

    std::filesystem::path utf8_to_path(std::string_view s) {
        return std::filesystem::path(
            std::u8string_view(reinterpret_cast<const char8_t*>(s.data()), s.size()));
    }

    void set_error(std::string* error_message, std::string_view text) {
        if (error_message != nullptr) {
            *error_message = text;
        }
    }

}

namespace SettingsStorage {

    std::filesystem::path default_path() {
#ifdef _WIN32
        wchar_t* appdata = nullptr;
        std::size_t len = 0;
        if (_wdupenv_s(&appdata, &len, L"APPDATA") == 0 && appdata != nullptr) {
            std::filesystem::path base(appdata);
            std::free(appdata);
            if (!base.empty()) {
                return base / L"ROsu" / L"settings.json";
            }
        }
#else
        if (const char* home = std::getenv("HOME"); home != nullptr && *home != '\0') {
            return std::filesystem::path(home) / ".config" / "ROsu" / "settings.json";
        }
#endif
        return std::filesystem::path("ROsu") / "settings.json";
    }

    std::string to_json_string(const RenderSettings& raw) {
        const RenderSettings s = sanitized(raw);

        const json j = {
            {"version",              kSettingsFormatVersion},
            {"cursor_size",          s.cursor_size},
            {"background_dim",       s.background_dim},
            {"skin_path",            path_to_utf8(s.skin_path)},
            {"enable_storyboard",    s.enable_storyboard},
            {"enable_video",         s.enable_video},
            {"motion_blur_enabled",  s.motion_blur_enabled},
            {"motion_blur_strength", s.motion_blur_strength},
            {"master_volume",        s.master_volume},
            {"music_volume",         s.music_volume},
            {"hitsound_volume",      s.hitsound_volume},
            {"encoder",              to_ffmpeg_encoder(s.encoder)},
            {"width",                s.width},
            {"height",               s.height},
            {"fps",                  s.fps},
            {"crf",                  s.crf},
            {"output_path",          path_to_utf8(s.output_path)},
        };

        return j.dump(2);
    }

    SettingsLoadResult from_json_string(std::string_view json_text) {
        SettingsLoadResult result{};

        try {
            const json j = json::parse(json_text);
            if (!j.is_object()) {
                result.error_message = "Plik ustawieñ musi zawieraæ obiekt JSON na najwy¿szym poziomie.";
                return result;
            }

            const RenderSettings defaults{};
            RenderSettings s{};

            s.cursor_size = j.value("cursor_size", defaults.cursor_size);
            s.background_dim = j.value("background_dim", defaults.background_dim);
            s.skin_path = utf8_to_path(j.value("skin_path", path_to_utf8(defaults.skin_path)));
            s.enable_storyboard = j.value("enable_storyboard", defaults.enable_storyboard);
            s.enable_video = j.value("enable_video", defaults.enable_video);

            s.motion_blur_enabled = j.value("motion_blur_enabled", defaults.motion_blur_enabled);
            s.motion_blur_strength = j.value("motion_blur_strength", defaults.motion_blur_strength);

            s.master_volume = j.value("master_volume", defaults.master_volume);
            s.music_volume = j.value("music_volume", defaults.music_volume);
            s.hitsound_volume = j.value("hitsound_volume", defaults.hitsound_volume);

            const std::string encoder_str =
                j.value("encoder", std::string(to_ffmpeg_encoder(defaults.encoder)));
            s.encoder = video_encoder_from_string(encoder_str);

            s.width = j.value("width", defaults.width);
            s.height = j.value("height", defaults.height);
            s.fps = j.value("fps", defaults.fps);
            s.crf = j.value("crf", defaults.crf);
            s.output_path = utf8_to_path(j.value("output_path", path_to_utf8(defaults.output_path)));

            result.settings = sanitized(s);
            result.loaded_from_file = true;
            return result;
        }
        catch (const std::exception& e) {
            result.settings = RenderSettings{};
            result.loaded_from_file = false;
            result.error_message = e.what();
            return result;
        }
    }

    SettingsLoadResult load(const std::filesystem::path& file_path) {
        std::error_code ec;
        const bool exists = std::filesystem::exists(file_path, ec);
        if (ec) {
            SettingsLoadResult result{};
            result.error_message = "Nie uda³o siê sprawdziæ pliku ustawieñ: " + ec.message();
            return result;
        }
        if (!exists) {
            return SettingsLoadResult{};
        }

        std::ifstream file(file_path, std::ios::binary);
        if (!file.is_open()) {
            SettingsLoadResult result{};
            result.error_message = "Nie uda³o siê otworzyæ pliku ustawieñ do odczytu.";
            return result;
        }

        std::ostringstream buffer;
        buffer << file.rdbuf();
        if (file.bad()) {
            SettingsLoadResult result{};
            result.error_message = "B³¹d odczytu danych z pliku ustawieñ.";
            return result;
        }

        return from_json_string(buffer.str());
    }

    bool save(
        const std::filesystem::path& file_path,
        const RenderSettings& settings,
        std::string* error_message) {
        if (error_message != nullptr) {
            error_message->clear();
        }

        std::error_code ec;
        const std::filesystem::path parent = file_path.parent_path();
        if (!parent.empty()) {
            std::filesystem::create_directories(parent, ec);
            if (ec) {
                set_error(error_message, "Nie uda³o siê utworzyæ katalogu ustawieñ: " + ec.message());
                return false;
            }
        }

        std::filesystem::path tmp_path = file_path;
        tmp_path += ".tmp";

        {
            std::ofstream file(tmp_path, std::ios::binary | std::ios::trunc);
            if (!file.is_open()) {
                set_error(error_message, "Nie uda³o siê otworzyæ pliku tymczasowego do zapisu.");
                return false;
            }

            const std::string payload = to_json_string(settings);
            file.write(payload.data(), static_cast<std::streamsize>(payload.size()));
            file.flush();
            if (!file.good()) {
                file.close();
                std::filesystem::remove(tmp_path, ec);
                set_error(error_message, "Nie uda³o siê zapisaæ danych ustawieñ na dysk.");
                return false;
            }
        }

        std::filesystem::rename(tmp_path, file_path, ec);
        if (ec) {
            std::error_code remove_ec;
            std::filesystem::remove(tmp_path, remove_ec);
            set_error(error_message, "Nie uda³o siê podmieniæ pliku ustawieñ: " + ec.message());
            return false;
        }

        return true;
    }

}