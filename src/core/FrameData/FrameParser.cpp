#include "src/core/FrameData/FrameParser.h"

#include <vector>
#include <string>
#include <charconv>
#include <stdexcept>
#include <string_view>
#include <optional>

namespace {

	template <typename T>
	T parseNumber(std::string_view sv)
	{
		T value{};
		const char* begin = sv.data();
		const char* end = sv.data() + sv.size();

		auto [ptr, ec] = std::from_chars(begin, end, value);
		if (ec != std::errc() || ptr != end) {
			throw std::runtime_error("Corrupted frame value");
		}
		return value;
	}

	std::optional<Frame> parseToken(std::string_view token, int64_t& currentTime)
	{
		// find 3 separators '|'
		const size_t p1 = token.find('|');
		const size_t p2 = token.find('|', p1 + 1);
		const size_t p3 = token.find('|', p2 + 1);

		if (p1 == std::string_view::npos || p2 == std::string_view::npos || p3 == std::string_view::npos) {
			throw std::runtime_error("Invalid frame format");
		}

		// cut to 4 fragments
		const std::string_view wStr = token.substr(0, p1);
		const std::string_view xStr = token.substr(p1 + 1, p2 - p1 - 1);
		const std::string_view yStr = token.substr(p2 + 1, p3 - p2 - 1);
		const std::string_view zStr = token.substr(p3 + 1);

		// time to number and cut out speacial frame
		const int32_t deltaMs = parseNumber<int32_t>(wStr);
		if (deltaMs == -12345) {
			return std::nullopt;
		}

		// absolute time and structure frame
		currentTime += deltaMs;

		Frame frame;
		frame.time = static_cast<int32_t>(currentTime);
		frame.x = parseNumber<float>(xStr);
		frame.y = parseNumber<float>(yStr);
		frame.keys = static_cast<uint8_t>(parseNumber<uint32_t>(zStr));

		return frame;
	}

} // namespace


std::vector<Frame> parseFrames(const std::string& text)
{
	std::string_view view(text);
	int64_t currentTime = 0;
	size_t start = 0;

	std::vector<Frame> frames;
	if (text.empty()) {
		return {};
	}

	frames.reserve(text.size() / 22);
	

	while (start < view.size())
	{
		size_t commaPos = view.find(',', start);
		std::string_view token = (commaPos == std::string_view::npos)
			? view.substr(start)
			: view.substr(start, commaPos - start);

		if (!token.empty())
		{
			auto frame = parseToken(token, currentTime);
			if (frame) {
				frames.push_back(*frame);
			}
		}

		if (commaPos == std::string_view::npos)
		{
			break;
		}
		start = commaPos + 1;
	}


	return frames;
}