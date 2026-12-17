#include "src/GUI/components/SettingsWindow/SettingsWindow.h"

#include "src/GUI/Theme/Theme.h"
#include "src/core/Beatmap/OsuFolder.h"
#include "src/core/PathUtils.h"

#include <imgui.h>
#include <portable-file-dialogs.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <system_error>
#include <vector>

namespace gui {
    namespace {

        bool segmented(const char* id, int& current, std::initializer_list<const char*> labels)
        {
            bool changed = false;
            const int count = static_cast<int>(labels.size());

            ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0.5f, 0.5f));
            if (ImGui::BeginTable(id, count, ImGuiTableFlags_Borders | ImGuiTableFlags_SizingStretchSame)) {
                ImGui::TableNextRow();

                int i = 0;
                for (const char* label : labels) {
                    ImGui::TableSetColumnIndex(i);
                    const bool selected = (i == current);

                    if (selected) {
                        ImVec4 bg = colors::Accent;
                        bg.w = 0.55f;
                        ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg, ImGui::GetColorU32(bg));
                    }

                    ImGui::PushID(i);
                    if (ImGui::Selectable(label, selected, 0, ImVec2(0.0f, 26.0f))) {
                        current = i;
                        changed = true;
                    }
                    ImGui::PopID();
                    ++i;
                }
                ImGui::EndTable();
            }
            ImGui::PopStyleVar();

            return changed;
        }

        bool percentSlider(const char* label, float& value01)
        {
            float pct = value01 * 100.0f;
            if (ImGui::SliderFloat(label, &pct, 0.0f, 100.0f, "%.0f%%")) {
                value01 = pct / 100.0f;
                return true;
            }
            return false;
        }

        void hint(const char* text)
        {
            ImGui::PushStyleColor(ImGuiCol_Text, colors::TextMuted);
            ImGui::TextWrapped("%s", text);
            ImGui::PopStyleColor();
        }

        struct SkinList {
            std::filesystem::path scannedDir;
            std::vector<std::string> names;
        };

        void rescan(SkinList& list, const std::filesystem::path& dir)
        {
            list.scannedDir = dir;
            list.names.clear();

            std::error_code ec;
            if (dir.empty() || !std::filesystem::is_directory(dir, ec)) return;

            for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
                std::error_code dirEc;
                if (it->is_directory(dirEc)) {
                    list.names.push_back(path_to_utf8(it->path().filename()));
                }
            }
            std::sort(list.names.begin(), list.names.end());
        }

        struct Resolution { int w; int h; };
        constexpr Resolution kResolutions[] = { {1280, 720}, {1920, 1080}, {2560, 1440}, {3840, 2160} };
        constexpr int kResolutionCount = 4;

        int resolutionIndex(int w, int h)
        {
            for (int i = 0; i < kResolutionCount; ++i) {
                if (kResolutions[i].w == w && kResolutions[i].h == h) return i;
            }
            return -1;
        }

        constexpr int kFpsPresets[] = { 30, 60, 120, 144, 240 };
        constexpr int kFpsCount = 5;

        int fpsIndex(int fps)
        {
            for (int i = 0; i < kFpsCount; ++i) {
                if (kFpsPresets[i] == fps) return i;
            }
            return -1;
        }

        constexpr VideoEncoder kEncoders[] = {
            VideoEncoder::X264, VideoEncoder::X265, VideoEncoder::NvencH264,
            VideoEncoder::NvencHevc, VideoEncoder::QsvH264, VideoEncoder::AmfH264 };

        bool volumeKnob(const char* id, float& value, float diameter)
        {
            constexpr float kPi = 3.14159265f;
            constexpr float thickness = 9.0f;

            ImGuiIO& io = ImGui::GetIO();
            ImDrawList* dl = ImGui::GetWindowDrawList();

            static ImGuiID editingId = 0;
            static bool justStartedEditing = false;
            static char editBuf[8] = "";

            bool changed = false;

            ImGui::PushID(id);

            const ImVec2 pos = ImGui::GetCursorScreenPos();
            const float radius = diameter * 0.5f;
            const ImVec2 center(pos.x + radius, pos.y + radius);

            ImGui::InvisibleButton("##knob", ImVec2(diameter, diameter));
            const ImGuiID widgetId = ImGui::GetItemID();
            const bool hovered = ImGui::IsItemHovered();
            const bool editing = (editingId == widgetId);
            const ImVec2 cursorAfter = ImGui::GetCursorScreenPos();

            if (hovered && !editing) {
                ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) {
                    ImGui::SetTooltip("Scroll to change (Shift = faster)\nDouble-click to type");
                }
            }

            // scroll
            if (hovered && !editing && io.MouseWheel != 0.0f) {
                const float step = io.KeyShift ? 0.05f : 0.01f;
                value = std::clamp(value + io.MouseWheel * step, 0.0f, 1.0f);
                changed = true;
            }

            // double-click starts typing
            if (hovered && !editing && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                editingId = widgetId;
                justStartedEditing = true;
                std::snprintf(editBuf, sizeof(editBuf), "%d", static_cast<int>(std::lround(value * 100.0f)));
            }

            
            const float arcRadius = radius - thickness * 0.5f;
            const float start = -kPi * 0.5f;                       // 12 o'clock
            const float end = start + 2.0f * kPi * value;          // clockwise

            dl->AddCircle(center, arcRadius, ImGui::GetColorU32(colors::Border), 64, thickness);
            if (value > 0.0f) {
                dl->PathArcTo(center, arcRadius, start, end, 64);
                dl->PathStroke(ImGui::GetColorU32(hovered ? colors::AccentHover : colors::Accent),
                    ImDrawFlags_None, thickness);
            }

            if (editing) {
                const float fieldW = 58.0f;
                ImGui::SetCursorScreenPos(ImVec2(center.x - fieldW * 0.5f,
                    center.y - ImGui::GetFrameHeight() * 0.5f));
                ImGui::SetNextItemWidth(fieldW);
                if (justStartedEditing) {
                    ImGui::SetKeyboardFocusHere();
                    justStartedEditing = false;
                }

                const ImGuiInputTextFlags flags = ImGuiInputTextFlags_CharsDecimal |
                    ImGuiInputTextFlags_AutoSelectAll |
                    ImGuiInputTextFlags_EnterReturnsTrue;
                const bool entered = ImGui::InputText("##edit", editBuf, sizeof(editBuf), flags);
                const bool deactivated = ImGui::IsItemDeactivated();

                if (entered || deactivated) {
                    if (!ImGui::IsKeyPressed(ImGuiKey_Escape) && editBuf[0] != '\0') {
                        const long percent = std::clamp(std::strtol(editBuf, nullptr, 10), 0L, 100L);
                        value = static_cast<float>(percent) / 100.0f;
                        changed = true;
                    }
                    editingId = 0;
                }
                ImGui::SetCursorScreenPos(cursorAfter);
                ImGui::Dummy(ImVec2(0.0f, 0.0f));
            }
            else {
                char text[8];
                std::snprintf(text, sizeof(text), "%d%%", static_cast<int>(std::lround(value * 100.0f)));
                const ImVec2 size = ImGui::CalcTextSize(text);
                dl->AddText(ImVec2(center.x - size.x * 0.5f, center.y - size.y * 0.5f),
                    ImGui::GetColorU32(colors::TextPrimary), text);
            }

            ImGui::PopID();
            return changed;
        }

        bool knobColumn(int column, const char* label, float& value)
        {
            constexpr float diameter = 96.0f;

            ImGui::TableSetColumnIndex(column);
            const float cellW = ImGui::GetContentRegionAvail().x;

            const float labelW = ImGui::CalcTextSize(label).x;
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (std::max)(0.0f, (cellW - labelW) * 0.5f));
            ImGui::TextDisabled("%s", label);

            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (std::max)(0.0f, (cellW - diameter) * 0.5f));
            return volumeKnob(label, value, diameter);
        }

    } // namespace

    bool renderSettingsPage(RenderSettings& s, bool& open)
    {
        bool changed = false;

        // Back + title
        if (ImGui::Button("< Back")) {
            open = false;
        }
        ImGui::SameLine();
        if (BoldFont != nullptr) ImGui::PushFont(BoldFont);
        ImGui::TextColored(colors::Accent, "Render settings");
        if (BoldFont != nullptr) ImGui::PopFont();

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        const float contentW = (std::min)(ImGui::GetContentRegionAvail().x, 640.0f);
        ImGui::SetCursorPosX((ImGui::GetWindowWidth() - contentW) * 0.5f);
        ImGui::BeginChild("SettingsPageContent", ImVec2(contentW, -1.0f));

        if (ImGui::BeginTabBar("settings_tabs")) {

            // GENERAL
            if (ImGui::BeginTabItem("General")) {
                ImGui::Spacing();

                ImGui::TextUnformatted("osu! folder");
                char osuBuf[512];
                std::snprintf(osuBuf, sizeof(osuBuf), "%s", path_to_utf8(s.osu_folder).c_str());
                ImGui::SetNextItemWidth(-190.0f);
                if (ImGui::InputText("##osu_folder", osuBuf, sizeof(osuBuf))) {
                    s.osu_folder = utf8_to_path(osuBuf);
                    changed = true;
                }
                ImGui::SameLine();
                if (ImGui::Button("Browse...##osu_folder")) {
                    const std::string picked =
                        pfd::select_folder("Choose the osu! folder", path_to_utf8(s.osu_folder)).result();
                    if (!picked.empty()) {
                        s.osu_folder = utf8_to_path(picked);
                        changed = true;
                    }
                }
                ImGui::SameLine();
                if (ImGui::Button("Detect")) {
                    const std::filesystem::path detected = detectOsuFolder();
                    if (!detected.empty()) {
                        s.osu_folder = detected;
                        changed = true;
                    }
                }

                // does it contain a Songs folder? (checked only when the path changes)
                static std::filesystem::path checkedFolder;
                static bool hasSongs = false;
                static bool checkedOnce = false;
                if (!checkedOnce || checkedFolder != s.osu_folder) {
                    checkedOnce = true;
                    checkedFolder = s.osu_folder;
                    std::error_code ec;
                    hasSongs = !s.osu_folder.empty() &&
                        std::filesystem::is_directory(songsDirectory(s.osu_folder), ec);
                }

                ImGui::Spacing();
                if (s.osu_folder.empty()) {
                    hint("The folder that contains osu!.exe and the Songs folder "
                         "(usually %LOCALAPPDATA%\\osu!). It is used to find the beatmap of a replay.");
                }
                else if (hasSongs) {
                    ImGui::TextColored(colors::Success, "Songs folder found.");
                }
                else {
                    ImGui::TextColored(colors::Error, "There is no 'Songs' folder in this folder.");
                }

                ImGui::EndTabItem();
            }

            // LOOKS
            if (ImGui::BeginTabItem("Looks")) {

                // SKIN
                static SkinList skins;
                if (skins.scannedDir != s.skins_directory) {
                    rescan(skins, s.skins_directory);
                }

                ImGui::TextUnformatted("Skins folder");
                char dirBuf[512];
                std::snprintf(dirBuf, sizeof(dirBuf), "%s", path_to_utf8(s.skins_directory).c_str());
                ImGui::SetNextItemWidth(-190.0f);
                if (ImGui::InputText("##skins_dir", dirBuf, sizeof(dirBuf))) {
                    s.skins_directory = utf8_to_path(dirBuf);
                    changed = true;
                }
                ImGui::SameLine();
                if (ImGui::Button("Browse...")) {
                    const std::string picked =
                        pfd::select_folder("Choose skins folder", path_to_utf8(s.skins_directory)).result();
                    if (!picked.empty()) {
                        s.skins_directory = utf8_to_path(picked);
                        changed = true;
                    }
                }
                ImGui::SameLine();
                if (ImGui::Button("Refresh")) {
                    rescan(skins, s.skins_directory);
                }

                const std::string currentSkin =
                    s.skin_path.empty() ? std::string("Default") : path_to_utf8(s.skin_path.filename());
                if (ImGui::BeginCombo("Skin", currentSkin.c_str())) {
                    if (ImGui::Selectable("Default", s.skin_path.empty())) {
                        s.skin_path.clear();
                        changed = true;
                    }
                    for (const std::string& name : skins.names) {
                        const std::filesystem::path full = s.skins_directory / utf8_to_path(name);
                        const bool selected = (full == s.skin_path);
                        if (ImGui::Selectable(name.c_str(), selected)) {
                            s.skin_path = full;
                            changed = true;
                        }
                        if (selected) ImGui::SetItemDefaultFocus();
                    }
                    ImGui::EndCombo();
                }
                if (!s.skins_directory.empty() && skins.names.empty()) {
                    ImGui::TextDisabled("No skins found in this folder.");
                }

                ImGui::Spacing();

                // CURSOR SIZE
                changed |= ImGui::SliderFloat("Cursor size", &s.cursor_size, 0.1f, 2.0f, "%.2fx");

                // BACKGROUND DIM
                changed |= percentSlider("Background dim", s.background_dim);

                ImGui::Spacing();

                // STORYBOARD  VIDEO
                ImGui::TextUnformatted("Map media");
                ImGui::SameLine();
                ImGui::TextDisabled("(used only if the beatmap has it)");

                int media = static_cast<int>(s.map_media);
                if (segmented("##map_media", media, { "None", "Storyboard", "Video" })) {
                    s.map_media = static_cast<MapMedia>(media);
                    changed = true;
                }

                ImGui::EndTabItem();
            }

            // MOTION BLUR
            if (ImGui::BeginTabItem("Motion blur")) {
                ImGui::Spacing();

                // CURSOR
                changed |= ImGui::Checkbox("Cursor motion blur", &s.motionblur_cursor);
                ImGui::BeginDisabled(!s.motionblur_cursor);
                changed |= percentSlider("Strength##cursor_blur", s.motionblur_cursor_strength);
                ImGui::EndDisabled();

                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                // APPROACH CIRCLES
                changed |= ImGui::Checkbox("Approach circles motion blur", &s.motionblur_approachcircle);
                ImGui::BeginDisabled(!s.motionblur_approachcircle);
                changed |= percentSlider("Strength##approach_blur", s.motionblur_approachcircle_strength);
                ImGui::EndDisabled();

                ImGui::Spacing();
                hint("Strength is how much of each frame's time the blur covers. "
                    "Higher values look smoother but make rendering slower.");

                ImGui::EndTabItem();
            }

            // VOLUME
            if (ImGui::BeginTabItem("Volume")) {
                ImGui::Spacing();

                if (ImGui::BeginTable("##volume_knobs", 3, ImGuiTableFlags_SizingStretchSame)) {
                    ImGui::TableNextRow();
                    changed |= knobColumn(0, "Master", s.master_volume);
                    changed |= knobColumn(1, "Music", s.music_volume);
                    changed |= knobColumn(2, "Hitsound", s.hitsound_volume);
                    ImGui::EndTable();
                }

                ImGui::Spacing();
                ImGui::TextDisabled("Effective: music %.0f%%, hitsounds %.0f%%",
                    s.effective_music_volume() * 100.0f,
                    s.effective_hitsound_volume() * 100.0f);

                ImGui::EndTabItem();
            }

            // EXPORT
            if (ImGui::BeginTabItem("Export")) {
                ImGui::Spacing();

                // ENCODER
                const std::string currentEncoder(to_display_name(s.encoder));
                if (ImGui::BeginCombo("Encoder", currentEncoder.c_str())) {
                    for (VideoEncoder e : kEncoders) {
                        const bool selected = (e == s.encoder);
                        const std::string name(to_display_name(e));
                        if (ImGui::Selectable(name.c_str(), selected)) {
                            s.encoder = e;
                            changed = true;
                        }
                        if (selected) ImGui::SetItemDefaultFocus();
                    }
                    ImGui::EndCombo();
                }
                hint("NVENC (NVIDIA), QSV (Intel) and AMF (AMD) need a compatible GPU. x264 and x265 run on the CPU.");

                ImGui::Spacing();

                // RESOLUTION
                static bool customResolution = (resolutionIndex(s.width, s.height) < 0);
                int resIdx = customResolution ? kResolutionCount : resolutionIndex(s.width, s.height);

                ImGui::TextUnformatted("Resolution");
                if (segmented("##resolution", resIdx, { "720p", "1080p", "1440p", "4K", "Custom" })) {
                    if (resIdx < kResolutionCount) {
                        s.width = kResolutions[resIdx].w;
                        s.height = kResolutions[resIdx].h;
                        customResolution = false;
                    }
                    else {
                        customResolution = true;
                    }
                    changed = true;
                }

                if (customResolution) {
                    int w = s.width;
                    int h = s.height;
                    ImGui::SetNextItemWidth(140.0f);
                    if (ImGui::InputInt("Width", &w, 0, 0, ImGuiInputTextFlags_EnterReturnsTrue)) {
                        s.width = w;
                        changed = true;
                    }
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(140.0f);
                    if (ImGui::InputInt("Height", &h, 0, 0, ImGuiInputTextFlags_EnterReturnsTrue)) {
                        s.height = h;
                        changed = true;
                    }
                    ImGui::TextDisabled("Press Enter to apply. Values are rounded to even numbers.");
                }

                ImGui::Spacing();

                // FPS
                int fpsIdx = fpsIndex(s.fps);
                ImGui::TextUnformatted("Frame rate");
                if (segmented("##fps", fpsIdx, { "30", "60", "120", "144", "240" })) {
                    s.fps = kFpsPresets[fpsIdx];
                    changed = true;
                }

                ImGui::Spacing();

                // QUALITY (CRF)
                changed |= ImGui::SliderInt("Quality (CRF)", &s.crf, 0, 51);
                hint("Lower = better quality and bigger file. 18 is high quality, 23 is the x264 default, "
                    "28 gives small files. Hardware encoders map this value to their own quality setting.");

                ImGui::Spacing();

                // OUTPUT FILE
                ImGui::TextUnformatted("Output file");
                char outBuf[512];
                std::snprintf(outBuf, sizeof(outBuf), "%s", path_to_utf8(s.output_path).c_str());
                ImGui::SetNextItemWidth(-100.0f);
                if (ImGui::InputTextWithHint("##output_path", "Where to save the video...", outBuf, sizeof(outBuf))) {
                    s.output_path = utf8_to_path(outBuf);
                    changed = true;
                }
                ImGui::SameLine();
                if (ImGui::Button("Browse...##output")) {
                    const std::string picked =
                        pfd::save_file("Save video as", path_to_utf8(s.output_path),
                            { "MP4 video", "*.mp4" }).result();
                    if (!picked.empty()) {
                        std::filesystem::path p = utf8_to_path(picked);
                        if (p.extension() != ".mp4") {
                            p += ".mp4";
                        }
                        s.output_path = p;
                        changed = true;
                    }
                }

                ImGui::EndTabItem();
            }

            ImGui::EndTabBar();
        }

        ImGui::EndChild();

        if (changed) {
            s = sanitized(s);
        }
        return changed;
    }

}