#include "src/GUI/components/SettingsWindow/SettingsWindow.h"

#include <imgui.h>

namespace gui {

    bool renderSettingsWindow(RenderSettings& s, bool& open)
    {
        bool changed = false;

        ImGui::SetNextWindowSize(ImVec2(520.0f, 480.0f), ImGuiCond_FirstUseEver);
        if (ImGui::Begin("Render settings", &open)) {

            if (ImGui::BeginTabBar("settings_tabs")) {

                if (ImGui::BeginTabItem("Looks")) {
                    changed |= ImGui::SliderFloat("Cursor size", &s.cursor_size, 0.1f, 2.0f, "%.2fx");

                    float dim = s.background_dim * 100.0f;
                    if (ImGui::SliderFloat("Background dim", &dim, 0.0f, 100.0f, "%.0f%%")) {
                        s.background_dim = dim / 100.0f;
                        changed = true;
                    }

                    ImGui::EndTabItem();
                }

                ImGui::EndTabBar();
            }
        }
        ImGui::End();   // zawsze, nawet gdy Begin zwrocil false

        if (changed) {
            s = sanitized(s);
        }
        return changed;
    }

}