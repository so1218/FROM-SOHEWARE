#include "pch.h"
#include "Logger.h"
#include "StringUtils.h"
#include "EditorGui.h"
#include <strsafe.h>
#include <DbgHelp.h>

#pragma comment(lib, "Dbghelp.lib")

namespace FS
{

namespace
{

// 起動するたびに1つ増えるので、新しいものだけ残す
constexpr size_t kMaxLogFileCount = 20;

// 名前が日時なので、名前の順に並べると古い順になる
void RemoveOldLogFiles()
{
    std::error_code errorCode;
    std::vector<std::filesystem::path> logFiles;
    for (const auto& entry : std::filesystem::directory_iterator("logs", errorCode))
    {
        if (entry.is_regular_file() && entry.path().extension() == ".log")
        {
            logFiles.push_back(entry.path());
        }
    }
    if (errorCode || logFiles.size() < kMaxLogFileCount)
    {
        return;
    }

    std::sort(logFiles.begin(), logFiles.end());
    // これから作る1つを入れて上限になるように消す
    const size_t removeCount = logFiles.size() - (kMaxLogFileCount - 1);
    for (size_t i = 0; i < removeCount; ++i)
    {
        std::filesystem::remove(logFiles[i], errorCode);
    }
}

}

void Logger::Initialize()
{
    // 落ちたときにダンプを書く
    SetUnhandledExceptionFilter(Logger::ExportDump);

    try
    {
        std::filesystem::create_directory("logs");
    }
    catch (const std::filesystem::filesystem_error& e)
    {
        // まだファイルを開いていないので、ファイルには残らない
        LOG_ERROR("logs フォルダを作れなかったので、ログをファイルに残さない: {}", e.what());
    }

    RemoveOldLogFiles();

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
    // ダンプのファイル名と同じく、PCの時刻で書く
    SYSTEMTIME localTime;
    GetLocalTime(&localTime);
    const std::string logMessage = std::format("[{:04}-{:02}-{:02} {:02}:{:02}:{:02}.{:03}] [{}] [{}:{}] {}",
        localTime.wYear, localTime.wMonth, localTime.wDay,
        localTime.wHour, localTime.wMinute, localTime.wSecond, localTime.wMilliseconds,
        LevelToString(level), fileName, line, message);

    // OutputDebugStringAはShift-JISとして読むので、UTF-8の日本語が化ける
    OutputDebugStringW(StringUtils::ConvertString(logMessage + "\n").c_str());

    const float seconds = std::chrono::duration<float>(std::chrono::steady_clock::now() - startTime_).count();

    if (logStream_.is_open())
    {
        logStream_ << logMessage << std::endl;
    }
    history_.push_back({ level, seconds, std::format("{}:{}", fileName, line), std::move(message), nextSerial_++ });
    if (history_.size() > kMaxHistoryCount)
    {
        history_.pop_front();
    }
}

void Logger::DrawGui(bool* isOpen)
{
    if (!isOpen || !*isOpen) return;

    std::array<int, 3> levelCounts{};
    for (const HistoryEntry& entry : history_)
    {
        ++levelCounts[static_cast<size_t>(entry.level)];
    }

    // ほかのタブを前に出していても気づけるよう、警告とエラーの数をタブの名前に出す
    std::string title = "ログ";
    if (levelCounts[1] > 0)
    {
        title += std::format(" 警告{}", levelCounts[1]);
    }
    if (levelCounts[2] > 0)
    {
        title += std::format(" エラー{}", levelCounts[2]);
    }
    title += "###Log";

    if (!ImGui::Begin(title.c_str(), isOpen))
    {
        ImGui::End();
        return;
    }

    // 色を付けるのは種類の列だけにし、文は読みやすい地の色のままにする
    constexpr const char* kLevelNames[] = { "情報", "警告", "エラー" };
    const ImVec4 levelColors[] = { ImGui::GetStyleColorVec4(ImGuiCol_Text), ImVec4(0.92f, 0.74f, 0.40f, 1.0f), ImVec4(0.93f, 0.48f, 0.40f, 1.0f) };
    for (size_t levelIndex = 0; levelIndex < isLevelShown_.size(); ++levelIndex)
    {
        if (levelIndex > 0)
        {
            ImGui::SameLine();
        }
        const std::string label = std::format("{} {}", kLevelNames[levelIndex], levelCounts[levelIndex]);
        ImGui::Checkbox(label.c_str(), &isLevelShown_[levelIndex]);
    }
    ImGui::SameLine();
    if (ImGui::Button("クリア"))
    {
        history_.clear();
        selectedSerial_.reset();
    }
    ImGui::SameLine();
    ImGui::Checkbox("自動スクロール", &isAutoScroll_);

    // ほかの検索欄と同じ見た目にするため、ImGuiTextFilter::Drawを使わずに入力欄を出して絞り込みを作り直す
    if (EditorGui::SearchInput("##LogFilter", "ログを絞り込む", filter_.InputBuf, IM_ARRAYSIZE(filter_.InputBuf), ImGui::GetFontSize() * 16.0f))
    {
        filter_.Build();
    }
    ImGui::SetItemTooltip("-を頭に付けた言葉は除く");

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

    // 選んだ行が古くなって捨てられていたら、選んでいないことにする
    const HistoryEntry* selectedEntry = nullptr;
    if (selectedSerial_ && !history_.empty() && *selectedSerial_ >= history_.front().serial)
    {
        selectedEntry = &history_[static_cast<size_t>(*selectedSerial_ - history_.front().serial)];
    }
    else
    {
        selectedSerial_.reset();
    }

    // 下に全文の欄を出すときは、その分だけ表を短くする
    const float detailHeight = selectedEntry ? ImGui::GetTextLineHeightWithSpacing() * 8.0f : 0.0f;

    // 線と見出しのない一覧にし、場所は選んだときの下の欄にだけ出す
    constexpr ImGuiTableFlags kListFlags = ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp;
    if (ImGui::BeginTable("LogLines", 3, kListFlags, ImVec2(0.0f, -detailHeight)))
    {
        const float spacing = ImGui::GetStyle().ItemSpacing.x * 2.0f;
        ImGui::TableSetupColumn("時刻", ImGuiTableColumnFlags_WidthFixed, ImGui::CalcTextSize("0000.00").x + spacing);
        ImGui::TableSetupColumn("種類", ImGuiTableColumnFlags_WidthFixed, ImGui::CalcTextSize("エラー").x + spacing);
        ImGui::TableSetupColumn("内容", ImGuiTableColumnFlags_WidthStretch);

        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(shownIndices.size()));
        while (clipper.Step())
        {
            for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
            {
                const HistoryEntry& entry = history_[shownIndices[static_cast<size_t>(row)]];
                const size_t levelIndex = static_cast<size_t>(entry.level);
                ImGui::PushID(row);
                ImGui::TableNextRow();

                // 時刻の欄を行全体の当たり判定にして、クリックで選べるようにする
                ImGui::TableSetColumnIndex(0);
                const std::string timeText = std::format("{:.2f}", entry.seconds);
                const bool isSelected = selectedSerial_ == entry.serial;
                if (ImGui::Selectable(timeText.c_str(), isSelected, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap))
                {
                    if (isSelected)
                    {
                        selectedSerial_.reset();
                    }
                    else
                    {
                        selectedSerial_ = entry.serial;
                    }
                }
                // 右クリックで1行をコピーする
                if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
                {
                    ImGui::SetClipboardText(std::format("{} ({})", entry.message, entry.place).c_str());
                }

                ImGui::TableSetColumnIndex(1);
                ImGui::TextColored(levelColors[levelIndex], "%s", kLevelNames[levelIndex]);

                // 改行のあるメッセージで表が縦に伸びないよう、表には1行目だけを出す
                ImGui::TableSetColumnIndex(2);
                const size_t lineEnd = entry.message.find('\n');
                if (lineEnd == std::string::npos)
                {
                    ImGui::TextUnformatted(entry.message.c_str());
                }
                else
                {
                    const std::string firstLine = entry.message.substr(0, lineEnd) + " …";
                    ImGui::TextUnformatted(firstLine.c_str());
                }
                ImGui::PopID();
            }
        }
        clipper.End();

        if (isAutoScroll_ && ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
        {
            ImGui::SetScrollHereY(1.0f);
        }
        ImGui::EndTable();
    }

    if (selectedEntry)
    {
        ImGui::BeginChild("LogDetail", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
        const size_t levelIndex = static_cast<size_t>(selectedEntry->level);
        ImGui::TextColored(levelColors[levelIndex], "%s", kLevelNames[levelIndex]);
        ImGui::SameLine();
        ImGui::Text("%.2f  %s", selectedEntry->seconds, selectedEntry->place.c_str());
        constexpr const char* kCloseLabel = "閉じる";
        const float closeButtonWidth = ImGui::CalcTextSize(kCloseLabel).x + ImGui::GetStyle().FramePadding.x * 2.0f;
        ImGui::SameLine();
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, ImGui::GetContentRegionAvail().x - closeButtonWidth));
        if (ImGui::SmallButton(kCloseLabel))
        {
            selectedSerial_.reset();
        }
        ImGui::Separator();
        ImGui::TextWrapped("%s", selectedEntry->message.c_str());
        ImGui::EndChild();
    }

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
