#pragma once
#include "TextureLoader.h"

namespace FS
{

class Engine;

/// 読み込んだテクスチャ1枚
struct TextureHandleData
{
    std::string name; // 拡張子を除いたファイル名
    std::string fullPath;
    TextureType type;
    uint32_t handle; // SRVのインデックス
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

    /// Engine/Assets/TexturesとAssets/Texturesの.pngと.jpg、.tga、.ddsをすべて読む
    void LoadAllTextures(Engine* engine);
    /// 名前の大文字と小文字は区別しない
    /// 見つからないときはエラーを出してwhite1x1を返す
    uint32_t Get(const std::string& name, std::source_location location = std::source_location::current());
    /// 見つからないときはnullptrを返す
    const TextureHandleData* GetMetaData(const std::string& name);
    const std::vector<TextureHandleData>& GetAllTextures() const { return textures_; }

private:
    TextureManager() = default;
    ~TextureManager() = default;

    /// フォルダの名前で種類を決め、どれにも当たらなければ、名前が_nか_normalで終わるものだけ法線マップにする
    TextureType DetectTypeFromPath(const std::filesystem::path& path);

    std::vector<TextureHandleData> textures_;
    std::unordered_map<std::string, size_t> nameToIndex_;
    /// Getで見つからなかったときに返すハンドル
    uint32_t errorHandle_ = 0;
};

}