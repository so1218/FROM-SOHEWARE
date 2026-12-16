#pragma once
#include "Vector3.h"

namespace FS
{

class Engine;
class ParticleSystem;
class ParticleEmitter;

/// パーティクルのプリセットを編集し、保存とプレビューをする
class ParticleEditor
{
public:
    ParticleEditor(ParticleSystem* system, Engine* engine);

    void ShowEditor();

    /// 同じプリセットの出ているエミッターに、エミッターの設定を入れ直す
    void ApplyEmitterConfigToLiveEmitters(const std::string& presetName);

    void ResetSelection() {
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
