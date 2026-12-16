#pragma once

namespace FS
{

enum class LogLevel 
{
    Info,    
    Warning, 
    Error
};

/// ログをファイルとVSの出力に書き、ImGuiで見られるように残す
class Logger
{
public:
    static Logger& GetInstance()
    {
        static Logger instance;
        return instance;
    }

    void Initialize();

    /// 製品版でLOG_INFOとLOG_WARNを消せるように、直接は呼ばずにマクロを使う
    template<typename... Args>
    void Log(LogLevel level, std::source_location location, const std::format_string<Args...>& format, Args&&... args);

    /// 落ちたときにDumpsフォルダへダンプを書く
    static LONG WINAPI ExportDump(EXCEPTION_POINTERS* exception);

    /// これまでのログを、種類と文字で絞り込んでImGuiに出す
    void DrawGui(bool* isOpen);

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

    std::string LevelToString(LogLevel level);

    struct HistoryEntry
    {
        LogLevel level = LogLevel::Info;
        /// 起動してからの秒数
        float seconds = 0.0f;
        std::string place;
        std::string message;
        /// 古いものを捨てても変わらない通し番号で、選んだ行を覚えるのに使う
        uint64_t serial = 0;
    };
    /// ファイルとVSの出力と履歴に書く
    void Write(LogLevel level, std::string_view fileName, uint32_t line, std::string message);

    std::ofstream logStream_;

    /// これを超えたら古いものから捨てる
    static constexpr size_t kMaxHistoryCount = 2000;
    std::deque<HistoryEntry> history_;
    std::chrono::steady_clock::time_point startTime_ = std::chrono::steady_clock::now();

    // ImGuiの表示の状態
    std::array<bool, 3> isLevelShown_ = { true, true, true };
    bool isAutoScroll_ = true;
    ImGuiTextFilter filter_;
    uint64_t nextSerial_ = 0;
    std::optional<uint64_t> selectedSerial_;
};

template<typename... Args>
void Logger::Log(LogLevel level, std::source_location location, const std::format_string<Args...>& format, Args&&... args)
{
    std::string_view fileName = location.file_name();
    const size_t slashPosition = fileName.find_last_of("/\\");
    if (slashPosition != std::string_view::npos)
    {
        fileName = fileName.substr(slashPosition + 1);
    }

    Write(level, fileName, location.line(), std::format(format, std::forward<Args>(args)...));
}

/// startから今までの秒数で、読み込みのまとめのログに使う
inline float SecondsSince(std::chrono::steady_clock::time_point start)
{
    return std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
}

}

// 呼んだ場所のファイルと行も一緒に書く
#ifdef ENABLE_DEV_TOOLS

#define LOG_INFO(...)    FS::Logger::GetInstance().Log(FS::LogLevel::Info,    std::source_location::current(), __VA_ARGS__)
#define LOG_WARN(...)    FS::Logger::GetInstance().Log(FS::LogLevel::Warning, std::source_location::current(), __VA_ARGS__)
#define LOG_ERROR(...)   FS::Logger::GetInstance().Log(FS::LogLevel::Error,   std::source_location::current(), __VA_ARGS__)

#else 

// 製品版では、エラーのログだけ残す
#define LOG_INFO(...)    ((void)0)
#define LOG_WARN(...)    ((void)0)
#define LOG_ERROR(...)   FS::Logger::GetInstance().Log(FS::LogLevel::Error,   std::source_location::current(), __VA_ARGS__)

#endif