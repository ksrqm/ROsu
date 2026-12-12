#include "src/GUI/components/SettingsSummary/SettingsSummary.h"
#include "src/GUI/Theme/Theme.h"

#include <imgui.h>
#include <string>
#include <string_view>

namespace gui {

    namespace {

        void row(const char* label, const std::string& value)
        {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextDisabled("%s", label);
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(value.c_str());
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
        ImGui::Separator();
        ImGui::Spacing();

        if (ImGui::BeginTable("SettingsSummaryTable", 2, ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthFixed, 105.0f);
            ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);

            // TODO: wypelnij wiersze (patrz nizej)

            ImGui::EndTable();
        }

        ImGui::Spacing();
        if (ImGui::Button("Settings...", ImVec2(-1.0f, 0.0f))) {
            openClicked = true;
        }

        ImGui::EndChild();
        return openClicked;
    }

}