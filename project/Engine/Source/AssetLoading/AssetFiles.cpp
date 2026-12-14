#include "pch.h"
#include "AssetFiles.h"
#include "Logger.h"
#include "DevError.h"
#include "StringUtils.h"

namespace FS
{

namespace
{

bool IsAsciiPath(const std::filesystem::path& path)
{
    const std::u8string text = path.generic_u8string();
    return std::all_of(text.begin(), text.end(), [](char8_t character) { return character < 0x80; });
}

std::vector<std::filesystem::path> CollectFilesInDirectory(
    const std::filesystem::path& rootDirectory, std::initializer_list<std::string_view> extensions)
{
    std::vector<std::filesystem::path> files;
    if (!std::filesystem::exists(rootDirectory))
    {
        return files;
    }

    for (const auto& entry : std::filesystem::recursive_directory_iterator(rootDirectory))
    {
        if (!entry.is_regular_file()) continue;

        // 日本語などの名前は、文字コードの違いでコードに書いた名前と一致しないので読まない
        const std::filesystem::path relativePath = entry.path().lexically_relative(rootDirectory);
        if (!IsAsciiPath(relativePath))
        {
            const std::u8string name = relativePath.generic_u8string();
            DevError::Report(std::format("名前に英数字と記号以外が入っているので、読まなかった: {}/{}\nファイルとフォルダの名前を英数字と記号だけにする",
                rootDirectory.generic_string(), std::string(name.begin(), name.end())));
            continue;
        }

        const std::string extension = StringUtils::ToLower(entry.path().extension().string());
        if (std::find(extensions.begin(), extensions.end(), extension) != extensions.end())
        {
            files.push_back(entry.path());
        }
    }

    // 名前が重複したときにどちらが読まれるかを、毎回同じにする
    std::sort(files.begin(), files.end());
    return files;
}

}

std::vector<std::filesystem::path> CollectAssetFiles(
    std::string_view subDirectory, std::initializer_list<std::string_view> extensions)
{
    std::vector<std::filesystem::path> files;
    for (std::string_view assetDirectory : { kEngineAssetDirectory, kGameAssetDirectory })
    {
        const std::filesystem::path directory = std::filesystem::path(assetDirectory) / subDirectory;
        std::vector<std::filesystem::path> found = CollectFilesInDirectory(directory, extensions);
        files.insert(files.end(), found.begin(), found.end());
    }

    if (files.empty())
    {
        LOG_WARN("Engine/Assets/{0} と Assets/{0} に、アセットが 1 つも無い", subDirectory);
    }
    return files;
}

std::string GetAssetName(const std::filesystem::path& path)
{
    return path.stem().string();
}

bool ContainsMesh(const std::filesystem::path& path)
{
    if (StringUtils::ToLower(path.extension().string()) != ".gltf")
    {
        return true;
    }

    std::ifstream file(path);
    const nlohmann::json gltf = nlohmann::json::parse(file, nullptr, false);

    // 読めないファイルはモデルとして扱い、ModelLoader にエラーを出させる
    if (gltf.is_discarded())
    {
        return true;
    }
    return gltf.contains("meshes") && !gltf["meshes"].empty();
}

}
