#pragma once

namespace FS
{

class StringUtils 
{
public:
    /// string->wstring
    static std::wstring ConvertString(const std::string& str);

    /// wstring->string
    static std::string ConvertString(const std::wstring& wstr);

    /// 文字列の前後の空白・改行・ダブルクォートを削除する関数
    static std::string Trim(const std::string& str);

    /// 英字だけを小文字にする
    /// 日本語などの文字はそのまま
    static std::string ToLower(std::string_view text);
};

}
