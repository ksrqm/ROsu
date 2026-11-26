#include "src/core/LZMA/LZMAdecompression.h"

#include <stdexcept>
#include <lzma.h>

std::string LZMAdecompression(const std::vector<uint8_t>& compressedData)
{
	std::string decompressedData;

	if (compressedData.size() == 0) {
		return "";
	}

	if (compressedData.size() < 13) {
		throw std::runtime_error("Compressed data corrupted");
	}

	uint64_t startValue = 0;
	for (int i = 0; i < 8; i++) {
		startValue |= static_cast<uint64_t>(compressedData[5 + i]) << (i * 8);
	}

	constexpr uint64_t maxOutputSize = 64ULL * 1024 * 1024;
	constexpr uint64_t memLimit = 128ULL * 1024 * 1024;
	if (startValue == UINT64_MAX || startValue > maxOutputSize) {
		throw std::runtime_error("Invalid uncompressed LZMA size");
	}

	lzma_stream strm = LZMA_STREAM_INIT;
	if (lzma_alone_decoder(&strm, memLimit) != LZMA_OK) {
		throw std::runtime_error("Failed to initialize LZMA decoder");
	}

	struct StreamGuard {
		lzma_stream& s;
		~StreamGuard() { lzma_end(&s); }
	} guard{ strm };


	decompressedData.resize(static_cast<size_t>(startValue));

	strm.next_in = compressedData.data();
	strm.avail_in = compressedData.size();
	strm.next_out = reinterpret_cast<uint8_t*>(decompressedData.data());
	strm.avail_out = decompressedData.size();


	lzma_ret ret = lzma_code(&strm, LZMA_FINISH);
	if (ret != LZMA_STREAM_END && !(ret == LZMA_OK && strm.avail_out == 0)) {
		throw std::runtime_error("LZMA decompression failed");
	}

	return decompressedData;
}