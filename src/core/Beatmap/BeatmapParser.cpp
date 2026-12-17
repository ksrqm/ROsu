#include "src/core/Beatmap/BeatmapParser.h"

#include <charconv>
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

    std::string_view trim(std::string_view s)
    {
        while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r')) {
            s.remove_prefix(1);
        }
        while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) {
            s.remove_suffix(1);
        }
        return s;
    }

    std::vector<std::string_view> split(std::string_view s, char separator)
    {
        std::vector<std::string_view> parts;
        size_t start = 0;
        while (true) {
            const size_t pos = s.find(separator, start);
            if (pos == std::string_view::npos) {
                parts.push_back(s.substr(start));
                break;
            }
            parts.push_back(s.substr(start, pos - start));
            start = pos + 1;
        }
        return parts;
    }

    [[noreturn]] void fail(const char* what, int line)
    {
        throw std::runtime_error(std::string("Invalid ") + what + " at line " + std::to_string(line));
    }

    double parseDouble(std::string_view s, const char* what, int line)
    {
        s = trim(s);
        double value = 0.0;
        const auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), value);
        if (ec != std::errc() || ptr != s.data() + s.size()) {
            fail(what, line);
        }
        return value;
    }

    int parseInt(std::string_view s, const char* what, int line)
    {
        // some old maps write integers as "100.0"; accept anything numeric
        return static_cast<int>(std::lround(parseDouble(s, what, line)));
    }

    std::string unquote(std::string_view s)
    {
        s = trim(s);
        if (s.size() >= 2 && s.front() == '"' && s.back() == '"') {
            s = s.substr(1, s.size() - 2);
        }
        return std::string(s);
    }

    enum class Section { None, General, Editor, Metadata, Difficulty, Events, TimingPoints, Colours, HitObjects, Other };

    Section sectionFromName(std::string_view name)
    {
        if (name == "General")      return Section::General;
        if (name == "Editor")       return Section::Editor;
        if (name == "Metadata")     return Section::Metadata;
        if (name == "Difficulty")   return Section::Difficulty;
        if (name == "Events")       return Section::Events;
        if (name == "TimingPoints") return Section::TimingPoints;
        if (name == "Colours")      return Section::Colours;
        if (name == "HitObjects")   return Section::HitObjects;
        return Section::Other;
    }

    // "Key: Value" -> true and fills key/value
    bool splitKeyValue(std::string_view line, std::string_view& key, std::string_view& value)
    {
        const size_t colon = line.find(':');
        if (colon == std::string_view::npos) {
            return false;
        }
        key = trim(line.substr(0, colon));
        value = trim(line.substr(colon + 1));
        return true;
    }

    void parseGeneral(Beatmap& map, std::string_view line, int lineNo)
    {
        std::string_view key, value;
        if (!splitKeyValue(line, key, value)) return;

        if (key == "AudioFilename")      map.audioFilename = std::string(value);
        else if (key == "AudioLeadIn")   map.audioLeadIn = parseInt(value, "AudioLeadIn", lineNo);
        else if (key == "Mode")          map.mode = parseInt(value, "Mode", lineNo);
    }

    void parseMetadata(Beatmap& map, std::string_view line, int lineNo)
    {
        std::string_view key, value;
        if (!splitKeyValue(line, key, value)) return;

        if (key == "Title")              map.title = std::string(value);
        else if (key == "TitleUnicode")  map.titleUnicode = std::string(value);
        else if (key == "Artist")        map.artist = std::string(value);
        else if (key == "ArtistUnicode") map.artistUnicode = std::string(value);
        else if (key == "Creator")       map.creator = std::string(value);
        else if (key == "Version")       map.version = std::string(value);
        else if (key == "BeatmapID")     map.beatmapId = parseInt(value, "BeatmapID", lineNo);
        else if (key == "BeatmapSetID")  map.beatmapSetId = parseInt(value, "BeatmapSetID", lineNo);
    }

    void parseDifficulty(Beatmap& map, std::string_view line, int lineNo, bool& hasAr)
    {
        std::string_view key, value;
        if (!splitKeyValue(line, key, value)) return;

        if (key == "HPDrainRate")             map.hp = static_cast<float>(parseDouble(value, "HPDrainRate", lineNo));
        else if (key == "CircleSize")         map.cs = static_cast<float>(parseDouble(value, "CircleSize", lineNo));
        else if (key == "OverallDifficulty")  map.od = static_cast<float>(parseDouble(value, "OverallDifficulty", lineNo));
        else if (key == "ApproachRate") {
            map.ar = static_cast<float>(parseDouble(value, "ApproachRate", lineNo));
            hasAr = true;
        }
        else if (key == "SliderMultiplier")   map.sliderMultiplier = parseDouble(value, "SliderMultiplier", lineNo);
        else if (key == "SliderTickRate")     map.sliderTickRate = parseDouble(value, "SliderTickRate", lineNo);
    }

    void parseEvent(Beatmap& map, std::string_view line, int lineNo)
    {
        // storyboard commands start with a letter, too (F, M, S, ...) - we only match known event types
        const auto f = split(line, ',');
        const std::string_view type = trim(f[0]);

        if ((type == "0") && f.size() >= 3) {
            if (map.backgroundFile.empty()) {
                map.backgroundFile = unquote(f[2]);
            }
        }
        else if ((type == "1" || type == "Video") && f.size() >= 3) {
            map.videoOffset = parseInt(f[1], "video offset", lineNo);
            map.videoFile = unquote(f[2]);
        }
        else if ((type == "2" || type == "Break") && f.size() >= 3) {
            BreakPeriod b;
            b.start = parseInt(f[1], "break start", lineNo);
            b.end = parseInt(f[2], "break end", lineNo);
            map.breaks.push_back(b);
        }
    }

    void parseTimingPoint(Beatmap& map, std::string_view line, int lineNo)
    {
        const auto f = split(line, ',');
        if (f.size() < 2) {
            fail("timing point", lineNo);
        }

        TimingPoint tp;
        tp.time = parseDouble(f[0], "timing point time", lineNo);
        tp.beatLength = parseDouble(f[1], "timing point beat length", lineNo);
        if (f.size() > 2) tp.meter = parseInt(f[2], "timing point meter", lineNo);
        if (f.size() > 5) tp.volume = parseInt(f[5], "timing point volume", lineNo);
        if (f.size() > 6) tp.uninherited = (parseInt(f[6], "timing point type", lineNo) != 0);

        map.timingPoints.push_back(tp);
    }

    void parseHitObject(Beatmap& map, std::string_view line, int lineNo)
    {
        const auto f = split(line, ',');
        if (f.size() < 5) {
            fail("hit object", lineNo);
        }

        const int typeBits = parseInt(f[3], "hit object type", lineNo);

        HitObject o;
        if (typeBits & 1)      o.type = HitObjectType::Circle;
        else if (typeBits & 2) o.type = HitObjectType::Slider;
        else if (typeBits & 8) o.type = HitObjectType::Spinner;
        else return;   // e.g. mania hold notes - not osu!standard

        o.x = static_cast<float>(parseDouble(f[0], "hit object x", lineNo));
        o.y = static_cast<float>(parseDouble(f[1], "hit object y", lineNo));
        o.time = parseInt(f[2], "hit object time", lineNo);
        o.newCombo = (typeBits & 4) != 0;
        o.comboSkip = (typeBits >> 4) & 7;
        o.hitSound = parseInt(f[4], "hit object sound", lineNo);

        if (o.type == HitObjectType::Slider) {
            if (f.size() < 8) {
                fail("slider", lineNo);
            }

            // "B|x:y|x:y|..." - the first token is the curve type
            const auto curve = split(f[5], '|');
            if (curve.empty() || curve[0].empty()) {
                fail("slider curve", lineNo);
            }
            o.curveType = curve[0][0];

            for (size_t i = 1; i < curve.size(); ++i) {
                const size_t colon = curve[i].find(':');
                if (colon == std::string_view::npos) {
                    fail("slider curve point", lineNo);
                }
                Vec2f p;
                p.x = static_cast<float>(parseDouble(curve[i].substr(0, colon), "slider point x", lineNo));
                p.y = static_cast<float>(parseDouble(curve[i].substr(colon + 1), "slider point y", lineNo));
                o.curvePoints.push_back(p);
            }

            o.slides = parseInt(f[6], "slider repeat count", lineNo);
            o.length = parseDouble(f[7], "slider length", lineNo);
        }
        else if (o.type == HitObjectType::Spinner) {
            if (f.size() < 6) {
                fail("spinner", lineNo);
            }
            o.endTime = parseInt(f[5], "spinner end time", lineNo);
        }

        map.hitObjects.push_back(std::move(o));
    }

} // namespace

Beatmap parseBeatmap(std::string_view text)
{
    Beatmap map;
    bool hasAr = false;

    // UTF-8 BOM
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB && static_cast<unsigned char>(text[2]) == 0xBF) {
        text.remove_prefix(3);
    }

    Section section = Section::None;
    int lineNo = 0;
    size_t pos = 0;

    while (pos <= text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string_view::npos) {
            end = text.size();
        }
        std::string_view raw = text.substr(pos, end - pos);
        pos = end + 1;
        ++lineNo;

        const std::string_view line = trim(raw);
        if (line.empty() || line.substr(0, 2) == "//") {
            continue;
        }

        // "osu file format v14"
        if (line.substr(0, 17) == "osu file format v") {
            map.formatVersion = parseInt(line.substr(17), "format version", lineNo);
            continue;
        }

        if (line.front() == '[' && line.back() == ']') {
            section = sectionFromName(line.substr(1, line.size() - 2));
            continue;
        }

        switch (section) {
        case Section::General:      parseGeneral(map, line, lineNo); break;
        case Section::Metadata:     parseMetadata(map, line, lineNo); break;
        case Section::Difficulty:   parseDifficulty(map, line, lineNo, hasAr); break;
        case Section::Events:       parseEvent(map, line, lineNo); break;
        case Section::TimingPoints: parseTimingPoint(map, line, lineNo); break;
        case Section::HitObjects:   parseHitObject(map, line, lineNo); break;
        default: break;
        }
    }

    if (!hasAr) {
        map.ar = map.od;   // old maps: AR == OD
    }

    return map;
}
