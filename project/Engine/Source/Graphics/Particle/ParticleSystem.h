#pragma once
#include "Vector.h"
#include "Matrix.h"
#include "WorldTransform.h"
#include "Easing.h"
#include "Structures.h"
#include "ParticleDefinition.h"

namespace FS
{

class Engine;
class ParticleEmitter;
class ParticleEditor;
class ParticleConfigManager;

/// プリセットを読み、エミッターと粒を動かして描画に渡す
class ParticleSystem
{
public:
    static constexpr const char* kConfigDirectoryPath = "Assets/Data/Particle/";

    ParticleSystem(Engine* engine);
    ~ParticleSystem();

    void Initialize();
    void SpawnParticle(const WorldTransform& transform, const std::string& presetName, float lifetime,
        const WorldTransform* attractionTarget);
    void Update();
    /// プリセットがなければ知らせて、初期値で作る
    ParticleEmitter* SpawnEmitter(const std::string& presetName, std::source_location location = std::source_location::current());
    void AddEmitter(std::unique_ptr<ParticleEmitter> emitter);
    std::unique_ptr<ParticleEmitter> CreateEmitter(const std::string& presetName, std::source_location location = std::source_location::current());
    void Draw();
    /// isOpenがtrueのあいだ、パーティクルエディターを出す
    void DebugGui(bool* isOpen);
    /// エディターの保存と元に戻すを、メニューとショートカットから呼ぶために渡す
    ParticleEditor* GetEditor() const { return editor_.get(); }
    /// プリセットがなければ例外を投げる
    const ParticleConfig& GetConfig(const std::string& presetName) const { return definitions_.at(presetName).particleConfig; }
    ParticleConfig& GetConfig(const std::string& presetName) { return definitions_.at(presetName).particleConfig; }
    void Clear();
    /// 吸い寄せる先を消す前に呼ぶ
    void ReleaseAttractionTarget(const WorldTransform* target);
    std::vector<std::string> GetPresetNames() const;
    bool HasPreset(const std::string& presetName) const { return definitions_.contains(presetName); }
    /// プリセットがなければnullptrを返す
    const ParticleDefinition* FindDefinition(const std::string& presetName) const
    {
        const auto found = definitions_.find(presetName);
        return found != definitions_.end() ? &found->second : nullptr;
    }

private:
    // エディターと設定の読み書きは、プリセットとエミッターを直接さわる
    friend class ParticleEditor;
    friend class ParticleConfigManager;

    bool ShouldSkipDraw(const ParticleState& particle) const;

    Engine* engine_;
    std::vector<std::unique_ptr<ParticleEmitter>> emitters_;
    std::unique_ptr<ParticleEditor> editor_;
    std::unique_ptr<ParticleConfigManager> configManager_;
    std::vector<ParticleState> particles_;
    /// 粒が中を指しているので、要素を消さない
    std::map<std::string, ParticleDefinition> definitions_;
};

}
