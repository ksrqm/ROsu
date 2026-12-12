#include "src/GUI/components/SettingsSummary/SettingsSummary.h"
#include "src/GUI/Theme/Theme.h"
#include "src/core/PathUtils.h"

#include <imgui.h>

#include <cmath>
#include <format>
#include <string>

namespace gui {

    namespace {

        int pct(float value01)
        {
            return static_cast<int>(std::lround(value01 * 100.0f));
        }

        // Label on the left (muted), value on the right (wraps if long).
        void row(const char* label, const std::string& value, bool muted = false)
        {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextDisabled("%s", label);

            ImGui::TableSetColumnIndex(1);
            if (muted) {
                ImGui::PushStyleColor(ImGuiCol_Text, colors::TextMuted);
            }
            ImGui::TextWrapped("%s", value.c_str());
            if (muted) {
                ImGui::PopStyleColor();
            }
        }

        const char* mediaName(MapMedia m)
        {
            switch (m) {
            case MapMedia::None:       return "None";
            case MapMedia::Storyboard: return "Storyboard";
            case MapMedia::Video:      return "Video";
            }
            return "None";
        }

        std::string blurText(const RenderSettings& s)
        {
            if (!s.motionblur_cursor && !s.motionblur_approachcircle) {
                return "Off";
            }
            const std::string cursor = s.motionblur_cursor
                ? std::format("{}%", pct(s.motionblur_cursor_strength))
                : std::string("off");
            const std::string approach = s.motionblur_approachcircle
                ? std::format("{}%", pct(s.motionblur_approachcircle_strength))
                : std::string("off");
            return "Cursor " + cursor + ", approach circles " + approach;
        }

    } // namespace

    bool renderSettingsSummary(const RenderSettings& s)
    {
        bool openClicked = false;

        ImGuiChildFlags flags = ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY;
        ImGui::BeginChild("SettingsSummaryCard", ImVec2(-1.0f, 0.0f), flags);

        if (BoldFont != nullptr) ImGui::PushFont(BoldFont);
        ImGui::TextColored(colors::Accent, "Render settings");
        if (BoldFont != nullptr) ImGui::PopFont();

        ImGui::Spacing();

        // button first, summary below it
        if (ImGui::Button("Settings...", ImVec2(-1.0f, 0.0f))) {
            openClicked = true;
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        if (ImGui::BeginTable("SettingsSummaryTable", 2, ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthFixed, 105.0f);
            ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);

            row("Skin", s.skin_path.empty() ? std::string("Default")
                : path_to_utf8(s.skin_path.filename()));

            row("Cursor / Dim", std::format("{:.1f}x, dim {}%", s.cursor_size, pct(s.background_dim)));

            row("Map media", mediaName(s.map_media));

            row("Motion blur", blurText(s));

            row("Volume", std::format("Master {}%, music {}%, hitsounds {}%",
                pct(s.master_volume), pct(s.music_volume), pct(s.hitsound_volume)));

            row("Video", std::format("{}, {}x{}, {} fps, CRF {}",
                to_display_name(s.encoder), s.width, s.height, s.fps, s.crf));

            if (s.output_path.empty()) {
                row("Output", "Not set", true);
            }
            else {
                row("Output", path_to_utf8(s.output_path.filename()));
            }

            ImGui::EndTable();
        }

        ImGui::EndChild();
        return openClicked;
    }

}