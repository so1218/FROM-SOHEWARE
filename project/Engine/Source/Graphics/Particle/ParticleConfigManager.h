#pragma once

namespace FS
{

class ParticleSystem;

/// パーティクルのプリセットをJSONで読み書きする
class ParticleConfigManager
{
public:
    ParticleConfigManager(ParticleSystem* particleSystem);

    /// フォルダのJSONを全部読み、読めないものも初期値のプリセットとして作る
    void LoadAllParticleDefinitions();

    void SaveParticleDefinitionToJson(const std::string& presetName);

private:

    ParticleSystem* particleSystem_;
};

}
