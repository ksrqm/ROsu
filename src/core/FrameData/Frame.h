#pragma once
#include <cstdint>

struct Frame
{
    int32_t time = 0;   // czas bezwzgledny w ms
    float   x = 0.f;
    float   y = 0.f;
    uint8_t keys = 0;   // maska bitowa
};