#pragma once

namespace FS
{

class ParticleSystem;
struct ParticleDefinition;

/// パーティクルのプリセットをJSONで読み書きする
class ParticleConfigManager
{
public:
    ParticleConfigManager(ParticleSystem* particleSystem);

    /// フォルダのJSONを全部読み、読めないものも初期値のプリセットとして作る
    void LoadAllParticleDefinitions();

    /// 書けたらtrueを返し、書けなかったときは「開発用のエラー」に出す
    bool SaveParticleDefinitionToJson(const std::string& presetName);

    /// 保存するときと同じ形のJSONを作る
    /// パーティクルエディターは、保存したときのJSONと比べて保存していない変更があるかを決める
    static nlohmann::json MakeDefinitionJson(const ParticleDefinition& definition);

private:

    ParticleSystem* particleSystem_;
};

}
