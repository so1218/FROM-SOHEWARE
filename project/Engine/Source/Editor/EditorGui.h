#pragma once

namespace FS
{

/// エディターの見た目をそろえるための部品
/// インスペクターの中ではImGuiの見出しや木の代わりにこれを使うと、絞り込んでいる間は見出しを外して合う項目だけを並べる
namespace EditorGui
{

/// 保存していない値の項目名と印の色
inline constexpr ImVec4 kUnsavedColor = { 0.90f, 0.72f, 0.38f, 1.0f };
/// Sceneで選んだ物の当たり判定を囲む線の色
inline constexpr ImVec4 kSelectionColor = { 1.0f, 0.82f, 0.35f, 1.0f };
/// 足りないファイルなど、そのままでは動かないことを知らせる文字の色
inline constexpr ImVec4 kWarningColor = { 0.95f, 0.55f, 0.35f, 1.0f };
/// 消すなど取り消しにくい操作のボタンの色
inline constexpr ImVec4 kDangerButtonColor = { 0.45f, 0.14f, 0.12f, 1.0f };

/// CollapsingHeaderの代わり
bool Section(const char* label, ImGuiTreeNodeFlags flags = 0);
bool Section(const std::string& label, ImGuiTreeNodeFlags flags = 0);

/// TreeNodeとTreeNodeExの代わりで、trueを返したらTreePopを呼ぶ
bool TreeNode(const char* label, ImGuiTreeNodeFlags flags = 0);
bool TreeNode(const std::string& label, ImGuiTreeNodeFlags flags = 0);
void TreePop();

/// SeparatorTextの代わりで、見出しの中の小さな区切り
void SubHeading(const char* label);

/// 項目の意味や使い方の短い説明で、薄い色で折り返して出す
void Note(const char* text);

/// 虫めがねと薄い説明を中に出す検索の入力欄で、Escで入力を消す
/// 入力が変わったフレームだけtrueを返す
bool SearchInput(const char* id, const char* hint, char* buffer, size_t bufferSize, float width);

/// 消すなど取り消しにくい操作のボタン
bool DangerButton(const char* label, const ImVec2& size = ImVec2(0.0f, 0.0f));

/// 絵と文字を並べた文字列
std::string WithIcon(const char* icon, const std::string& text);

}

/// アイコンのフォント(Material Icons)の文字
/// 後ろに英数字を続けると16進数のエスケープが伸びるので、文字列はWithIconなどで実行時につなぐ
namespace EditorIcon
{
inline constexpr const char* kSearch = "\xEE\xA2\xB6";
inline constexpr const char* kPause = "\xEE\x80\xB4";
inline constexpr const char* kPlay = "\xEE\x80\xB7";
inline constexpr const char* kDot = "\xEE\x81\xA1";
}

}
