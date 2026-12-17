#include "src/GUI/components/BeatmapInfo/BeatmapInfo.h"
#include "src/GUI/Theme/Theme.h"

#include <imgui.h>

#include <cstdio>
#include <string>

namespace gui {

    namespace {

        void statRow(const char* label, const char* value)
        {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextDisabled("%s", label);
            ImGui::TableSetColumnIndex(1);
            ImGui::Text("%s", value);
        }

    } // namespace

    void renderBeatmapInfo(const MapLookup& lookup)
    {
        if (lookup.state() == MapState::Idle) {
            return;
        }

        ImGui::BeginChild("BeatmapInfoCard", ImVec2(-1.0f, 0.0f),
                          ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY);

        if (BoldFont != nullptr) ImGui::PushFont(BoldFont);
        ImGui::TextColored(colors::Accent, "Beatmap");
        if (BoldFont != nullptr) ImGui::PopFont();

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        switch (lookup.state()) {
        case MapState::Searching: {
            const size_t total = lookup.total();
            const size_t done = lookup.done();
            const float fraction = total > 0 ? static_cast<float>(done) / static_cast<float>(total) : 0.0f;
            ImGui::TextDisabled("Searching the Songs folder...");
            char overlay[48];
            std::snprintf(overlay, sizeof(overlay), "%zu / %zu", done, total);
            ImGui::ProgressBar(fraction, ImVec2(-1.0f, 0.0f), overlay);
            break;
        }

        case MapState::NoFolder:
            ImGui::TextColored(colors::Error, "osu! folder is not set.");
            ImGui::TextDisabled("Settings > General > osu! folder");
            break;

        case MapState::NotFound:
            ImGui::TextColored(colors::Error, "Beatmap not found in Songs.");
            ImGui::TextDisabled("Download this map in osu! first, then drop the replay again.");
            break;

        case MapState::Error:
            ImGui::TextColored(colors::Error, "Could not read the beatmap:");
            ImGui::TextWrapped("%s", lookup.error().c_str());
            break;

        case MapState::Found: {
            const Beatmap& b = *lookup.beatmap();

            const std::string title = b.artist + " - " + b.title;
            ImGui::TextWrapped("%s", title.c_str());
            ImGui::TextDisabled("[%s]  mapped by %s", b.version.c_str(), b.creator.c_str());
            ImGui::Spacing();

            if (ImGui::BeginTable("BeatmapStatsTable", 2, ImGuiTableFlags_SizingStretchProp)) {
                ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthFixed, 105.0f);
                ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);

                char buf[96];
                std::snprintf(buf, sizeof(buf), "CS %.1f   AR %.1f   OD %.1f   HP %.1f",
                              b.cs, b.ar, b.od, b.hp);
                statRow("Difficulty", buf);

                std::snprintf(buf, sizeof(buf), "%zu", b.hitObjects.size());
                statRow("Objects", buf);

                std::snprintf(buf, sizeof(buf), "%zu", b.timingPoints.size());
                statRow("Timing points", buf);

                statRow("Video", b.videoFile.empty() ? "No" : "Yes");

                ImGui::EndTable();
            }
            break;
        }

        case MapState::Idle:
            break;
        }

        ImGui::EndChild();
    }

} // namespace gui
