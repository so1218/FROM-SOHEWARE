#pragma once
#include "TextureLoader.h"

namespace FS
{

class Engine;

struct TextureHandleData
{
    std::string name;       // 拡張子を除いたファイル名
    std::string fullPath;
    TextureType type;
    uint32_t handle;        // SRV のインデックス
};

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

    // Engine/Assets/Textures と Assets/Textures のテクスチャをすべて読む
    void LoadAllTextures(Engine* engine);
    // 名前の大文字と小文字は区別しない
    // 見つからないときはエラーを出して white1x1 を返す
    uint32_t Get(const std::string& name, std::source_location location = std::source_location::current());
    // 見つからないときは nullptr
    const TextureHandleData* GetMetaData(const std::string& name);
    const std::vector<TextureHandleData>& GetAllTextures() const { return textures_; }

private:
    TextureManager() = default;
    ~TextureManager() = default;

    // フォルダ名 (Normal・UI など) で種類を決め、どれでもなければ名前の末尾 (_n・_normal) を見る
    TextureType DetectTypeFromPath(const std::filesystem::path& path);

    std::vector<TextureHandleData> textures_;
    std::unordered_map<std::string, size_t> nameToIndex_;
    // 見つからなかったときに返す white1x1 (なければ最初のテクスチャ)
    uint32_t errorHandle_ = 0;
};

}