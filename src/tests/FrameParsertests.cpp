#include "src/core/FrameData/FrameParser.h"
#include "src/core/LZMA/LZMAdecompression.h"
#include "src/core/FileUtils/osrLoader.h"
#include "src/core/ReplayParser.h"

#include <cassert>
#include <stdexcept>
#include <string>

static void frames_manual()
{
    std::vector<Frame> f = parseFrames("0|256|-500|0,-1|256|-500|0,100|10.5|20.5|5,-12345|0|0|0,");

    assert(f.size() == 3);
    assert(f[0].time == 0);
    assert(f[1].time == -1);
    assert(f[2].time == 99);
    assert(f[2].x == 10.5f);
    assert(f[2].y == 20.5f);
    assert(f[2].keys == 5);
}

static void frames_empty()
{
    assert(parseFrames("").empty());
}

static void frames_no_trailing_comma()
{
    std::vector<Frame> f = parseFrames("0|1|2|3");
    assert(f.size() == 1);
    assert(f[0].keys == 3);
}

static void frames_missing_field()
{
    bool thrown = false;
    try { parseFrames("1|2|3"); }
    catch (const std::runtime_error&) { thrown = true; }
    assert(thrown);
}

static void frames_not_a_number()
{
    bool thrown = false;
    try { parseFrames("1|a|3|4,"); }
    catch (const std::runtime_error&) { thrown = true; }
    assert(thrown);
}

static void frames_real_replay()
{
    BinaryReader reader(loadFile("replay.osr"));
    ReplayHeader h = readReplayHeader(reader);
    std::vector<Frame> f = parseFrames(LZMAdecompression(h.compressedData));

    assert(f.size() == 23912);
    assert(f[0].time == 0);
    assert(f[0].x == 256.f);
    assert(f[0].y == -500.f);
    assert(f.back().time == 319005);
}

void run_frame_parser_tests()
{
    frames_manual();
    frames_empty();
    frames_no_trailing_comma();
    frames_missing_field();
    frames_not_a_number();
    frames_real_replay();
}