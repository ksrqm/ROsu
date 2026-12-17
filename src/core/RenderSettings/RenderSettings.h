#pragma once

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <string_view>

enum class VideoEncoder : std::uint8_t {
    X264,
    X265,
    NvencH264,
    NvencHevc,
    QsvH264,
    AmfH264,
};

[[nodiscard]] constexpr std::string_view to_ffmpeg_encoder(VideoEncoder encoder) noexcept {
    switch (encoder) {
    case VideoEncoder::X264:      return "libx264";
    case VideoEncoder::X265:      return "libx265";
    case VideoEncoder::NvencH264: return "h264_nvenc";
    case VideoEncoder::NvencHevc: return "hevc_nvenc";
    case VideoEncoder::QsvH264:   return "h264_qsv";
    case VideoEncoder::AmfH264:   return "h264_amf";
    }
    return "libx264";
}

[[nodiscard]] constexpr VideoEncoder video_encoder_from_string(std::string_view value) noexcept {
    if (value == "libx264" || value == "x264") return VideoEncoder::X264;
    if (value == "libx265" || value == "x265") return VideoEncoder::X265;
    if (value == "h264_nvenc")                 return VideoEncoder::NvencH264;
    if (value == "hevc_nvenc")                 return VideoEncoder::NvencHevc;
    if (value == "h264_qsv")                   return VideoEncoder::QsvH264;
    if (value == "h264_amf")                   return VideoEncoder::AmfH264;
    return VideoEncoder::X264;
}

[[nodiscard]] constexpr std::string_view to_display_name(VideoEncoder encoder) noexcept {
    switch (encoder) {
    case VideoEncoder::X264:      return "x264";
    case VideoEncoder::X265:      return "x265";
    case VideoEncoder::NvencH264: return "NVENC H.264";
    case VideoEncoder::NvencHevc: return "NVENC HEVC";
    case VideoEncoder::QsvH264:   return "QSV H.264";
    case VideoEncoder::AmfH264:   return "AMF H.264";
    }
    return "x264";
}

enum class MapMedia : std::uint8_t {
    None,
    Storyboard,
    Video,
};

[[nodiscard]] constexpr std::string_view to_string(MapMedia m) noexcept {
    switch (m) {
    case MapMedia::None:       return "none";
    case MapMedia::Storyboard: return "storyboard";
    case MapMedia::Video:      return "video";
    }
    return "storyboard";
}

[[nodiscard]] constexpr MapMedia map_media_from_string(std::string_view v) noexcept {
    if (v == "none")  return MapMedia::None;
    if (v == "video") return MapMedia::Video;
    return MapMedia::Storyboard;
}

struct RenderSettings {
    // General
    std::filesystem::path osu_folder{};   // osu!stable install folder (contains Songs, Skins, ...)

    // Looks
    float cursor_size = 1.0f;
    float background_dim = 0.70f;
    std::filesystem::path skins_directory{};
    std::filesystem::path skin_path{};
    MapMedia map_media = MapMedia::Storyboard;

    // Motion blur
    bool motionblur_cursor = true;
    float motionblur_cursor_strength = 0.50f;
    bool motionblur_approachcircle = true;
    float motionblur_approachcircle_strength = 0.50f;

    // Volume
    float master_volume = 0.80f;
    float music_volume = 0.80f;
    float hitsound_volume = 0.80f;

    // Export
    VideoEncoder encoder = VideoEncoder::X264;
    int width = 1920;
    int height = 1080;
    int fps = 60;
    int crf = 18;
    std::filesystem::path output_path{};

    [[nodiscard]] constexpr float effective_music_volume() const noexcept {
        return master_volume * music_volume;
    }

    [[nodiscard]] constexpr float effective_hitsound_volume() const noexcept {
        return master_volume * hitsound_volume;
    }

    bool operator==(const RenderSettings&) const = default;
};

inline RenderSettings sanitized(RenderSettings s) {
    s.cursor_size = std::clamp(s.cursor_size, 0.1f, 2.0f);
    s.background_dim = std::clamp(s.background_dim, 0.0f, 1.0f);
    s.motionblur_cursor_strength = std::clamp(s.motionblur_cursor_strength, 0.0f, 1.0f);
    s.motionblur_approachcircle_strength = std::clamp(s.motionblur_approachcircle_strength, 0.0f, 1.0f);

    s.master_volume = std::clamp(s.master_volume, 0.0f, 1.0f);
    s.music_volume = std::clamp(s.music_volume, 0.0f, 1.0f);
    s.hitsound_volume = std::clamp(s.hitsound_volume, 0.0f, 1.0f);

    s.width = (std::clamp(s.width, 320, 7680) / 2) * 2;
    s.height = (std::clamp(s.height, 240, 4320) / 2) * 2;
    s.fps = std::clamp(s.fps, 1, 1000);
    s.crf = std::clamp(s.crf, 0, 51);

    switch (s.encoder) {
    case VideoEncoder::X264:
    case VideoEncoder::X265:
    case VideoEncoder::NvencH264:
    case VideoEncoder::NvencHevc:
    case VideoEncoder::QsvH264:
    case VideoEncoder::AmfH264:
        break;
    default:
        s.encoder = VideoEncoder::X264;
        break;
    }

    return s;
}