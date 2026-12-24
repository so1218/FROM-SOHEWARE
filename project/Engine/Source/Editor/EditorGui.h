#pragma once

namespace FS
{

/// ImGuiの見出しなどの代わりで、インスペクターを絞り込んでいる間は見出しを外して合う項目だけを並べる
namespace EditorGui
{

inline constexpr ImVec4 kUnsavedColor = { 1.0f, 0.90f, 0.30f, 1.0f };
inline constexpr ImVec4 kSelectionColor = { 1.0f, 0.82f, 0.35f, 1.0f };
inline constexpr ImVec4 kWarningColor = { 0.95f, 0.55f, 0.35f, 1.0f };
inline constexpr ImVec4 kDangerButtonColor = { 0.45f, 0.14f, 0.12f, 1.0f };
/// 選んだ行の紺と見分けるため、見出しの帯は彩度を落とした暗い紺にする
inline constexpr ImVec4 kSectionHeaderColor = { 0.040f, 0.050f, 0.080f, 1.0f };

/// CollapsingHeaderの代わり
bool Section(const char* label, ImGuiTreeNodeFlags flags = 0);
bool Section(const std::string& label, ImGuiTreeNodeFlags flags = 0);

/// TreeNodeExの代わりで、trueを返したらTreePopを呼ぶ
bool TreeNode(const char* label, ImGuiTreeNodeFlags flags = 0);
bool TreeNode(const std::string& label, ImGuiTreeNodeFlags flags = 0);
void TreePop();

/// SeparatorTextの代わり
void SubHeading(const char* label);

/// TextDisabledの代わりで、幅に合わせて折り返す
void Note(const char* text);

/// Escで入力を消し、入力が変わったフレームだけtrueを返す
bool SearchInput(const char* id, const char* hint, char* buffer, size_t bufferSize, float width);

bool DangerButton(const char* label, const ImVec2& size = ImVec2(0.0f, 0.0f));

std::string WithIcon(const char* icon, const std::string& text);

}

/// Material Iconsの文字で、後ろに英数字を続けると16進数のエスケープが伸びるのでWithIconでつなぐ
namespace EditorIcon
{
inline constexpr const char* kSearch = "\xEE\xA2\xB6";
inline constexpr const char* kPause = "\xEE\x80\xB4";
inline constexpr const char* kPlay = "\xEE\x80\xB7";
inline constexpr const char* kDot = "\xEE\x81\xA1";
}

}
