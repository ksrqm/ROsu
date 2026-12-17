#include "src/core/RenderSettings/RenderSettingsStore.h"

#include <cassert>
#include <filesystem>

static void settings_round_trip_string()
{
    RenderSettings s;
    s.cursor_size = 1.5f;
    s.fps = 30;
    s.encoder = VideoEncoder::NvencH264;
    s.motionblur_approachcircle = false;
    s.skin_path = std::filesystem::path(u8"skiny/\u017c\u00f3\u0142\u0107");

    SettingsLoadResult r = SettingsStorage::from_json_string(SettingsStorage::to_json_string(s));
    assert(r.loaded_from_file);
    assert(r.settings == s);
}

static void settings_garbage()
{
    SettingsLoadResult r = SettingsStorage::from_json_string("{ to nie jest json");
    assert(!r.loaded_from_file);
    assert(!r.error_message.empty());
    assert(r.settings == RenderSettings{});
}

static void settings_missing_key()
{
    SettingsLoadResult r = SettingsStorage::from_json_string("{\"fps\": 30}");
    assert(r.loaded_from_file);
    assert(r.settings.fps == 30);
    assert(r.settings.width == RenderSettings{}.width);
}

static void settings_out_of_range()
{
    SettingsLoadResult r = SettingsStorage::from_json_string("{\"width\": 99999}");
    assert(r.settings.width == 7680);
}

static void settings_missing_file()
{
    SettingsLoadResult r = SettingsStorage::load("this_file_does_not_exist.json");
    assert(!r.loaded_from_file);
    assert(r.error_message.empty());
}

static void settings_file_round_trip()
{
    const std::filesystem::path p = std::filesystem::temp_directory_path() / "rosu_test" / "settings.json";

    RenderSettings s;
    s.fps = 144;
    s.skins_directory = std::filesystem::path(u8"C:/osu/Skins");
    s.osu_folder = std::filesystem::path(u8"C:/Users/test/AppData/Local/osu!");
    s.map_media = MapMedia::Video;

    std::string err;
    assert(SettingsStorage::save(p, s, &err));
    assert(SettingsStorage::load(p).settings == s);

    std::filesystem::remove_all(p.parent_path());
}

void run_settings_store_tests()
{
    settings_round_trip_string();
    settings_garbage();
    settings_missing_key();
    settings_out_of_range();
    settings_missing_file();
    settings_file_round_trip();
}