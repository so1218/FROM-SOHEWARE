#include "pch.h"
#include "Logger.h"
#include "EditorWindowName.h"
#include "StringUtils.h"
#include <strsafe.h>
#include <DbgHelp.h>

#pragma comment(lib, "Dbghelp.lib")

namespace FS
{

void Logger::Initialize()
{
    // 落ちたときにダンプを書く
    SetUnhandledExceptionFilter(Logger::ExportDump);

    try {
        std::filesystem::create_directory("logs");
    }
    catch (const std::filesystem::filesystem_error& e)
    {
        // まだファイルを開いていないので、ファイルには残らない
        LOG_ERROR("logs フォルダを作れなかったので、ログをファイルに残さない: {}", e.what());
    }

    // 起動するたびに別のファイルにする
    SYSTEMTIME localTime;
    GetLocalTime(&localTime);
    const std::string dateString = std::format("logs/{:04}{:02}{:02}_{:02}{:02}{:02}.log",
        localTime.wYear, localTime.wMonth, localTime.wDay, localTime.wHour, localTime.wMinute, localTime.wSecond);

    logStream_.open(dateString);

    if (!logStream_.is_open())
    {
        LOG_ERROR("ログのファイルを開けなかったので、ログをファイルに残さない: {}", dateString);
    }
}

void Logger::Write(LogLevel level, std::string_view fileName, uint32_t line, std::string message)
{
    // ダンプのファイル名と同じく、PC の時刻で書く
    SYSTEMTIME localTime;
    GetLocalTime(&localTime);
    const std::string logMessage = std::format("[{:04}-{:02}-{:02} {:02}:{:02}:{:02}.{:03}] [{}] [{}:{}] {}",
        localTime.wYear, localTime.wMonth, localTime.wDay,
        localTime.wHour, localTime.wMinute, localTime.wSecond, localTime.wMilliseconds,
        LevelToString(level), fileName, line, message);

    // OutputDebugStringA は Shift-JIS として読むので、UTF-8 の日本語が化ける
    OutputDebugStringW(StringUtils::ConvertString(logMessage + "\n").c_str());

    const float seconds = std::chrono::duration<float>(std::chrono::steady_clock::now() - startTime_).count();

    std::lock_guard<std::mutex> lock(mutex_);
    if (logStream_.is_open())
    {
        logStream_ << logMessage << std::endl;
    }
    history_.push_back({ level, seconds, std::format("{}:{}", fileName, line), std::move(message) });
    if (history_.size() > kMaxHistoryCount)
    {
        history_.pop_front();
    }
}

void Logger::DrawGui(bool* isOpen)
{
    if (!isOpen || !*isOpen) return;

    if (!ImGui::Begin(EditorWindowName::kLog, isOpen))
    {
        ImGui::End();
        return;
    }

    std::lock_guard<std::mutex> lock(mutex_);

    std::array<int, 3> levelCounts{};
    for (const HistoryEntry& entry : history_)
    {
        ++levelCounts[static_cast<size_t>(entry.level)];
    }

    constexpr const char* kLevelNames[] = { "情報", "警告", "エラー" };
    const ImVec4 levelColors[] = { ImVec4(0.85f, 0.85f, 0.85f, 1.0f), ImVec4(1.0f, 0.8f, 0.3f, 1.0f), ImVec4(1.0f, 0.45f, 0.4f, 1.0f) };
    for (size_t levelIndex = 0; levelIndex < isLevelShown_.size(); ++levelIndex)
    {
        if (levelIndex > 0) ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Text, levelColors[levelIndex]);
        const std::string label = std::format("{} ({})", kLevelNames[levelIndex], levelCounts[levelIndex]);
        ImGui::Checkbox(label.c_str(), &isLevelShown_[levelIndex]);
        ImGui::PopStyleColor();
    }
    ImGui::SameLine();
    if (ImGui::Button("クリア"))
    {
        history_.clear();
    }
    ImGui::SameLine();
    ImGui::Checkbox("自動で下へ", &isAutoScroll_);

    filter_.Draw("絞り込み (- で除外)", ImGui::GetFontSize() * 16.0f);
    ImGui::Separator();

    // 絞り込んだ行だけを並べ、見えている行だけを描く
    std::vector<size_t> shownIndices;
    shownIndices.reserve(history_.size());
    for (size_t entryIndex = 0; entryIndex < history_.size(); ++entryIndex)
    {
        const HistoryEntry& entry = history_[entryIndex];
        if (!isLevelShown_[static_cast<size_t>(entry.level)]) continue;
        if (!filter_.PassFilter(entry.message.c_str()) && !filter_.PassFilter(entry.place.c_str())) continue;
        shownIndices.push_back(entryIndex);
    }

    ImGui::BeginChild("LogLines", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar);
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(shownIndices.size()));
    while (clipper.Step())
    {
        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
        {
            const HistoryEntry& entry = history_[shownIndices[static_cast<size_t>(row)]];
            ImGui::PushID(row);
            ImGui::TextDisabled("%8.2f", entry.seconds);
            ImGui::SameLine();
            ImGui::TextColored(levelColors[static_cast<size_t>(entry.level)], "%s", entry.message.c_str());
            // 右クリックで 1 行をコピーする
            if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
            {
                ImGui::SetClipboardText(std::format("{} ({})", entry.message, entry.place).c_str());
            }
            ImGui::SameLine();
            ImGui::TextDisabled("%s", entry.place.c_str());
            ImGui::PopID();
        }
    }
    clipper.End();

    if (isAutoScroll_ && ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
    {
        ImGui::SetScrollHereY(1.0f);
    }
    ImGui::EndChild();

    ImGui::End();
}

std::string Logger::LevelToString(LogLevel level)
{
    switch (level) 
    {
    case LogLevel::Info:    return "INFO";
    case LogLevel::Warning: return "WARN";
    case LogLevel::Error:   return "ERROR";
    default:                return "UNKNOWN";
    }
}

LONG WINAPI Logger::ExportDump(EXCEPTION_POINTERS* exception)
{
    SYSTEMTIME time;
    GetLocalTime(&time);

    wchar_t filePath[MAX_PATH] = { 0 };
    CreateDirectory(L"./Dumps", nullptr);

    StringCchPrintfW(filePath, MAX_PATH,
        L"./Dumps/%04d%02d%02d-%02d%02d.dmp",
        time.wYear, time.wMonth, time.wDay,
        time.wHour, time.wMinute);

    HANDLE dumpFileHandle = CreateFile(
        filePath,
        GENERIC_WRITE,
        0,
        nullptr,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );

    if (dumpFileHandle == INVALID_HANDLE_VALUE)
    {
        OutputDebugStringA("Failed to create dump file.\n");
        return EXCEPTION_EXECUTE_HANDLER;
    }

    MINIDUMP_EXCEPTION_INFORMATION dumpInfo = {};
    dumpInfo.ThreadId = GetCurrentThreadId();
    dumpInfo.ExceptionPointers = exception;
    dumpInfo.ClientPointers = TRUE;

    MiniDumpWriteDump(
        GetCurrentProcess(),
        GetCurrentProcessId(),
        dumpFileHandle,
        MiniDumpNormal,
        &dumpInfo,
        nullptr,
        nullptr
    );

    return EXCEPTION_EXECUTE_HANDLER;
}

}