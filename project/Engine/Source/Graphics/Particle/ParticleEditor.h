#pragma once
#include "Vector3.h"

namespace FS
{

class Engine;
class ParticleSystem;
class ParticleEmitter;
struct ParticleConfig;
struct EmitterConfig;
struct VelocityModule;
struct PhysicsModule;
struct RotationOverLifetimeModule;
struct ShapeModule;
struct ColorOverLifetimeModule;
struct SizeOverLifetimeModule;
struct AttractionModule;
struct TrailModule;
struct NoiseModule;

/// パーティクルのプリセットを編集し、保存とプレビューをする
class ParticleEditor
{
public:
    ParticleEditor(ParticleSystem* particleSystem, Engine* engine);

    /// isOpenがtrueのあいだエディターのウィンドウを出し、プレビューは閉じていても動かし続ける
    void ShowEditor(bool* isOpen);

    /// 同じプリセットの出ているエミッターに、エミッターの設定を入れ直す
    void ApplyEmitterConfigToLiveEmitters(const std::string& presetName);

    void ResetSelection()
    {
        selectedPresetIndex_ = 0;
        selectedTextureIndex_ = 0;
    }
    /// シーンを作り直したなどで、全エミッターが消えたときに呼ぶ
    void OnEmittersCleared() { previewEmitter_ = nullptr; }

private:
    Engine* engine_;
    ParticleSystem* particleSystem_;

    int selectedPresetIndex_ = 0;
    int selectedTextureIndex_ = 0;

    /// 保存したと出しておく残りの秒数
    float saveMessageTimer_ = 0.0f;

    /// プリセットを選ぶ欄とセーブのボタンを出し、選んでいるプリセットの名前を返す
    std::string DrawPresetSelector();
    /// パーティクル用のテクスチャを並べ、押したものをcurrentTextureNameに入れる
    void DrawParticleTexturePalette(const char* label, std::string& currentTextureName, ParticleConfig& config);
    void DrawBasicSettings(ParticleConfig& config);
    /// 変えたら、同じプリセットの出ているエミッターにも入れ直す
    void DrawEmitterSettings(EmitterConfig& emitterConfig, const std::string& selectedPresetName);
    /// 「パーティクル設定」の中に、モジュールごとの欄を並べる
    void DrawParticleModules(ParticleConfig& config);
    void DrawVelocityModule(VelocityModule& velocity);
    void DrawPhysicsModule(PhysicsModule& physics);
    void DrawRotationModule(RotationOverLifetimeModule& rotation);
    void DrawShapeModule(ShapeModule& shape);
    void DrawColorModule(ColorOverLifetimeModule& color);
    void DrawSizeModule(SizeOverLifetimeModule& size);
    void DrawAttractionModule(AttractionModule& attraction);
    void DrawTrailModule(TrailModule& trail, ParticleConfig& config);
    void DrawNoiseModule(NoiseModule& noise);

    /// 選んでいるプリセットを、シーンに登録しなくてもカメラの前に出して確かめる
    void DrawPreviewControls(const std::string& presetName);
    void StartPreview(const std::string& presetName);
    void StopPreview();
    void UpdatePreview();
    Vector3 CalculatePreviewPosition() const;

    ParticleEmitter* previewEmitter_ = nullptr;
    std::string previewPresetName_;
    bool isPreviewFollowingCamera_ = true;
    float previewDistance_ = 6.0f;
    bool isPreviewRepeating_ = true;
    /// ループしないエフェクトが終わってから出し直すまで
    float previewRepeatDelay_ = 1.0f;
    float previewRepeatTimer_ = 0.0f;
};

}
