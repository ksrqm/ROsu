#pragma once
#include <cstdint>
#include <string>
#include <vector>

std::string LZMAdecompression(const std::vector<uint8_t>& compressedData);