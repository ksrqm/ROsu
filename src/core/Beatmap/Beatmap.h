#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct Vec2f
{
    float x = 0.0f;
    float y = 0.0f;
};

enum class HitObjectType : uint8_t
{
    Circle,
    Slider,
    Spinner
};

struct HitObject
{
    HitObjectType type = HitObjectType::Circle;

    float x = 0.0f;          // playfield coordinates (512 x 384)
    float y = 0.0f;
    int32_t time = 0;        // ms
    bool newCombo = false;
    int comboSkip = 0;       // how many extra combo colours to skip
    int hitSound = 0;

    // --- slider only
    char curveType = 'B';                 // B = bezier, C = catmull, L = linear, P = perfect circle
    std::vector<Vec2f> curvePoints;       // control points AFTER the head (the head is x, y)
    int slides = 1;                       // 1 = no repeats
    double length = 0.0;                  // length in osu! pixels

    // --- spinner only
    int32_t endTime = 0;
};

struct TimingPoint
{
    double time = 0.0;
    double beatLength = 500.0;   // uninherited: ms per beat; inherited: -100 / slider velocity multiplier
    int meter = 4;
    bool uninherited = true;
    int volume = 100;
};

struct BreakPeriod
{
    int32_t start = 0;
    int32_t end = 0;
};

struct Beatmap
{
    int formatVersion = 0;

    // [General]
    std::string audioFilename;
    int audioLeadIn = 0;
    int mode = 0;                 // 0 = osu!standard

    // [Metadata]
    std::string title;
    std::string titleUnicode;
    std::string artist;
    std::string artistUnicode;
    std::string creator;
    std::string version;          // difficulty name
    int beatmapId = 0;
    int beatmapSetId = 0;

    // [Difficulty]
    float hp = 5.0f;
    float cs = 5.0f;
    float od = 5.0f;
    float ar = 5.0f;              // falls back to OD when the file has no ApproachRate
    double sliderMultiplier = 1.4;
    double sliderTickRate = 1.0;

    // [Events]
    std::string backgroundFile;
    std::string videoFile;
    int videoOffset = 0;
    std::vector<BreakPeriod> breaks;

    std::vector<TimingPoint> timingPoints;
    std::vector<HitObject> hitObjects;
};
