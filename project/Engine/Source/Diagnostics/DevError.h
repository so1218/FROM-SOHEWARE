#pragma once

namespace FS::DevError
{

/// 開発中に直すべき間違いを、エラーの一覧とログに出して続ける
void Report(const std::string& message, std::source_location location = std::source_location::current());

/// 続けられない間違いをメッセージボックスで知らせ、ゲームを終了する
[[noreturn]] void Fatal(const std::string& message, std::source_location location = std::source_location::current());

/// resultが失敗のときは、失敗した関数の名前とHRESULTを出してゲームを終了する
void FatalIfFailed(HRESULT result, std::string_view functionName, std::source_location location = std::source_location::current());

/// Reportで出したエラーの一覧をImGuiに出す
void DrawGui();

/// 生きている間は、エラーの場所をファイルと行の代わりにこの文字列にする
class ScopedContext
{
public:
    explicit ScopedContext(std::string context);
    ~ScopedContext();

    ScopedContext(const ScopedContext&) = delete;
    ScopedContext& operator=(const ScopedContext&) = delete;
};

}
