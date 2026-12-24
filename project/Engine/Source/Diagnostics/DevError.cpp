#include "pch.h"
#include "DevError.h"
#include "Logger.h"
#include "StringUtils.h"

namespace FS::DevError
{

namespace
{

struct Entry
{
    std::string message;
    std::string place;
    int count = 0;
};

// 画面に出している一覧
std::vector<Entry> entries;
// 一度ログに出したもので、一覧をクリアしても残す
std::unordered_set<std::string> reportedKeys;
// ScopedContextで積まれた場所
std::vector<std::string> contexts;

std::string MakePlace(const std::source_location& location)
{
    if (!contexts.empty())
    {
        return contexts.back();
    }

    std::string_view path = location.file_name();

    const bool isProjectFile =
        path.find("\\Engine\\") != std::string_view::npos || path.find("/Engine/") != std::string_view::npos ||
        path.find("\\Game\\") != std::string_view::npos || path.find("/Game/") != std::string_view::npos;
    if (!isProjectFile)
    {
        return "行は分からない (std::make_unique などを通して呼んでいる)。上の名前でコードを検索すると見つかる";
    }

    const size_t slash = path.find_last_of("/\\");
    if (slash != std::string_view::npos)
    {
        path = path.substr(slash + 1);
    }
    return std::format("{} の {} 行目", path, location.line());
}

}

void Report(const std::string& message, std::source_location location)
{
    const std::string place = MakePlace(location);
    const std::string key = message + "\n" + place;

    for (Entry& entry : entries)
    {
        if (entry.message == message && entry.place == place)
        {
            ++entry.count;
            return;
        }
    }

    entries.push_back({ message, place, 1 });

    // クリアしたあとにまた起きたものは、一覧に戻すだけにする
    if (!reportedKeys.insert(key).second) return;

    LOG_ERROR("{} (場所: {})", message, place);
}

void Fatal(const std::string& message, std::source_location location)
{
    LOG_ERROR("{} (場所: {})", message, MakePlace(location));
    MessageBoxW(nullptr, StringUtils::ConvertString(message).c_str(), L"エラー", MB_OK | MB_ICONERROR);
    std::exit(EXIT_FAILURE);
}

void FatalIfFailed(HRESULT result, std::string_view functionName, std::source_location location)
{
    if (SUCCEEDED(result)) return;

    Fatal(std::format("{} が失敗した (HRESULT 0x{:08X})\nDebugで動かして、出力ウィンドウのエラーを見る", functionName, static_cast<uint32_t>(result)), location);
}

void DrawGui()
{
#if defined(ENABLE_IMGUI) && defined(ENABLE_DEV_TOOLS)
    if (entries.empty()) return;

    // ほかのウィンドウと見分けられる程度に、タイトルバーだけを暗い赤茶にする
    const ImVec4 titleColor = { 0.36f, 0.12f, 0.10f, 1.0f };
    ImGui::PushStyleColor(ImGuiCol_TitleBg, titleColor);
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, titleColor);
    ImGui::PushStyleColor(ImGuiCol_TitleBgCollapsed, titleColor);

    const std::string title = std::format("開発用のエラー ({} 件)###DevError", entries.size());
    if (ImGui::Begin(title.c_str()))
    {
        if (ImGui::Button("クリア"))
        {
            entries.clear();
        }

        for (const Entry& entry : entries)
        {
            ImGui::Separator();
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted(entry.message.c_str());
            ImGui::Text("場所: %s (%d 回)", entry.place.c_str(), entry.count);
            ImGui::PopTextWrapPos();
        }
    }
    ImGui::End();

    ImGui::PopStyleColor(3);
#endif
}

ScopedContext::ScopedContext(std::string context)
{
    contexts.push_back(std::move(context));
}

ScopedContext::~ScopedContext()
{
    contexts.pop_back();
}

}
