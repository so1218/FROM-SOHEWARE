#include "pch.h"
#include "FontManager.h"
#include "UICommon.h"
#include "Logger.h"
#include "DevError.h"
#include "StringUtils.h"
#include "AssetFiles.h"
#include <charconv>

namespace FS
{

namespace
{

std::string ResolveFontFilePath(const std::string& fileName)
{
    const std::filesystem::path gamePath = std::filesystem::path("Assets/Data/Fonts") / fileName;
    if (std::filesystem::exists(gamePath))
    {
        return gamePath.generic_string();
    }

    const std::filesystem::path enginePath = std::filesystem::path(kEngineAssetDirectory) / "Fonts" / fileName;
    if (std::filesystem::exists(enginePath))
    {
        return enginePath.generic_string();
    }

    return gamePath.generic_string();
}

}

void FontManager::LoadFromCSV(Engine* engine, const std::string& csvPath)
{
    std::ifstream csvFile(csvPath);
    if (!csvFile)
    {
        DevError::Report(std::format("フォントの一覧のファイルが無いので、フォントを読まない: {}\nこの場所に FontList.csv を置く", csvPath));
        return;
    }

    std::string line;
    std::getline(csvFile, line);   // ヘッダー

    while (std::getline(csvFile, line))
    {
        line = StringUtils::Trim(line);
        if (line.empty() || line.starts_with("#"))
        {
            continue;
        }

        // Name,Path,PixelHeight,Charset
        std::vector<std::string> columns;
        std::istringstream lineStream(line);
        std::string column;
        while (std::getline(lineStream, column, ','))
        {
            columns.push_back(StringUtils::Trim(column));
        }
        if (columns.size() < 3)
        {
            DevError::Report(std::format("FontList.csv の列が足りないので、この行は読まない: {}\nName、Path、PixelHeight をカンマで区切って書く", line));
            continue;
        }

        std::string charsetFileName = "Charset.txt";
        if (columns.size() >= 4 && !columns[3].empty())
        {
            charsetFileName = columns[3];
        }

        // std::stof は書式が違うと例外を投げるので、from_chars で読む
        float pixelHeight = 0.0f;
        const std::string& heightText = columns[2];
        const auto [parseEnd, parseError] = std::from_chars(heightText.data(), heightText.data() + heightText.size(), pixelHeight);
        if (parseError != std::errc() || parseEnd != heightText.data() + heightText.size() || pixelHeight <= 0.0f)
        {
            DevError::Report(std::format("FontList.csv の文字の大きさが正の数ではないので、この行は読まない: {}\nPixelHeight に 0 より大きい数を書く", line));
            continue;
        }

        Load(engine, columns[0], ResolveFontFilePath(columns[1]), pixelHeight, ResolveFontFilePath(charsetFileName));
    }
}

bool FontManager::Load(Engine* engine, const std::string& name, const std::string& fontPath,
    float pixelHeight, const std::string& charsetPath)
{
    if (fonts_.contains(name))
    {
        return true;
    }

    LOG_INFO("フォントを読む: {}", fontPath);
    auto font = std::make_unique<Font>();
    if (!font->Load(engine, name, fontPath, pixelHeight, BuildCharacterList(charsetPath)))
    {
        return false;
    }

    fonts_[name] = std::move(font);
    fontNames_.push_back(name);
    return true;
}

const Font* FontManager::Get(const std::string& name) const
{
    auto foundFont = fonts_.find(name);
    return (foundFont != fonts_.end()) ? foundFont->second.get() : nullptr;
}

std::u32string FontManager::BuildCharacterList(const std::string& charsetPath)
{
    std::u32string characters;

    auto appendRange = [&characters](char32_t first, char32_t last)
        {
            for (char32_t codepoint = first; codepoint <= last; ++codepoint)
            {
                characters.push_back(codepoint);
            }
        };

    appendRange(0x0020, 0x007E);   // ASCII
    appendRange(0x3000, 0x303F);   // 記号
    appendRange(0x3040, 0x309F);   // ひらがな
    appendRange(0x30A0, 0x30FF);   // カタカナ
    appendRange(0xFF01, 0xFF5E);   // 全角英数字

    // 漢字は Charset.txt から
    std::ifstream charsetFile(charsetPath, std::ios::binary);
    if (!charsetFile)
    {
        DevError::Report(std::format("文字の一覧のファイルが無いので、漢字は出せない: {}\nFontList.csv の Charset のファイル名を確認する", charsetPath));
        return characters;
    }

    std::string charsetText((std::istreambuf_iterator<char>(charsetFile)), std::istreambuf_iterator<char>());
    for (char32_t codepoint : UI::DecodeUtf8(charsetText))
    {
        // 改行などの制御文字と BOM は飛ばす
        if (codepoint < U' ' || codepoint == 0xFEFF)
        {
            continue;
        }
        characters.push_back(codepoint);
    }
    return characters;
}

}
