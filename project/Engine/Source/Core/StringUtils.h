#pragma once

namespace FS
{

class StringUtils 
{
public:
    /// UTF-8のstringをwstringにする
    static std::wstring ConvertString(const std::string& text);

    /// wstringをUTF-8のstringにする
    static std::string ConvertString(const std::wstring& wstr);

    /// 前後の空白とタブ、ダブルクォートを消し、末尾の\rも消す
    static std::string Trim(const std::string& text);

    /// 英字だけを小文字にする
    static std::string ToLower(std::string_view text);
};

}
