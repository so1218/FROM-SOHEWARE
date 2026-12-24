#include "pch.h"
#include "ParticleEditor.h"
#include "EditorWindowName.h"
#include "EditorGui.h"
#include "TextureManager.h"
#include "ParticleEmitter.h"
#include "ParticleConfigManager.h"
#include "ParticleSystem.h"
#include "Engine.h"
#include "ShaderDescriptorHeap.h"

namespace FS
{

#ifdef ENABLE_IMGUI
namespace
{

constexpr float kTextureButtonSize = 32.0f;

// PropertyBinder::Drawと同じく、項目名を左の列に描き、次の入力欄を右の残りの幅いっぱいに伸ばす
// 戻り値は入力欄に渡すラベルで、項目名は出さずに今までと同じ文字列をIDにする
std::string LeftLabel(const char* label)
{
    std::string displayName = label;
    if (const size_t hiddenStart = displayName.find("##"); hiddenStart != std::string::npos)
    {
        displayName.resize(hiddenStart);
    }

    const ImGuiStyle& style = ImGui::GetStyle();
    const float fontSize = ImGui::GetFontSize();
    const float labelColumnWidth = std::clamp(ImGui::GetContentRegionAvail().x * 0.4f, fontSize * 5.0f, fontSize * 16.0f);
    const float startX = ImGui::GetCursorPosX();

    ImGui::Dummy(ImVec2(labelColumnWidth - style.ItemSpacing.x, ImGui::GetFrameHeight()));
    const ImVec2 labelMin = ImGui::GetItemRectMin();
    const ImVec2 labelMax = ImGui::GetItemRectMax();
    const ImVec2 textSize = ImGui::CalcTextSize(displayName.c_str());
    // 入らない項目名は末尾を「...」にし、マウスを乗せると全文を出す
    ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(),
        ImVec2(labelMin.x, labelMin.y + style.FramePadding.y), labelMax, labelMax.x,
        displayName.c_str(), nullptr, &textSize);
    if (textSize.x > labelMax.x - labelMin.x && ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("%s", displayName.c_str());
    }

    ImGui::SameLine(startX + labelColumnWidth);
    ImGui::SetNextItemWidth(-FLT_MIN);
    return std::string("###") + label;
}

// 閉じたままでも使っている機能が分かるよう、isEnabledを渡すと見出しの行にチェックを置く
bool ModuleHeader(const char* label, bool* isEnabled, ImGuiTreeNodeFlags flags = 0)
{
    if (!isEnabled)
    {
        ImGui::PushStyleColor(ImGuiCol_Header, EditorGui::kSectionHeaderColor);
        const bool isPlainOpen = ImGui::CollapsingHeader(label, flags);
        ImGui::PopStyleColor();
        return isPlainOpen;
    }

    ImGui::PushID(label);
    // 見出しの文字は描かず、チェックと名前を上に重ねる
    ImGui::PushStyleColor(ImGuiCol_Header, EditorGui::kSectionHeaderColor);
    const bool isOpen = ImGui::CollapsingHeader("##Header", flags | ImGuiTreeNodeFlags_AllowOverlap);
    ImGui::PopStyleColor();
    const ImVec2 headerMin = ImGui::GetItemRectMin();
    ImGui::SetCursorScreenPos(ImVec2(headerMin.x + ImGui::GetTreeNodeToLabelSpacing(), headerMin.y));
    ImGui::Checkbox("##Enabled", isEnabled);
    ImGui::SetItemTooltip("この機能を使う");
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    if (*isEnabled)
    {
        ImGui::TextUnformatted(label);
    }
    else
    {
        // 使っていない機能は名前を薄くし、閉じたままでも分かるようにする
        ImGui::TextDisabled("%s", label);
    }
    ImGui::PopID();
    return isOpen;
}

bool ColorEditUint32(const char* label, unsigned int& color)
{
    Vector4 colorVector = Math::Uint32ToColorVector(color);
    if (!ImGui::ColorEdit4(LeftLabel(label).c_str(), &colorVector.x))
    {
        return false;
    }
    color = Math::ColorVectorToUint32(colorVector);
    return true;
}

}
#endif

ParticleEditor::ParticleEditor(ParticleSystem* particleSystem, Engine* engine)
    : engine_(engine), particleSystem_(particleSystem)
{
}

void ParticleEditor::ShowEditor(bool* isOpen)
{
#ifdef ENABLE_IMGUI
    UpdatePreview();

    if (!isOpen || !*isOpen)
    {
        return;
    }

    if (ImGui::Begin(EditorWindowName::kParticleEditor, isOpen))
    {
        const std::string presetName = DrawPresetSelector();
        if (!presetName.empty())
        {
            BeginTracking(presetName);
            DrawPresetButtons(presetName);
            DrawPreviewSettings();

            ParticleDefinition& definition = particleSystem_->definitions_.at(presetName);
            ParticleConfig& config = definition.particleConfig;
            // 「強さ」のように同じ名前の項目がほかの機能にもあるので、機能ごとにIDを分ける
            // 出し方、動き、見た目の順に並べる
            ImGui::PushID("General");
            DrawGeneralSettings(config);
            ImGui::PopID();
            ImGui::PushID("Emitter");
            DrawEmitterSettings(definition.emitterConfig, presetName);
            ImGui::PopID();
            ImGui::PushID("Shape");
            DrawShapeModule(config.shape);
            ImGui::PopID();
            ImGui::PushID("Velocity");
            DrawVelocityModule(config.velocity);
            ImGui::PopID();
            ImGui::PushID("Physics");
            DrawPhysicsModule(config.physics);
            ImGui::PopID();
            ImGui::PushID("Noise");
            DrawNoiseModule(config.noise);
            ImGui::PopID();
            ImGui::PushID("Attraction");
            DrawAttractionModule(config.attraction);
            ImGui::PopID();
            ImGui::PushID("Rotation");
            DrawRotationModule(config.rotation);
            ImGui::PopID();
            ImGui::PushID("Size");
            DrawSizeModule(config.sizeOverLifetime);
            ImGui::PopID();
            ImGui::PushID("Color");
            DrawColorModule(config.colorOverLifetime);
            ImGui::PopID();
            ImGui::PushID("Texture");
            DrawTextureModule(config);
            ImGui::PopID();
            ImGui::PushID("Trail");
            DrawTrailModule(config.trail, config);
            ImGui::PopID();

            EndTracking(presetName);
        }
    }

    ImGui::End();
#endif
}

std::vector<std::string> ParticleEditor::GetUnsavedPresetNames() const
{
    return std::vector<std::string>(unsavedPresetNames_.begin(), unsavedPresetNames_.end());
}

void ParticleEditor::SaveChangedPresets()
{
    // 保存すると集まりから外れるので、写してから回す
    for (const std::string& presetName : GetUnsavedPresetNames())
    {
        SavePreset(presetName);
    }
}

void ParticleEditor::RevertChangedPresets()
{
    // 戻すと集まりから外れるので、写してから回す
    for (const std::string& presetName : GetUnsavedPresetNames())
    {
        const auto savedIt = savedDefinitions_.find(presetName);
        if (savedIt == savedDefinitions_.end())
        {
            continue;
        }
        const ParticleDefinition currentDefinition = particleSystem_->definitions_.at(presetName);
        ApplyDefinition(presetName, savedIt->second);
        undoHistory_.push_back({ presetName, currentDefinition, savedIt->second });
        if (undoHistory_.size() > kMaxUndoCount)
        {
            undoHistory_.erase(undoHistory_.begin());
        }
    }
    redoHistory_.clear();
}

void ParticleEditor::Undo()
{
    if (undoHistory_.empty())
    {
        return;
    }
    PresetEdit edit = std::move(undoHistory_.back());
    undoHistory_.pop_back();
    ApplyDefinition(edit.presetName, edit.before);
    redoHistory_.push_back(std::move(edit));
}

void ParticleEditor::Redo()
{
    if (redoHistory_.empty())
    {
        return;
    }
    PresetEdit edit = std::move(redoHistory_.back());
    redoHistory_.pop_back();
    ApplyDefinition(edit.presetName, edit.after);
    undoHistory_.push_back(std::move(edit));
}

void ParticleEditor::BeginTracking(const std::string& presetName)
{
    if (committedPresetName_ == presetName)
    {
        return;
    }
    const ParticleDefinition& definition = particleSystem_->definitions_.at(presetName);
    committedPresetName_ = presetName;
    committedDefinition_ = definition;
    committedJson_ = ParticleConfigManager::MakeDefinitionJson(definition);
    // 中身を変えられるのはこのエディターだけなので、初めて選んだときの中身を保存した状態として覚える
    savedJsons_.try_emplace(presetName, committedJson_);
    savedDefinitions_.try_emplace(presetName, definition);
}

void ParticleEditor::EndTracking(const std::string& presetName)
{
#ifdef ENABLE_IMGUI
    // ドラッグの途中は1回の変更として待ち、離したときにまとめて履歴に入れる
    if (ImGui::IsAnyItemActive())
    {
        return;
    }
#endif
    const ParticleDefinition& definition = particleSystem_->definitions_.at(presetName);
    nlohmann::json currentJson = ParticleConfigManager::MakeDefinitionJson(definition);
    if (currentJson == committedJson_)
    {
        return;
    }

    undoHistory_.push_back({ presetName, committedDefinition_, definition });
    if (undoHistory_.size() > kMaxUndoCount)
    {
        undoHistory_.erase(undoHistory_.begin());
    }
    redoHistory_.clear();

    UpdateUnsavedState(presetName, currentJson);
    committedDefinition_ = definition;
    committedJson_ = std::move(currentJson);
}

void ParticleEditor::ApplyDefinition(const std::string& presetName, const ParticleDefinition& definition)
{
    // 出ている粒はプリセットの中を指しているので、入れ物はそのままで中身だけ入れ替える
    ParticleDefinition& target = particleSystem_->definitions_.at(presetName);
    target = definition;
    target.particleConfig.RefreshResources();
    ApplyEmitterConfigToLiveEmitters(presetName);

    const nlohmann::json currentJson = ParticleConfigManager::MakeDefinitionJson(target);
    UpdateUnsavedState(presetName, currentJson);
    if (committedPresetName_ == presetName)
    {
        committedDefinition_ = target;
        committedJson_ = currentJson;
    }
    // 何が戻ったか見えるように、戻したプリセットを選ぶ
    SelectPreset(presetName);
}

void ParticleEditor::UpdateUnsavedState(const std::string& presetName, const nlohmann::json& currentJson)
{
    const auto savedIt = savedJsons_.find(presetName);
    if (savedIt != savedJsons_.end() && savedIt->second == currentJson)
    {
        unsavedPresetNames_.erase(presetName);
    }
    else
    {
        unsavedPresetNames_.insert(presetName);
    }
}

void ParticleEditor::SavePreset(const std::string& presetName)
{
    if (!particleSystem_->configManager_->SaveParticleDefinitionToJson(presetName))
    {
        return;
    }
    const ParticleDefinition& definition = particleSystem_->definitions_.at(presetName);
    savedJsons_[presetName] = ParticleConfigManager::MakeDefinitionJson(definition);
    savedDefinitions_[presetName] = definition;
    unsavedPresetNames_.erase(presetName);
}

void ParticleEditor::SelectPreset(const std::string& presetName)
{
    const std::vector<std::string> presetNames = particleSystem_->GetPresetNames();
    const auto it = std::find(presetNames.begin(), presetNames.end(), presetName);
    if (it != presetNames.end())
    {
        selectedPresetIndex_ = static_cast<int>(std::distance(presetNames.begin(), it));
    }
}

#ifdef ENABLE_IMGUI

std::string ParticleEditor::DrawPresetSelector()
{
    const std::vector<std::string> presetNames = particleSystem_->GetPresetNames();
    if (presetNames.empty())
    {
        ImGui::TextUnformatted("プリセットがない");
        return {};
    }
    if (selectedPresetIndex_ < 0 || selectedPresetIndex_ >= static_cast<int>(presetNames.size()))
    {
        selectedPresetIndex_ = 0;
    }

    // 保存していないプリセットは、名前の後ろに*を付ける
    auto makeDisplayName = [this](const std::string& presetName)
        {
            return unsavedPresetNames_.contains(presetName) ? presetName + " *" : presetName;
        };

    const std::string& selectedPresetName = presetNames[selectedPresetIndex_];
    if (ImGui::BeginCombo(LeftLabel("プリセット").c_str(), makeDisplayName(selectedPresetName).c_str()))
    {
        for (int presetIndex = 0; presetIndex < static_cast<int>(presetNames.size()); ++presetIndex)
        {
            const bool isSelected = presetIndex == selectedPresetIndex_;
            if (ImGui::Selectable(makeDisplayName(presetNames[presetIndex]).c_str(), isSelected))
            {
                selectedPresetIndex_ = presetIndex;
            }
            if (isSelected)
            {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndCombo();
    }
    return presetNames[selectedPresetIndex_];
}

void ParticleEditor::DrawPresetButtons(const std::string& presetName)
{
    // 何度も押すので、スクロールしなくても見えるプリセットのすぐ下に置く
    const bool isUnsaved = unsavedPresetNames_.contains(presetName);
    ImGui::BeginDisabled(!isUnsaved);
    if (ImGui::Button("保存"))
    {
        SavePreset(presetName);
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s%s.json に書き込む", ParticleSystem::kConfigDirectoryPath, presetName.c_str());

    ImGui::SameLine(0.0f, ImGui::GetFontSize() * 1.5f);
    if (ImGui::Button("プレビュー"))
    {
        StartPreview(presetName);
    }
    ImGui::SetItemTooltip("カメラの前に出して確かめる");
    ImGui::SameLine();
    ImGui::BeginDisabled(previewEmitter_ == nullptr);
    if (ImGui::Button("最初から"))
    {
        previewRepeatTimer_ = 0.0f;
        previewEmitter_->Play();
    }
    ImGui::SameLine();
    if (ImGui::Button("止める"))
    {
        StopPreview();
    }
    ImGui::EndDisabled();

    // プリセットを選び直したら、そのプリセットで出し直す
    if (previewEmitter_ && previewPresetName_ != presetName)
    {
        StartPreview(presetName);
    }
}

void ParticleEditor::DrawPreviewSettings()
{
    if (ImGui::TreeNode("プレビューの設定"))
    {
        ImGui::Checkbox(LeftLabel("カメラの前に付いてくる").c_str(), &isPreviewFollowingCamera_);
        ImGui::DragFloat(LeftLabel("カメラからの距離 (m)").c_str(), &previewDistance_, 0.1f, 0.5f, 100.0f);
        ImGui::Checkbox(LeftLabel("終わったら繰り返す").c_str(), &isPreviewRepeating_);
        ImGui::TreePop();
    }
}

void ParticleEditor::DrawGeneralSettings(ParticleConfig& config)
{
    if (!ModuleHeader("基本", nullptr, ImGuiTreeNodeFlags_DefaultOpen))
    {
        return;
    }

    ImGui::DragFloat(LeftLabel("発光の強さ").c_str(), &config.intensity, 0.1f, 0.0f, 100.0f);

    // BlendModeの初めの3つの並びに合わせる
    const char* blendModeNames[] = { "不透明", "半透明", "加算" };
    int blendModeIndex = static_cast<int>(config.blendMode);
    if (ImGui::Combo(LeftLabel("ブレンドモード").c_str(), &blendModeIndex, blendModeNames, IM_ARRAYSIZE(blendModeNames)))
    {
        config.blendMode = static_cast<BlendMode>(blendModeIndex);
    }
}

void ParticleEditor::DrawEmitterSettings(EmitterConfig& emitterConfig, const std::string& presetName)
{
    if (!ModuleHeader("エミッター", nullptr, ImGuiTreeNodeFlags_DefaultOpen))
    {
        return;
    }

    bool isChanged = false;
    isChanged |= ImGui::DragFloat(LeftLabel("発生間隔 (秒)").c_str(), &emitterConfig.spawnInterval, 0.01f, 0.01f, 60.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    isChanged |= ImGui::DragInt(LeftLabel("1 回の発生数").c_str(), &emitterConfig.amount, 1.0f, 0, 10000);
    isChanged |= ImGui::DragFloat(LeftLabel("寿命 (秒)").c_str(), &emitterConfig.lifetime, 0.01f, 0.0f, 60.0f);
    isChanged |= ImGui::DragFloat(LeftLabel("再生時間 (秒、負で無限)").c_str(), &emitterConfig.duration, 0.01f);
    isChanged |= ImGui::Checkbox(LeftLabel("ループ").c_str(), &emitterConfig.looping);
    isChanged |= ImGui::Checkbox(LeftLabel("作成時に再生").c_str(), &emitterConfig.playOnAwake);

    isChanged |= ImGui::DragFloat3(LeftLabel("位置").c_str(), &emitterConfig.position.x, 0.1f);
    isChanged |= ImGui::DragFloat3(LeftLabel("追従オフセット").c_str(), &emitterConfig.followOffset.x, 0.1f);

    if (isChanged)
    {
        ApplyEmitterConfigToLiveEmitters(presetName);
    }
}

void ParticleEditor::DrawShapeModule(ShapeModule& shape)
{
    // 形の有効のフラグは粒を出すときに見ていないので、チェックは置かない
    if (!ModuleHeader("シェイプ", nullptr))
    {
        return;
    }

    const char* shapeNames[] = { "点", "ボックス", "球" };
    int shapeIndex = static_cast<int>(shape.type);
    if (ImGui::Combo(LeftLabel("形状").c_str(), &shapeIndex, shapeNames, IM_ARRAYSIZE(shapeNames)))
    {
        shape.type = static_cast<ShapeModule::Type>(shapeIndex);
    }

    switch (shape.type)
    {
    case ShapeModule::Type::Box:
        ImGui::DragFloat3(LeftLabel("ボックスのサイズ").c_str(), &shape.boxSize.x, 0.1f);
        break;
    case ShapeModule::Type::Sphere:
        ImGui::DragFloat3(LeftLabel("半径 (軸ごと)").c_str(), &shape.radius.x, 0.1f);
        ImGui::Checkbox(LeftLabel("表面から放出").c_str(), &shape.emitFromEdge);
        break;
    case ShapeModule::Type::Point:
        break;
    }
}

void ParticleEditor::DrawVelocityModule(VelocityModule& velocity)
{
    if (!ModuleHeader("初速", &velocity.enabled))
    {
        return;
    }

    ImGui::DragFloat(LeftLabel("速さ").c_str(), &velocity.speed, 0.01f, 0.0f, 1000.0f);
    ImGui::DragFloat3(LeftLabel("向き").c_str(), &velocity.direction.x, 0.01f);
    ImGui::Checkbox(LeftLabel("ランダムな向き").c_str(), &velocity.randomDirection);
    if (velocity.randomDirection)
    {
        ImGui::SliderFloat(LeftLabel("拡散角度 (度)").c_str(), &velocity.angleRange, 0.0f, 360.0f, "%.0f");
    }
}

void ParticleEditor::DrawPhysicsModule(PhysicsModule& physics)
{
    if (!ModuleHeader("重力と空気抵抗", &physics.enabled))
    {
        return;
    }

    ImGui::DragFloat3(LeftLabel("重力").c_str(), &physics.gravity.x, 0.1f);
    ImGui::DragFloat(LeftLabel("空気抵抗 (1 秒に速さを減らす割合)").c_str(), &physics.drag, 0.001f, 0.0f, 1.0f);
    ImGui::Checkbox(LeftLabel("風の影響を受ける").c_str(), &physics.affectedByWind);
    if (physics.affectedByWind)
    {
        ImGui::DragFloat(LeftLabel("風の影響の強さ").c_str(), &physics.windInfluence, 0.01f, 0.0f, 10.0f);
    }
}

void ParticleEditor::DrawNoiseModule(NoiseModule& noise)
{
    if (!ModuleHeader("ノイズ", &noise.enabled))
    {
        return;
    }

    const char* noiseNames[] = { "Simplex ノイズ", "Curl ノイズ" };
    int noiseIndex = static_cast<int>(noise.type);
    if (ImGui::Combo(LeftLabel("種類").c_str(), &noiseIndex, noiseNames, IM_ARRAYSIZE(noiseNames)))
    {
        noise.type = static_cast<NoiseModule::NoiseType>(noiseIndex);
    }
    ImGui::DragFloat(LeftLabel("強さ").c_str(), &noise.strength, 0.1f, 0.0f, 100.0f);
    ImGui::DragFloat(LeftLabel("周波数").c_str(), &noise.frequency, 0.002f, 0.001f, 0.5f, "%.3f");
    ImGui::DragFloat(LeftLabel("スクロール速度").c_str(), &noise.scrollSpeed, 0.01f, 0.0f, 10.0f);
    if (noise.type == NoiseModule::NoiseType::Simplex)
    {
        ImGui::Checkbox(LeftLabel("軸ごとに分ける").c_str(), &noise.separateAxes);
    }
}

void ParticleEditor::DrawAttractionModule(AttractionModule& attraction)
{
    if (!ModuleHeader("引力", &attraction.enabled))
    {
        return;
    }

    ImGui::DragFloat(LeftLabel("強さ (負で遠ざける)").c_str(), &attraction.strength, 0.1f, -500.0f, 500.0f);
    ImGui::DragFloat3(LeftLabel("ターゲット位置 (追従先が無いとき)").c_str(), &attraction.target.x, 0.1f);
    ImGui::DragFloat3(LeftLabel("追従オフセット").c_str(), &attraction.offset.x, 0.1f);
}

void ParticleEditor::DrawRotationModule(RotationOverLifetimeModule& rotation)
{
    if (!ModuleHeader("回転", &rotation.enabled))
    {
        return;
    }

    ImGui::Checkbox(LeftLabel("ビルボード (カメラに向ける)").c_str(), &rotation.isBillboard);

    EditorGui::SubHeading("初期角度 (度)");
    ImGui::DragFloat3(LeftLabel("最小##StartRotationMin").c_str(), &rotation.minStartRotation.x, 1.0f);
    ImGui::DragFloat3(LeftLabel("最大##StartRotationMax").c_str(), &rotation.maxStartRotation.x, 1.0f);

    EditorGui::SubHeading("角速度 (度/秒)");
    if (rotation.isBillboard)
    {
        ImGui::DragFloat(LeftLabel("最小##AngularVelocityMin").c_str(), &rotation.minAngularVelocity2D, 1.0f);
        ImGui::DragFloat(LeftLabel("最大##AngularVelocityMax").c_str(), &rotation.maxAngularVelocity2D, 1.0f);
    }
    else
    {
        ImGui::DragFloat3(LeftLabel("最小 (軸ごと)##AngularVelocityMin3D").c_str(), &rotation.minAngularVelocity3D.x, 1.0f);
        ImGui::DragFloat3(LeftLabel("最大 (軸ごと)##AngularVelocityMax3D").c_str(), &rotation.maxAngularVelocity3D.x, 1.0f);
    }
}

void ParticleEditor::DrawSizeModule(SizeOverLifetimeModule& size)
{
    if (!ModuleHeader("サイズの変化", &size.enabled))
    {
        return;
    }

    ImGui::DragFloat3(LeftLabel("開始サイズ").c_str(), &size.startScale.x, 0.01f);
    ImGui::DragFloat3(LeftLabel("終了サイズ").c_str(), &size.endScale.x, 0.01f);
    ImGui::Checkbox(LeftLabel("振動させる").c_str(), &size.oscillate);
    if (size.oscillate)
    {
        ImGui::DragFloat(LeftLabel("振動の回数 (寿命のあいだ)").c_str(), &size.frequency, 0.1f, 0.0f, 100.0f);
    }
}

void ParticleEditor::DrawColorModule(ColorOverLifetimeModule& color)
{
    if (!ModuleHeader("色の変化", &color.enabled))
    {
        return;
    }

    ColorEditUint32("開始色", color.startColor);
    ColorEditUint32("終了色", color.endColor);
}

void ParticleEditor::DrawTextureModule(ParticleConfig& config)
{
    // テクスチャの有効のフラグは描くときに見ていないので、チェックは置かない
    if (!ModuleHeader("テクスチャ", nullptr))
    {
        return;
    }
    DrawTexturePalette(config.texture.textureName, config);
}

void ParticleEditor::DrawTrailModule(TrailModule& trail, ParticleConfig& config)
{
    if (!ModuleHeader("トレイル", &trail.enabled))
    {
        return;
    }

    ImGui::DragFloat(LeftLabel("寿命 (秒)").c_str(), &trail.lifetime, 0.1f, 0.1f, 5.0f);
    ImGui::DragFloat(LeftLabel("頂点の最小間隔").c_str(), &trail.minVertexDistance, 0.01f, 0.01f, 10.0f);
    const char* alignmentNames[] = { "カメラに向ける", "粒の回転に合わせる" };
    int alignmentIndex = static_cast<int>(trail.alignment);
    if (ImGui::Combo(LeftLabel("向き").c_str(), &alignmentIndex, alignmentNames, IM_ARRAYSIZE(alignmentNames)))
    {
        trail.alignment = static_cast<TrailAlignment>(alignmentIndex);
    }

    EditorGui::SubHeading("幅");
    ImGui::DragFloat(LeftLabel("幅").c_str(), &trail.width, 0.1f, 0.1f, 10.0f);
    ImGui::DragFloat(LeftLabel("先端の幅の倍率").c_str(), &trail.headWidthScale, 0.01f, 0.0f, 5.0f);
    ImGui::DragFloat(LeftLabel("末尾の幅の倍率").c_str(), &trail.tailWidthScale, 0.01f, 0.0f, 5.0f);

    EditorGui::SubHeading("色");
    ImGui::ColorEdit4(LeftLabel("根元の色").c_str(), &trail.startColor.x);
    ImGui::ColorEdit4(LeftLabel("先端の色").c_str(), &trail.endColor.x);
    ImGui::DragFloat(LeftLabel("発光の強さ").c_str(), &trail.emissiveIntensity, 0.1f, 0.0f, 100.0f);

    EditorGui::SubHeading("ジッター");
    const char* jitterNames[] = { "なめらか", "ランダム" };
    int jitterIndex = static_cast<int>(trail.jitterMode);
    if (ImGui::Combo(LeftLabel("種類").c_str(), &jitterIndex, jitterNames, IM_ARRAYSIZE(jitterNames)))
    {
        trail.jitterMode = static_cast<JitterMode>(jitterIndex);
    }
    ImGui::DragFloat(LeftLabel("強さ").c_str(), &trail.jitterStrength, 0.1f, 0.0f, 50.0f);
    ImGui::DragFloat(LeftLabel("周波数").c_str(), &trail.jitterFrequency, 0.1f, 0.1f, 100.0f);
    ImGui::DragFloat(LeftLabel("速度").c_str(), &trail.jitterSpeed, 0.1f, 0.0f, 100.0f);
    ImGui::DragFloat(LeftLabel("位相").c_str(), &trail.jitterPhase, 0.01f, -10.0f, 10.0f);

    EditorGui::SubHeading("テクスチャ");
    DrawTexturePalette(trail.textureName, config);
}

void ParticleEditor::DrawTexturePalette(std::string& currentTextureName, ParticleConfig& config)
{
    const auto& allTextures = TextureManager::GetInstance().GetAllTextures();
    const ImGuiStyle& style = ImGui::GetStyle();
    // 右端に入りきらない絵は次の行に送る
    const float rightEdge = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;

    ImGui::PushID(&currentTextureName);
    for (size_t textureIndex = 0; textureIndex < allTextures.size(); ++textureIndex)
    {
        const auto& texture = allTextures[textureIndex];
        if (texture.type != TextureType::Particle)
        {
            continue;
        }

        const ImTextureID textureId = static_cast<ImTextureID>(engine_->GetShaderDescriptorHeap()->GetGPUHandle(texture.handle).ptr);
        const bool isSelected = currentTextureName == texture.name;

        ImGui::PushID(static_cast<int>(textureIndex));
        // 選んでいる絵は、ゲーム画面で選んだ物と同じ色の枠で囲む
        ImGui::PushStyleColor(ImGuiCol_Button, isSelected ? EditorGui::kSelectionColor : ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
        if (ImGui::ImageButton("Texture", textureId, ImVec2(kTextureButtonSize, kTextureButtonSize)))
        {
            currentTextureName = texture.name;
            config.RefreshResources();
        }
        ImGui::PopStyleColor();

        if (ImGui::BeginItemTooltip())
        {
            ImGui::TextUnformatted(texture.name.c_str());
            ImGui::Image(textureId, ImVec2(kTextureButtonSize * 4.0f, kTextureButtonSize * 4.0f));
            ImGui::EndTooltip();
        }
        ImGui::PopID();

        const float nextButtonRight = ImGui::GetItemRectMax().x + style.ItemSpacing.x + kTextureButtonSize + style.FramePadding.x * 2.0f;
        if (nextButtonRight < rightEdge)
        {
            ImGui::SameLine();
        }
    }
    ImGui::NewLine();
    ImGui::PopID();
}

#endif

void ParticleEditor::ApplyEmitterConfigToLiveEmitters(const std::string& presetName)
{
    const auto& emitterConfig = particleSystem_->definitions_.at(presetName).emitterConfig;

    for (auto& emitter : particleSystem_->emitters_)
    {
        if (emitter->presetName_ == presetName)
        {
            // プレビューは置いた場所のまま見たいので、位置だけは変えない
            if (emitter.get() != previewEmitter_)
            {
                emitter->position_ = emitterConfig.position;
            }
            emitter->spawnInterval_ = emitterConfig.spawnInterval;
            emitter->lifetime_ = emitterConfig.lifetime;
            emitter->amount_ = emitterConfig.amount;
            emitter->duration_ = emitterConfig.duration;
            emitter->followOffset_ = emitterConfig.followOffset;

            // ループにしたら、止まっていたものも再生し直す
            bool wasStopped = !emitter->isPlaying_;
            emitter->isLooping_ = emitterConfig.looping;
            if (wasStopped && emitter->isLooping_)
            {
                emitter->Play();
            }
        }
    }
}

void ParticleEditor::StartPreview(const std::string& presetName)
{
    StopPreview();
    previewEmitter_ = particleSystem_->SpawnEmitter(presetName);
    if (!previewEmitter_)
    {
        return;
    }
    previewPresetName_ = presetName;
    previewRepeatTimer_ = 0.0f;
    previewEmitter_->SetPosition(CalculatePreviewPosition());
    previewEmitter_->Play();
}

void ParticleEditor::StopPreview()
{
    // 出た粒は寿命まで残り、エミッターだけ次の更新で消える
    if (previewEmitter_)
    {
        previewEmitter_->Destroy();
        previewEmitter_ = nullptr;
    }
    previewPresetName_.clear();
}

void ParticleEditor::UpdatePreview()
{
#ifdef ENABLE_IMGUI
    if (!previewEmitter_)
    {
        return;
    }

    if (isPreviewFollowingCamera_)
    {
        previewEmitter_->SetPosition(CalculatePreviewPosition());
    }

    // ループしないエフェクトは、前の粒が消えるのを少し待ってから出し直し、何度でも見られるようにする
    if (isPreviewRepeating_ && !previewEmitter_->isPlaying_)
    {
        previewRepeatTimer_ += ImGui::GetIO().DeltaTime;
        if (previewRepeatTimer_ >= previewRepeatDelay_)
        {
            previewRepeatTimer_ = 0.0f;
            previewEmitter_->Play();
        }
    }
#endif
}

Vector3 ParticleEditor::CalculatePreviewPosition() const
{
    // ビュー行列の逆がカメラの位置と向きなので、そこから前に出した位置
    const Matrix4x4 cameraMatrix = Matrix4x4::Inverse(engine_->GetViewMatrix());
    const Vector3 cameraPosition = { cameraMatrix.m[3][0], cameraMatrix.m[3][1], cameraMatrix.m[3][2] };
    const Vector3 forward = Vector3(cameraMatrix.m[2][0], cameraMatrix.m[2][1], cameraMatrix.m[2][2]).Normalize();
    return cameraPosition + forward * previewDistance_;
}

}
