#pragma once

namespace FS
{

class StringUtils 
{
public:
    /// UTF-8 の string を wstring にする
    static std::wstring ConvertString(const std::string& str);

    /// wstring を UTF-8 の string にする
    static std::string ConvertString(const std::wstring& wstr);

    /// 前後の空白とタブ、ダブルクォートを消し、末尾の \r も消す
    static std::string Trim(const std::string& str);

    /// 英字だけを小文字にする
    static std::string ToLower(std::string_view text);
};

}
