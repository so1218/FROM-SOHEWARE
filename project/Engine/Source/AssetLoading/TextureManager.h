#pragma once
#include "TextureLoader.h"

namespace FS
{

class Engine;

/// 読み込んだテクスチャ 1 枚
struct TextureHandleData
{
    std::string name;       // 拡張子を除いたファイル名
    std::string fullPath;
    TextureType type;
    uint32_t handle;        // SRV のインデックス
};

/// 読み込んだテクスチャを、ファイル名で引けるように持つ
class TextureManager
{
public:
    static TextureManager& GetInstance()
    {
        static TextureManager instance;
        return instance;
    }

    TextureManager(const TextureManager&) = delete;
    TextureManager& operator=(const TextureManager&) = delete;

    /// Engine/Assets/Textures と Assets/Textures の .png と .jpg、.tga、.dds をすべて読む
    void LoadAllTextures(Engine* engine);
    /// 名前の大文字と小文字は区別しない
    /// 見つからないときはエラーを出して white1x1 を返す
    uint32_t Get(const std::string& name, std::source_location location = std::source_location::current());
    /// 見つからないときは nullptr を返す
    const TextureHandleData* GetMetaData(const std::string& name);
    const std::vector<TextureHandleData>& GetAllTextures() const { return textures_; }

private:
    TextureManager() = default;
    ~TextureManager() = default;

    /// フォルダの名前で種類を決め、どれにも当たらなければ、名前が _n か _normal で終わるものだけ法線マップにする
    TextureType DetectTypeFromPath(const std::filesystem::path& path);

    std::vector<TextureHandleData> textures_;
    std::unordered_map<std::string, size_t> nameToIndex_;
    /// Get で見つからなかったときに返すハンドル
    uint32_t errorHandle_ = 0;
};

}