#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// MD5 (RFC 1321). Returns 32 lowercase hex characters - the same format osu! uses
// for beatmap hashes in .osr files.
std::string md5Hex(const uint8_t* data, size_t size);
std::string md5Hex(const std::vector<uint8_t>& data);
std::string md5Hex(const std::string& text);
