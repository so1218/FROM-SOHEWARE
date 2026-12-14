#pragma once

namespace FS
{

inline constexpr std::string_view kEngineAssetDirectory = "Engine/Assets";
inline constexpr std::string_view kGameAssetDirectory = "Assets";

/// Engine/Assets/<subDirectory>、Assets/<subDirectory> の順に、指定した拡張子のファイルを集める
/// extensions は ".png" のように、小文字でドットを付けて渡す
std::vector<std::filesystem::path> CollectAssetFiles(
    std::string_view subDirectory, std::initializer_list<std::string_view> extensions);

/// フォルダは含めず、拡張子を除いたファイル名を返す
std::string GetAssetName(const std::filesystem::path& path);

/// .gltf 以外のファイルと、読めないファイルには true を返す
bool ContainsMesh(const std::filesystem::path& path);

}
