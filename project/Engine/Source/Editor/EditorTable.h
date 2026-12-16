#pragma once

namespace FS::EditorTable
{

/// 表の見た目をそろえる
inline constexpr ImGuiTableFlags kFlags =
    ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_BordersOuter |
    ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_PadOuterX;

/// sampleTextが入り、左右に少し余白が残る列の幅
inline float NumberColumnWidth(const char* sampleText)
{
    return ImGui::CalcTextSize(sampleText).x + ImGui::GetStyle().ItemSpacing.x * 2.0f;
}

/// 数は桁がそろうように右に寄せる
inline void TextRight(const char* text)
{
    const float textWidth = ImGui::CalcTextSize(text).x;
    const float availableWidth = ImGui::GetContentRegionAvail().x;
    if (availableWidth > textWidth)
    {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + availableWidth - textWidth);
    }
    ImGui::TextUnformatted(text);
}

/// セルの幅に対してratioの長さの帯を敷き、その上にtextを右に寄せて書く
inline void RatioCell(float ratio, const char* text, const ImVec4& barColor)
{
    const ImVec2 cellMin = ImGui::GetCursorScreenPos();
    const float barWidth = ImGui::GetContentRegionAvail().x * std::clamp(ratio, 0.0f, 1.0f);
    if (barWidth > 0.0f)
    {
        const ImVec2 barMax(cellMin.x + barWidth, cellMin.y + ImGui::GetTextLineHeight());
        ImGui::GetWindowDrawList()->AddRectFilled(cellMin, barMax, ImGui::GetColorU32(barColor));
    }
    TextRight(text);
}

/// 帯のふだんの色で、エディターの色に合わせてPlotHistogramを使う
inline ImVec4 BarColor()
{
    return ImGui::GetStyleColorVec4(ImGuiCol_PlotHistogram);
}

/// 上限が近いときの帯の色で、目立ちすぎない赤茶
inline constexpr ImVec4 kWarningBarColor = { 0.55f, 0.22f, 0.18f, 0.90f };

}
