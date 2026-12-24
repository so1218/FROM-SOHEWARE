#include "pch.h"
#include "EditorGui.h"
#include "Inspector.h"

namespace FS::EditorGui
{

namespace
{

// 絞り込んでいる間は木を開かずにIDだけを積むので、TreePopで木を閉じるかIDを外すかを分ける
std::vector<bool> isRealTreeNodeStack;

}

bool Section(const char* label, ImGuiTreeNodeFlags flags)
{
#ifdef ENABLE_IMGUI
    if (Inspector::IsFiltering())
    {
        return true;
    }
    ImGui::PushStyleColor(ImGuiCol_Header, kSectionHeaderColor);
    const bool isOpen = ImGui::CollapsingHeader(label, flags);
    ImGui::PopStyleColor();
    return isOpen;
#else
    (void)label;
    (void)flags;
    return false;
#endif
}

bool Section(const std::string& label, ImGuiTreeNodeFlags flags)
{
    return Section(label.c_str(), flags);
}

bool TreeNode(const char* label, ImGuiTreeNodeFlags flags)
{
#ifdef ENABLE_IMGUI
    if (Inspector::IsFiltering())
    {
        // 木を開いたときと同じく、中の項目のIDが見出しごとに分かれるようにする
        ImGui::PushID(label);
        isRealTreeNodeStack.push_back(false);
        return true;
    }
    const bool isFramed = (flags & ImGuiTreeNodeFlags_Framed) != 0;
    if (isFramed)
    {
        ImGui::PushStyleColor(ImGuiCol_Header, kSectionHeaderColor);
    }
    const bool isOpen = ImGui::TreeNodeEx(label, flags);
    if (isFramed)
    {
        ImGui::PopStyleColor();
    }
    if (!isOpen)
    {
        return false;
    }
    isRealTreeNodeStack.push_back(true);
    return true;
#else
    (void)label;
    (void)flags;
    return false;
#endif
}

bool TreeNode(const std::string& label, ImGuiTreeNodeFlags flags)
{
    return TreeNode(label.c_str(), flags);
}

void TreePop()
{
#ifdef ENABLE_IMGUI
    if (isRealTreeNodeStack.empty())
    {
        ImGui::TreePop();
        return;
    }

    const bool isReal = isRealTreeNodeStack.back();
    isRealTreeNodeStack.pop_back();
    if (isReal)
    {
        ImGui::TreePop();
    }
    else
    {
        ImGui::PopID();
    }
#endif
}

void SubHeading(const char* label)
{
#ifdef ENABLE_IMGUI
    if (Inspector::IsFiltering())
    {
        return;
    }
    ImGui::SeparatorText(label);
#else
    (void)label;
#endif
}

void Note(const char* text)
{
#ifdef ENABLE_IMGUI
    if (Inspector::IsFiltering())
    {
        return;
    }
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
#else
    (void)text;
#endif
}

bool SearchInput(const char* id, const char* hint, char* buffer, size_t bufferSize, float width)
{
#ifdef ENABLE_IMGUI
    ImGui::SetNextItemWidth(width);
    const std::string hintText = WithIcon(EditorIcon::kSearch, hint);
    return ImGui::InputTextWithHint(id, hintText.c_str(), buffer, bufferSize, ImGuiInputTextFlags_EscapeClearsAll);
#else
    (void)id;
    (void)hint;
    (void)buffer;
    (void)bufferSize;
    (void)width;
    return false;
#endif
}

bool DangerButton(const char* label, const ImVec2& size)
{
#ifdef ENABLE_IMGUI
    const ImVec4 hoveredColor = { kDangerButtonColor.x * 1.35f, kDangerButtonColor.y * 1.35f, kDangerButtonColor.z * 1.35f, 1.0f };
    const ImVec4 activeColor = { kDangerButtonColor.x * 1.6f, kDangerButtonColor.y * 1.6f, kDangerButtonColor.z * 1.6f, 1.0f };
    ImGui::PushStyleColor(ImGuiCol_Button, kDangerButtonColor);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hoveredColor);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, activeColor);
    const bool isPressed = ImGui::Button(label, size);
    ImGui::PopStyleColor(3);
    return isPressed;
#else
    (void)label;
    (void)size;
    return false;
#endif
}

std::string WithIcon(const char* icon, const std::string& text)
{
    return std::string(icon) + " " + text;
}

}
