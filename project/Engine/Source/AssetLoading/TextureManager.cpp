#include "pch.h"
#include "TextureManager.h"
#include "DevError.h"
#include "Engine.h"
#include "AssetFiles.h"
#include "StringUtils.h"
#include "Logger.h"

namespace FS
{

void TextureManager::LoadAllTextures(Engine* engine)
{
    [[maybe_unused]] const auto startTime = std::chrono::steady_clock::now();
    textures_.clear();
    nameToIndex_.clear();

    // 読み込み中にDDSを作るとフォルダの走査が壊れるので、先に一覧にしてから読む
    const std::vector<std::filesystem::path> allFiles = CollectAssetFiles("Textures", { ".png", ".jpg", ".dds", ".tga" });

    for (const auto& filePath : allFiles)
    {
        const std::string lowerExtension = StringUtils::ToLower(filePath.extension().string());
        const std::string stem = filePath.stem().string();
        const std::string stemLower = StringUtils::ToLower(stem);

        // 元の画像と同じ名前の.ddsが並んでいるときは、元の画像のほうを読む
        if (lowerExtension == ".dds")
        {
            if (std::filesystem::exists(filePath.parent_path() / (stem + ".png")) ||
                std::filesystem::exists(filePath.parent_path() / (stem + ".jpg")) ||
                std::filesystem::exists(filePath.parent_path() / (stem + ".tga")))
            {
                continue;
            }
        }

        if (nameToIndex_.count(stemLower) > 0)
        {
            DevError::Report(std::format("テクスチャの名前 \"{}\" が重なっている (大文字と小文字は区別しない) ので、{} は読まなかった\nファイルの名前を変える", stem, filePath.generic_string()));
            continue;
        }

        TextureHandleData data;
        data.fullPath = filePath.generic_string();
        data.name = stem;
        data.type = DetectTypeFromPath(filePath);

        LOG_INFO("テクスチャを読む: {}", data.fullPath);
        // 初回はCacheにDDSを作り、次からはそれを読む
        data.handle = engine->GetTextureLoader()->LoadWithAutoDDS(data.fullPath, data.type);

        textures_.push_back(data);
        nameToIndex_[stemLower] = textures_.size() - 1;
    }

    LOG_INFO("テクスチャを {} 枚読んだ: {:.2f} 秒", textures_.size(), SecondsSince(startTime));

    if (nameToIndex_.count("white1x1"))
    {
        errorHandle_ = Get("white1x1");
    }
    else if (!textures_.empty())
    {
        errorHandle_ = textures_[0].handle;
    }
}

uint32_t TextureManager::Get(const std::string& name, std::source_location location)
{
    auto it = nameToIndex_.find(StringUtils::ToLower(name));
    if (it != nameToIndex_.end())
    {
        return textures_[it->second].handle;
    }

    DevError::Report(std::format("テクスチャ \"{}\" が見つからないので、エラー用の画像を使う\nAssets/Textures にその名前のファイルがあるか確認する", name), location);
    return errorHandle_;
}

const TextureHandleData* TextureManager::GetMetaData(const std::string& name)
{
    auto it = nameToIndex_.find(StringUtils::ToLower(name));
    if (it != nameToIndex_.end())
    {
        return &textures_[it->second];
    }
    return nullptr;
}

TextureType TextureManager::DetectTypeFromPath(const std::filesystem::path& path)
{
    const std::string pathString = StringUtils::ToLower(path.generic_string());

    if (pathString.find("/albedo/") != std::string::npos ||
        pathString.find("/utility/") != std::string::npos)      return TextureType::Albedo;
    if (pathString.find("/particles/") != std::string::npos) return TextureType::Particle;
    if (pathString.find("/ui/") != std::string::npos)        return TextureType::UI;
    if (pathString.find("/environments/") != std::string::npos ||
        pathString.find("/cubemap/") != std::string::npos)     return TextureType::CubeMap;
    if (pathString.find("/normal/") != std::string::npos)    return TextureType::Normal;
    if (pathString.find("/ramps/") != std::string::npos)     return TextureType::Toon;
    if (pathString.find("/noise/") != std::string::npos)     return TextureType::Noise;

    const std::string filename = StringUtils::ToLower(path.stem().string());

    if (filename.ends_with("_n") || filename.ends_with("_normal")) return TextureType::Normal;

    return TextureType::Albedo;
}

}
