#include "pch.h"
#include "AnimationManager.h"
#include "AssetFiles.h"
#include "DevError.h"

namespace FS
{

AnimationManager& AnimationManager::GetInstance()
{
    static AnimationManager instance;
    return instance;
}

void AnimationManager::LoadAllAnimations()
{
    for (const std::filesystem::path& path : CollectAssetFiles("Models", { ".gltf" }))
    {
        // メッシュがある glTF は ModelManager が読む
        if (ContainsMesh(path)) continue;

        Load(GetAssetName(path), path.generic_string());
    }
}

void AnimationManager::Load(const std::string& name, const std::string& path)
{
    if (animations_.contains(name))
    {
        DevError::Report(std::format("アニメーションの名前 \"{}\" が重なっているので、{} は読まなかった\nファイルの名前を変える", name, path));
        return;
    }

    // 読めなかったものは登録しない
    if (std::optional<Animation> animation = LoadAnimationFile(path))
    {
        animations_[name] = std::move(*animation);
    }
}

const Animation* AnimationManager::Get(const std::string& name)
{
    auto it = animations_.find(name);
    if (it == animations_.end())
    {
        return nullptr;
    }
    return &it->second;
}

}