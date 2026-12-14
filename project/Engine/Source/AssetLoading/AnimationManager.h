#pragma once
#include "AnimationLoader.h" 

namespace FS
{

class AnimationManager
{
public:
    static AnimationManager& GetInstance();

    AnimationManager(const AnimationManager&) = delete;
    AnimationManager& operator=(const AnimationManager&) = delete;

    /// Engine/Assets/Models と Assets/Models から、メッシュを持たない glTF をすべて読む
    void LoadAllAnimations();

    /// 同じ名前がもうあるときは、読まずにエラーを出す
    void Load(const std::string& name, const std::string& path);

    /// 見つからないときは nullptr
    const Animation* Get(const std::string& name);

private:
    AnimationManager() = default;
    ~AnimationManager() = default;

    std::unordered_map<std::string, Animation> animations_;
};

}