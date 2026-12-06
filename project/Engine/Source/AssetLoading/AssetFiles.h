#pragma once

namespace FS
{

inline constexpr std::string_view kEngineAssetDirectory = "Engine/Assets";
inline constexpr std::string_view kGameAssetDirectory = "Assets";

// Engine/Assets/<subDirectory>、Assets/<subDirectory> の順に、指定した拡張子のファイルを集める
// 名前が重なったときは、先に集めた Engine 側が読まれる
std::vector<std::filesystem::path> CollectAssetFiles(
    std::string_view subDirectory, std::initializer_list<std::string_view> extensions);

// アセットの名前は、拡張子を除いたファイル名
std::string GetAssetName(const std::filesystem::path& path);

// メッシュを持たない glTF はアニメーションだけのファイル
bool ContainsMesh(const std::filesystem::path& path);

}
