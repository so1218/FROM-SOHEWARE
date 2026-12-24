#pragma once
#include "ParticleDefinition.h"

namespace FS
{

class Engine;
class ParticleSystem;
class ParticleEmitter;

/// パーティクルのプリセットを編集し、保存とプレビューをする
class ParticleEditor
{
public:
    ParticleEditor(ParticleSystem* particleSystem, Engine* engine);

    /// プレビューはisOpenがfalseでも動かし続ける
    void ShowEditor(bool* isOpen);

    void ApplyEmitterConfigToLiveEmitters(const std::string& presetName);

    void ResetSelection() { selectedPresetIndex_ = 0; }
    /// シーンを作り直したなどで、全エミッターが消えたときに呼ぶ
    void OnEmittersCleared() { previewEmitter_ = nullptr; }

    // 保存
    std::vector<std::string> GetUnsavedPresetNames() const;
    void SaveChangedPresets();
    /// 戻したプリセットは元に戻す履歴に入るので、Ctrl+Zで取り消せる
    void RevertChangedPresets();

    // 元に戻す
    bool CanUndo() const { return !undoHistory_.empty(); }
    bool CanRedo() const { return !redoHistory_.empty(); }
    void Undo();
    void Redo();

private:
    struct PresetEdit
    {
        std::string presetName;
        ParticleDefinition before;
        ParticleDefinition after;
    };

    // 上の欄
    /// 選んでいるプリセットの名前を返し、プリセットが1つも無ければ空を返す
    std::string DrawPresetSelector();
    void DrawPresetButtons(const std::string& presetName);
    void DrawPreviewSettings();

    // 設定の欄
    void DrawGeneralSettings(ParticleConfig& config);
    /// 変えたら、出ているエミッターにも入れ直す
    void DrawEmitterSettings(EmitterConfig& emitterConfig, const std::string& presetName);
    void DrawShapeModule(ShapeModule& shape);
    void DrawVelocityModule(VelocityModule& velocity);
    void DrawPhysicsModule(PhysicsModule& physics);
    void DrawNoiseModule(NoiseModule& noise);
    void DrawAttractionModule(AttractionModule& attraction);
    void DrawRotationModule(RotationOverLifetimeModule& rotation);
    void DrawSizeModule(SizeOverLifetimeModule& size);
    void DrawColorModule(ColorOverLifetimeModule& color);
    void DrawTextureModule(ParticleConfig& config);
    void DrawTrailModule(TrailModule& trail, ParticleConfig& config);
    /// 押した絵の名前をcurrentTextureNameに入れる
    void DrawTexturePalette(std::string& currentTextureName, ParticleConfig& config);

    // 保存していない変更と元に戻す履歴
    /// 選んだプリセットの項目を描く前に呼ぶ
    void BeginTracking(const std::string& presetName);
    /// 項目を描いたあとに呼び、ドラッグを離したところで変わった分を履歴に入れる
    void EndTracking(const std::string& presetName);
    /// 出ている粒にもすぐ伝わる
    void ApplyDefinition(const std::string& presetName, const ParticleDefinition& definition);
    void UpdateUnsavedState(const std::string& presetName, const nlohmann::json& currentJson);
    void SavePreset(const std::string& presetName);
    void SelectPreset(const std::string& presetName);

    // プレビュー
    /// シーンに置かなくても、カメラの前に出して確かめる
    void StartPreview(const std::string& presetName);
    void StopPreview();
    void UpdatePreview();
    Vector3 CalculatePreviewPosition() const;

    Engine* engine_;
    ParticleSystem* particleSystem_;

    int selectedPresetIndex_ = 0;

    // 保存していない変更
    /// 最後に読み込んだか保存したときの中身で、選んだことのあるプリセットだけ持つ
    std::map<std::string, nlohmann::json> savedJsons_;
    std::map<std::string, ParticleDefinition> savedDefinitions_;
    std::set<std::string> unsavedPresetNames_;

    // 元に戻す履歴
    std::vector<PresetEdit> undoHistory_;
    std::vector<PresetEdit> redoHistory_;
    static constexpr size_t kMaxUndoCount = 100;
    /// 最後に履歴へ入れたときの中身
    std::string committedPresetName_;
    ParticleDefinition committedDefinition_;
    nlohmann::json committedJson_;

    // プレビュー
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
