#include "src/core/LZMA/LZMAdecompression.h"
#include "src/core/FileUtils/osrLoader.h"

#include "src/core/ReplayParser.h"

#include <cassert>
#include <stdexcept>
#include <string>

static ReplayHeader loadTestReplay()
{
    // VS odpala program z katalogu projektu, gdzie lezy replay.osr
    BinaryReader reader(loadFile("replay.osr"));
    return readReplayHeader(reader);
}

static void lzma_real_replay()
{
    ReplayHeader h = loadTestReplay();
    std::string data = LZMAdecompression(h.compressedData);
    assert(data.size() == 525428); // wartosc z Pythona
}

static void lzma_empty_input()
{
    assert(LZMAdecompression({}).empty());
}

static void lzma_too_short()
{
    bool thrown = false;
    try { LZMAdecompression({ 0x5d, 0x00 }); }
    catch (const std::runtime_error&) { thrown = true; }
    assert(thrown);
}

static void lzma_truncated()
{
    ReplayHeader h = loadTestReplay();
    h.compressedData.resize(h.compressedData.size() / 2);

    bool thrown = false;
    try { LZMAdecompression(h.compressedData); }
    catch (const std::runtime_error&) { thrown = true; }
    assert(thrown);
}

static void lzma_absurd_size()
{
    ReplayHeader h = loadTestReplay();
    for (int i = 5; i < 13; i++) h.compressedData[i] = 0x7F;

    bool thrown = false;
    try { LZMAdecompression(h.compressedData); }
    catch (const std::runtime_error&) { thrown = true; }
    assert(thrown);
}

void run_lzma_tests()
{
    lzma_real_replay();
    lzma_empty_input();
    lzma_too_short();
    lzma_truncated();
    lzma_absurd_size();
}