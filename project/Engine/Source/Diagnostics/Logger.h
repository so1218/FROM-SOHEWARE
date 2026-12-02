#pragma once

namespace FS
{

// ログレベル
enum class LogLevel 
{
    Info,    
    Warning, 
    Error
};

class Logger
{
public:
    static Logger& GetInstance()
    {
        static Logger instance;
        return instance;
    }

    void Initialize();

    // フォーマット対応のログ出力関数
    template<typename... Args>
    void Log(LogLevel level, std::source_location location, const std::format_string<Args...>& format, Args&&... args);

    // クラッシュ時に呼び出すダンプ出力
    static LONG WINAPI ExportDump(EXCEPTION_POINTERS* exception);

private:
    Logger() = default;
    ~Logger() 
    {
        if (logStream_.is_open()) 
        {
            logStream_.close();
        }
    }
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    // ログレベルを文字列に変換
    std::string LevelToString(LogLevel level);

    std::ofstream logStream_;
};

// Log関数
template<typename... Args>
void Logger::Log(LogLevel level, std::source_location location, const std::format_string<Args...>& format, Args&&... args)
{
    // ユーザーメッセージ部分をフォーマット
    const std::string userMessage = std::format(format, std::forward<Args>(args)...);

    auto now = std::chrono::system_clock::now();

    // ファイル名安全取得
    std::string_view path = location.file_name();
    auto pos = path.find_last_of("/\\");
    std::string fileName = (pos == std::string_view::npos)
        ? std::string(path)
        : std::string(path.substr(pos + 1));

    const std::string logMessage = std::format(
        "[{:%Y-%m-%d %H:%M:%S}] [{}] [{}:{}] {}",
        now,
        LevelToString(level),
        fileName,
        location.line(),
        userMessage
    );

    if (logStream_.is_open())
    {
        logStream_ << logMessage << std::endl;
    }

    // デバッグ出力
    OutputDebugStringA((logMessage + "\n").c_str());
}

}

// 便利な呼び出しマクロ
#ifdef ENABLE_DEV_TOOLS

#define LOG_INFO(...)    FS::Logger::GetInstance().Log(FS::LogLevel::Info,    std::source_location::current(), __VA_ARGS__)
#define LOG_WARN(...)    FS::Logger::GetInstance().Log(FS::LogLevel::Warning, std::source_location::current(), __VA_ARGS__)
#define LOG_ERROR(...)   FS::Logger::GetInstance().Log(FS::LogLevel::Error,   std::source_location::current(), __VA_ARGS__)

#else 

    // マクロを何もしない式に置き換える
#define LOG_INFO(...)    ((void)0)
#define LOG_WARN(...)    ((void)0)
#define LOG_ERROR(...)   FS::Logger::GetInstance().Log(FS::LogLevel::Error,   std::source_location::current(), __VA_ARGS__)

#endif