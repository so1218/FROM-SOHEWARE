#include "pch.h"
#include "StringUtils.h"

namespace FS
{

std::wstring StringUtils::ConvertString(const std::string& text)
{
    if (text.empty())
    {
        return std::wstring();
    }

    auto sizeNeeded = MultiByteToWideChar(CP_UTF8, 0, reinterpret_cast<const char*>(&text[0]), static_cast<int>(text.size()), nullptr, 0);
    if (sizeNeeded == 0)
    {
        return std::wstring();
    }
    std::wstring result(sizeNeeded, 0);
    MultiByteToWideChar(CP_UTF8, 0, reinterpret_cast<const char*>(&text[0]), static_cast<int>(text.size()), &result[0], sizeNeeded);
    return result;
}

std::string StringUtils::ConvertString(const std::wstring& text)
{
    if (text.empty())
    {
        return std::string();
    }

    auto sizeNeeded = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    if (sizeNeeded == 0)
    {
        return std::string();
    }
    std::string result(sizeNeeded, 0);
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), sizeNeeded, nullptr, nullptr);
    return result;
}

std::string StringUtils::Trim(const std::string& text)
{
    std::string s = text;
    // Windowsの改行のファイルをgetlineで読むと、行の末尾に\rが残る
    if (!s.empty() && s.back() == '\r')
    {
        s.pop_back();
    }

    size_t first = s.find_first_not_of(" \t\"");
    if (std::string::npos == first) return "";

    size_t last = s.find_last_not_of(" \t\"");
    return s.substr(first, (last - first + 1));
}

std::string StringUtils::ToLower(std::string_view text)
{
    // 日本語の文字は負の値のcharになり、std::tolowerに渡すと未定義動作になるので、英字だけを自分で変える
    std::string result(text);
    for (char& character : result)
    {
        if (character >= 'A' && character <= 'Z')
        {
            character = static_cast<char>(character - 'A' + 'a');
        }
    }
    return result;
}

}
