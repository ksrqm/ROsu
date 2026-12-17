#include "src/core/Beatmap/BeatmapIndex.h"
#include "src/core/Beatmap/BeatmapParser.h"
#include "src/core/FileUtils/osrLoader.h"
#include "src/core/Hash/Md5.h"
#include "src/GUI/MapLookup/MapLookup.h"

#include <cassert>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <thread>

// ----------------------------------------------------------------------- MD5

static void md5_known_vectors()
{
    assert(md5Hex(std::string("")) == "d41d8cd98f00b204e9800998ecf8427e");
    assert(md5Hex(std::string("abc")) == "900150983cd24fb0d6963f7d28e17f72");
    assert(md5Hex(std::string("The quick brown fox jumps over the lazy dog")) == "9e107d9d372bb6826bd81d3542a419d6");
}

// lengths around the 55/56 and 63/64 byte padding boundaries (values from Python hashlib)
static void md5_padding_boundaries()
{
    assert(md5Hex(std::string(55, 'a')) == "ef1772b6dff9a122358552954ad0df65");
    assert(md5Hex(std::string(56, 'a')) == "3b0c8ac703f828b04c6c197006d17218");
    assert(md5Hex(std::string(63, 'a')) == "b06521f39153d618550606be297466d5");
    assert(md5Hex(std::string(64, 'a')) == "014842d480b571495a4a0363793f7367");
    assert(md5Hex(std::string(65, 'a')) == "c743a45e0d2e6a95cb859adae0248435");
    assert(md5Hex(std::string(119, 'a')) == "8a7bd0732ed6a28ce75f6dabc90e1613");
    assert(md5Hex(std::string(120, 'a')) == "5f61c0ccad4cac44c75ff505e1f1e537");
    assert(md5Hex(std::string(128, 'a')) == "e510683b3f5ffe4093d021808bc6ff70");
}

// a real 100 KB file, hashed by Python: hashlib.md5(open('replay.osr','rb').read())
static void md5_real_file()
{
    assert(md5Hex(loadFile("replay.osr")) == "f4d5b71e5f9a4f81a1e2e88894cec775");
}

// -------------------------------------------------------------------- parser

static const char* kSampleMap =
    "osu file format v14\r\n"
    "\r\n"
    "[General]\r\n"
    "AudioFilename: audio.mp3\r\n"
    "AudioLeadIn: 0\r\n"
    "Mode: 0\r\n"
    "\r\n"
    "[Metadata]\r\n"
    "Title:Test Song\r\n"
    "TitleUnicode:Test Song\r\n"
    "Artist:Some Artist\r\n"
    "Creator:mapper\r\n"
    "Version:Insane\r\n"
    "BeatmapID:123\r\n"
    "BeatmapSetID:45\r\n"
    "\r\n"
    "[Difficulty]\r\n"
    "HPDrainRate:6\r\n"
    "CircleSize:4.2\r\n"
    "OverallDifficulty:8.5\r\n"
    "ApproachRate:9.3\r\n"
    "SliderMultiplier:1.8\r\n"
    "SliderTickRate:2\r\n"
    "\r\n"
    "[Events]\r\n"
    "//Background and Video events\r\n"
    "0,0,\"bg.jpg\",0,0\r\n"
    "Video,-120,\"intro.mp4\"\r\n"
    "//Break Periods\r\n"
    "2,10000,12000\r\n"
    "//Storyboard Layer 0 (Background)\r\n"
    "Sprite,Background,Centre,\"x.png\",320,240\r\n"
    " F,0,0,100,1\r\n"
    "\r\n"
    "[TimingPoints]\r\n"
    "1000,500,4,2,0,60,1,0\r\n"
    "5000,-50,4,2,0,70,0,1\r\n"
    "\r\n"
    "[HitObjects]\r\n"
    "256,192,1000,5,0,0:0:0:0:\r\n"
    "100,100,1500,2,0,B|200:100|300:150,2,250.5,2|0|2,0:0|0:0|0:0,0:0:0:0:\r\n"
    "256,192,3000,12,0,5000,0:0:0:0:\r\n"
    "10,10,6000,128,0,6500:0:0:0:0:\r\n";   // mania hold note: must be ignored

static void parser_sample_map()
{
    const Beatmap m = parseBeatmap(kSampleMap);

    assert(m.formatVersion == 14);
    assert(m.audioFilename == "audio.mp3");
    assert(m.mode == 0);
    assert(m.title == "Test Song");
    assert(m.artist == "Some Artist");
    assert(m.creator == "mapper");
    assert(m.version == "Insane");
    assert(m.beatmapId == 123 && m.beatmapSetId == 45);

    assert(m.hp == 6.0f && m.cs == 4.2f && m.od == 8.5f && m.ar == 9.3f);
    assert(m.sliderMultiplier == 1.8 && m.sliderTickRate == 2.0);

    assert(m.backgroundFile == "bg.jpg");
    assert(m.videoFile == "intro.mp4" && m.videoOffset == -120);
    assert(m.breaks.size() == 1 && m.breaks[0].start == 10000 && m.breaks[0].end == 12000);

    assert(m.timingPoints.size() == 2);
    assert(m.timingPoints[0].time == 1000.0 && m.timingPoints[0].beatLength == 500.0 && m.timingPoints[0].uninherited);
    assert(m.timingPoints[1].beatLength == -50.0 && !m.timingPoints[1].uninherited && m.timingPoints[1].volume == 70);

    assert(m.hitObjects.size() == 3);   // the mania hold note is skipped

    const HitObject& circle = m.hitObjects[0];
    assert(circle.type == HitObjectType::Circle);
    assert(circle.x == 256.0f && circle.y == 192.0f && circle.time == 1000);
    assert(circle.newCombo);

    const HitObject& slider = m.hitObjects[1];
    assert(slider.type == HitObjectType::Slider);
    assert(!slider.newCombo);
    assert(slider.curveType == 'B');
    assert(slider.curvePoints.size() == 2);
    assert(slider.curvePoints[1].x == 300.0f && slider.curvePoints[1].y == 150.0f);
    assert(slider.slides == 2 && slider.length == 250.5);

    const HitObject& spinner = m.hitObjects[2];
    assert(spinner.type == HitObjectType::Spinner);
    assert(spinner.time == 3000 && spinner.endTime == 5000);
    assert(spinner.newCombo);
}

static void parser_ar_falls_back_to_od()
{
    const Beatmap m = parseBeatmap("[Difficulty]\nOverallDifficulty:7\nCircleSize:4\n");
    assert(m.ar == 7.0f);
}

static void parser_handles_bom_and_lf()
{
    const std::string text = std::string("\xEF\xBB\xBF") + "osu file format v14\n[Metadata]\nTitle:Bom\n";
    const Beatmap m = parseBeatmap(text);
    assert(m.formatVersion == 14 && m.title == "Bom");
}

static void parser_empty_text()
{
    const Beatmap m = parseBeatmap("");
    assert(m.hitObjects.empty() && m.timingPoints.empty());
}

static void parser_bad_hit_object()
{
    bool thrown = false;
    try { parseBeatmap("[HitObjects]\n256,192,abc,1,0\n"); }
    catch (const std::runtime_error&) { thrown = true; }
    assert(thrown);

    thrown = false;
    try { parseBeatmap("[HitObjects]\n256,192\n"); }
    catch (const std::runtime_error&) { thrown = true; }
    assert(thrown);
}

// --------------------------------------------------------------------- index

static void writeFile(const std::filesystem::path& p, const std::string& content)
{
    std::filesystem::create_directories(p.parent_path());
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    out << content;
}

static void index_build_find_and_cache()
{
    namespace fs = std::filesystem;
    const fs::path root = fs::temp_directory_path() / "rosu_index_test";
    fs::remove_all(root);

    const fs::path songs = root / "Songs";
    const fs::path cache = root / "cache" / "index.tsv";

    const std::string mapA = "osu file format v14\n[Metadata]\nTitle:A\n";
    const std::string mapB = "osu file format v14\n[Metadata]\nTitle:B (longer)\n";

    writeFile(songs / "100 Artist - A" / "a.osu", mapA);
    writeFile(songs / "200 Artist - B" / "b.OSU", mapB);                 // extension case does not matter
    writeFile(songs / "200 Artist - B" / "readme.txt", "not a map");     // ignored
    writeFile(songs / "200 Artist - B" / "sb" / "deep.osu", "ignored");  // only two levels are scanned
    writeFile(songs / "loose.osu", "ignored");                           // not inside a set folder

    // first build: everything is hashed
    BeatmapIndex index;
    BeatmapIndexStats s1 = index.build(songs, cache);
    assert(s1.files == 2 && s1.hashed == 2 && s1.fromCache == 0 && !s1.cancelled);
    assert(index.size() == 2);

    const auto foundA = index.find(md5Hex(mapA));
    assert(foundA.has_value() && foundA->filename() == "a.osu");
    const auto foundB = index.find(md5Hex(mapB));
    assert(foundB.has_value() && foundB->filename() == "b.OSU");
    assert(!index.find("00000000000000000000000000000000").has_value());

    // second build: everything comes from the cache
    BeatmapIndex index2;
    BeatmapIndexStats s2 = index2.build(songs, cache);
    assert(s2.hashed == 0 && s2.fromCache == 2);
    assert(index2.find(md5Hex(mapA)).has_value());

    // a changed file (different size) is hashed again, the other one is not
    const std::string mapA2 = mapA + "Artist:changed\n";
    writeFile(songs / "100 Artist - A" / "a.osu", mapA2);
    BeatmapIndex index3;
    BeatmapIndexStats s3 = index3.build(songs, cache);
    assert(s3.hashed == 1 && s3.fromCache == 1);
    assert(index3.find(md5Hex(mapA2)).has_value());
    assert(!index3.find(md5Hex(mapA)).has_value());

    // a damaged cache is ignored, not fatal
    writeFile(cache, "garbage\n\t\t\n");
    BeatmapIndex index4;
    BeatmapIndexStats s4 = index4.build(songs, cache);
    assert(s4.hashed == 2);

    // cancelling stops early
    BeatmapIndex index5;
    BeatmapIndexStats s5 = index5.build(songs, {}, [](size_t, size_t) { return false; });
    assert(s5.cancelled);

    fs::remove_all(root);
}

static void index_missing_folder()
{
    BeatmapIndex index;
    BeatmapIndexStats s = index.build("this_folder_does_not_exist");
    assert(s.files == 0 && index.size() == 0);
}

static void waitForLookup(MapLookup& lookup)
{
    for (int i = 0; i < 2000 && lookup.state() == MapState::Searching; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        lookup.poll();
    }
}

static void map_lookup_states()
{
    namespace fs = std::filesystem;
    const fs::path root = fs::temp_directory_path() / "rosu_lookup_test";
    fs::remove_all(root);
    fs::create_directories(root / "Songs" / "1 Artist - Title");
    writeFile(root / "Songs" / "1 Artist - Title" / "a.osu", kSampleMap);
    const std::string hash = md5Hex(std::string(kSampleMap));

    MapLookup lookup;
    assert(lookup.state() == MapState::Idle);

    // found
    lookup.start(hash, root, root / "cache.tsv");
    waitForLookup(lookup);
    assert(lookup.state() == MapState::Found);
    assert(lookup.beatmap().has_value() && !lookup.beatmap()->hitObjects.empty());

    // unknown hash
    lookup.start("00000000000000000000000000000000", root, root / "cache.tsv");
    waitForLookup(lookup);
    assert(lookup.state() == MapState::NotFound);

    // no osu! folder / no Songs
    lookup.start(hash, {}, {});
    assert(lookup.state() == MapState::NoFolder);
    lookup.start(hash, root / "nope", {});
    assert(lookup.state() == MapState::NoFolder);

    // restarting while searching must not crash or hang
    lookup.start(hash, root, {});
    lookup.start(hash, root, {});
    lookup.reset();
    assert(lookup.state() == MapState::Idle);

    fs::remove_all(root);
}

void run_beatmap_tests()
{
    md5_known_vectors();
    md5_padding_boundaries();
    md5_real_file();

    parser_sample_map();
    parser_ar_falls_back_to_od();
    parser_handles_bom_and_lf();
    parser_empty_text();
    parser_bad_hit_object();

    index_build_find_and_cache();
    index_missing_folder();

    map_lookup_states();
}
