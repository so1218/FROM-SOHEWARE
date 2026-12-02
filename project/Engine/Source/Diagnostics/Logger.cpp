#include "pch.h"
#include "Logger.h"
#include <strsafe.h>
#include <DbgHelp.h>

#pragma comment(lib, "Dbghelp.lib")

namespace FS
{

void Logger::Initialize()
{
    // 未処理例外のハンドラを登録
    SetUnhandledExceptionFilter(Logger::ExportDump);

    LOG_INFO("Logger::Initialize started. Setting unhandled exception filter.");

    // ログディレクトリを作成
    try {
        std::filesystem::create_directory("logs");
    }
    catch (const std::filesystem::filesystem_error& e)
    {
        // デバッグ出力にのみ記録
        LOG_ERROR("Failed to create 'logs' directory: {}", e.what());
    }

    // 現在時刻からログファイル名を生成
    auto now = std::chrono::system_clock::now();
    std::string dateString = std::format("logs/{:%Y%m%d_%H%M%S}.log", now);

    // ファイルを開く
    logStream_.open(dateString);

    if (logStream_.is_open())
    {
        LOG_INFO("------------------------------------------------------------");
        LOG_INFO("Logger successfully initialized. Log file opened: {}", dateString);
        LOG_INFO("------------------------------------------------------------");
    }
    else 
    {
        LOG_ERROR("FATAL: Logger failed to open log file: {}", dateString);
    }
}

// ログレベルを文字列に変換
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

// クラッシュダンプ機能 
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