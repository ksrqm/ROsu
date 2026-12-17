#include "src/core/Hash/Md5.h"

#include <cstring>

namespace {

    // K[i] = floor(2^32 * abs(sin(i + 1)))
    constexpr uint32_t K[64] = {
        0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee,
        0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
        0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be,
        0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
        0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa,
        0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
        0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed,
        0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
        0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c,
        0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
        0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05,
        0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
        0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039,
        0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
        0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1,
        0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391
    };

    // per-round left-rotation amounts
    constexpr int S[64] = {
        7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
        5,  9, 14, 20, 5,  9, 14, 20, 5,  9, 14, 20, 5,  9, 14, 20,
        4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
        6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21
    };

    uint32_t rotl(uint32_t x, int c)
    {
        return (x << c) | (x >> (32 - c));
    }

    struct State {
        uint32_t a = 0x67452301;
        uint32_t b = 0xefcdab89;
        uint32_t c = 0x98badcfe;
        uint32_t d = 0x10325476;
    };

    // processes exactly one 64-byte block
    void processBlock(State& st, const uint8_t* block)
    {
        // 16 little-endian 32-bit words
        uint32_t m[16];
        for (int i = 0; i < 16; ++i) {
            m[i] = static_cast<uint32_t>(block[i * 4])
                 | (static_cast<uint32_t>(block[i * 4 + 1]) << 8)
                 | (static_cast<uint32_t>(block[i * 4 + 2]) << 16)
                 | (static_cast<uint32_t>(block[i * 4 + 3]) << 24);
        }

        uint32_t a = st.a, b = st.b, c = st.c, d = st.d;

        for (int i = 0; i < 64; ++i) {
            uint32_t f;
            int g;
            if (i < 16) {
                f = (b & c) | (~b & d);
                g = i;
            }
            else if (i < 32) {
                f = (d & b) | (~d & c);
                g = (5 * i + 1) % 16;
            }
            else if (i < 48) {
                f = b ^ c ^ d;
                g = (3 * i + 5) % 16;
            }
            else {
                f = c ^ (b | ~d);
                g = (7 * i) % 16;
            }

            f = f + a + K[i] + m[g];
            a = d;
            d = c;
            c = b;
            b = b + rotl(f, S[i]);
        }

        st.a += a;
        st.b += b;
        st.c += c;
        st.d += d;
    }

} // namespace

std::string md5Hex(const uint8_t* data, size_t size)
{
    State st;

    // 1) all complete 64-byte blocks straight from the input
    size_t offset = 0;
    while (size - offset >= 64) {
        processBlock(st, data + offset);
        offset += 64;
    }

    // 2) the tail + padding: 0x80, zeros, then the length in bits (64-bit little-endian)
    uint8_t tail[128] = {};
    const size_t rest = size - offset;
    if (rest > 0) {
        std::memcpy(tail, data + offset, rest);
    }
    tail[rest] = 0x80;

    const size_t tailLen = (rest < 56) ? 64 : 128;
    const uint64_t bitLen = static_cast<uint64_t>(size) * 8;
    for (int i = 0; i < 8; ++i) {
        tail[tailLen - 8 + i] = static_cast<uint8_t>(bitLen >> (8 * i));
    }

    processBlock(st, tail);
    if (tailLen == 128) {
        processBlock(st, tail + 64);
    }

    // 3) digest = a, b, c, d as little-endian bytes -> hex
    static const char* hex = "0123456789abcdef";
    std::string out;
    out.reserve(32);
    for (uint32_t word : { st.a, st.b, st.c, st.d }) {
        for (int i = 0; i < 4; ++i) {
            const uint8_t byte = static_cast<uint8_t>(word >> (8 * i));
            out.push_back(hex[byte >> 4]);
            out.push_back(hex[byte & 0x0F]);
        }
    }
    return out;
}

std::string md5Hex(const std::vector<uint8_t>& data)
{
    return md5Hex(data.data(), data.size());
}

std::string md5Hex(const std::string& text)
{
    return md5Hex(reinterpret_cast<const uint8_t*>(text.data()), text.size());
}
