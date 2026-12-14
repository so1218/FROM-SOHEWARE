#pragma once

namespace FS
{

/// 「環境設定」ウィンドウにlabelのタブを開き、開いたときだけtrueを返す
/// trueのときだけEndEnvironmentTabを呼ぶ
inline bool BeginEnvironmentTab(const char* label)
{
    if (ImGui::Begin("環境設定") && ImGui::BeginTabBar("EnvironmentTabs"))
    {
        if (ImGui::BeginTabItem(label))
        {
            return true;
        }
        ImGui::EndTabBar();
    }
    ImGui::End();
    return false;
}

inline void EndEnvironmentTab()
{
    ImGui::EndTabItem();
    ImGui::EndTabBar();
    ImGui::End();
}

}
