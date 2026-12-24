#pragma once
#include "ParticleDefinition.h"

namespace FS
{

class Engine;
class ParticleSystem;
class ParticleEmitter;

/// パーティクルのプリセットを編集し、保存とプレビューをする
/// 保存していない変更と元に戻す履歴は、プリセットの中身をJSONにして比べて決める
class ParticleEditor
{
public:
    ParticleEditor(ParticleSystem* particleSystem, Engine* engine);

    /// isOpenがtrueのあいだエディターのウィンドウを出し、プレビューは閉じていても動かし続ける
    void ShowEditor(bool* isOpen);

    /// 同じプリセットの出ているエミッターに、エミッターの設定を入れ直す
    void ApplyEmitterConfigToLiveEmitters(const std::string& presetName);

    void ResetSelection() { selectedPresetIndex_ = 0; }
    /// シーンを作り直したなどで、全エミッターが消えたときに呼ぶ
    void OnEmittersCleared() { previewEmitter_ = nullptr; }

    // 保存
    /// 変えてから保存していないプリセットの名前
    std::vector<std::string> GetUnsavedPresetNames() const;
    /// 変えたプリセットをすべて保存する
    void SaveChangedPresets();

    // 元に戻す
    bool CanUndo() const { return !undoHistory_.empty(); }
    bool CanRedo() const { return !redoHistory_.empty(); }
    void Undo();
    void Redo();

private:
    /// 元に戻す1回分で、変える前と変えた後のプリセット全体
    struct PresetEdit
    {
        std::string presetName;
        ParticleDefinition before;
        ParticleDefinition after;
    };

    // 上の欄
    /// プリセットを選ぶ欄を出し、選んでいるプリセットの名前を返す
    std::string DrawPresetSelector();
    /// 保存とプレビューのボタン
    void DrawPresetButtons(const std::string& presetName);
    void DrawPreviewSettings();

    // 設定の欄
    void DrawGeneralSettings(ParticleConfig& config);
    /// 変えたら、同じプリセットの出ているエミッターにも入れ直す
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
    /// パーティクル用のテクスチャを並べ、押したものをcurrentTextureNameに入れる
    void DrawTexturePalette(std::string& currentTextureName, ParticleConfig& config);

    // 保存していない変更と元に戻す履歴
    /// 選んだプリセットを描く前に、比べる元の中身を覚える
    void BeginTracking(const std::string& presetName);
    /// 描いたあと、触っている項目がなくなったら、変わった分を元に戻す履歴に入れる
    void EndTracking(const std::string& presetName);
    /// 元に戻すとやり直すで、プリセットの中身を入れ替えて出ている粒にも伝える
    void ApplyDefinition(const std::string& presetName, const ParticleDefinition& definition);
    void UpdateUnsavedState(const std::string& presetName, const nlohmann::json& currentJson);
    void SavePreset(const std::string& presetName);
    void SelectPreset(const std::string& presetName);

    // プレビュー
    /// 選んでいるプリセットを、シーンに登録しなくてもカメラの前に出して確かめる
    void StartPreview(const std::string& presetName);
    void StopPreview();
    void UpdatePreview();
    Vector3 CalculatePreviewPosition() const;

    Engine* engine_;
    ParticleSystem* particleSystem_;

    int selectedPresetIndex_ = 0;

    // 保存していない変更
    /// 最後に読み込んだか保存したときのJSONで、選んだことのあるプリセットだけ持つ
    std::map<std::string, nlohmann::json> savedJsons_;
    std::set<std::string> unsavedPresetNames_;

    // 元に戻す履歴
    std::vector<PresetEdit> undoHistory_;
    std::vector<PresetEdit> redoHistory_;
    static constexpr size_t kMaxUndoCount = 100;
    /// 選んでいるプリセットの、最後に履歴へ入れたときの中身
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
