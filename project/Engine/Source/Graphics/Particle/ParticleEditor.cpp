#include "pch.h"
#include "ParticleEditor.h"
#include "EditorWindowName.h"
#include "imGuiManager.h"
#include "TextureManager.h"
#include "ParticleEmitter.h"
#include "ParticleConfigManager.h"
#include "ParticleSystem.h"
#include "Engine.h"
#include "ShaderDescriptorHeap.h"

namespace FS
{

namespace
{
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
}

ParticleEditor::ParticleEditor(ParticleSystem* particleSystem, Engine* engine)
    : particleSystem_(particleSystem), engine_(engine)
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
        const std::string selectedPresetName = DrawPresetSelector();
        if (!selectedPresetName.empty())
        {
            ImGui::Separator();
            DrawPreviewControls(selectedPresetName);
            ImGui::Separator();

            ParticleDefinition& definition = particleSystem_->definitions_[selectedPresetName];
            DrawBasicSettings(definition.particleConfig);
            DrawEmitterSettings(definition.emitterConfig, selectedPresetName);
            DrawParticleModules(definition.particleConfig);
        }
    }

    ImGui::End();
#endif
}

#ifdef ENABLE_IMGUI

std::string ParticleEditor::DrawPresetSelector()
{
    std::vector<std::string> presetNameStrings;
    for (const auto& [name, definition] : particleSystem_->definitions_)
    {
        presetNameStrings.push_back(name);
    }
    std::vector<const char*> presetNames;
    for (const auto& name : presetNameStrings)
    {
        presetNames.push_back(name.c_str());
    }

    if (presetNames.empty())
    {
        ImGui::Text("利用可能なプリセットがない");
        return {};
    }

    if (selectedPresetIndex_ >= presetNames.size())
    {
        selectedPresetIndex_ = 0;
    }

    ImGui::Combo(LeftLabel("プリセット").c_str(), &selectedPresetIndex_, presetNames.data(), static_cast<int>(presetNames.size()));

    const std::string& selectedPresetName = presetNameStrings[selectedPresetIndex_];

    // 何度も押すので、スクロールしなくても見えるプリセットのすぐ下に置く
    if (ImGui::Button("セーブ"))
    {
        particleSystem_->configManager_->SaveParticleDefinitionToJson(selectedPresetName);
        saveMessageTimer_ = 3.0f;
    }
    if (saveMessageTimer_ > 0.0f)
    {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.5f, 1.0f, 0.5f, 1.0f), "%s.json を保存", selectedPresetName.c_str());
        saveMessageTimer_ -= ImGui::GetIO().DeltaTime;
    }

    return selectedPresetName;
}

void ParticleEditor::DrawParticleTexturePalette(const char* label, std::string& currentTextureName, ParticleConfig& config)
{
    if (ImGui::TreeNode(label))
    {
        const auto& allTextures = TextureManager::GetInstance().GetAllTextures();

        float windowVisibleX2 = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x;
        ImGuiStyle& style = ImGui::GetStyle();

        for (size_t i = 0; i < allTextures.size(); i++)
        {
            const auto& data = allTextures[i];

            if (data.type != TextureType::Particle)
            {
                continue;
            }

            auto gpuHandle = engine_->GetShaderDescriptorHeap()->GetGPUHandle(data.handle);
            ImTextureID textureId = (ImTextureID)gpuHandle.ptr;

            ImGui::PushID(static_cast<int>(i));

            bool isSelected = (currentTextureName == data.name);

            if (isSelected)
            {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1.0f, 1.0f, 0.0f, 1.0f));
            }
            else
            {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.2f, 0.2f, 1.0f));
            }

            if (ImGui::ImageButton("TexBtn", textureId, ImVec2(32, 32),
                ImVec2(0, 0), ImVec2(1, 1), ImVec4(0, 0, 0, 0), ImVec4(1, 1, 1, 1)))
            {
                currentTextureName = data.name;

                config.RefreshResources();
            }

            ImGui::PopStyleColor();

            if (ImGui::IsItemHovered())
            {
                ImGui::BeginTooltip();
                ImGui::Text("%s", data.name.c_str());
                ImGui::Image(textureId, ImVec2(128, 128));
                ImGui::EndTooltip();
            }

            ImGui::PopID();

            float lastButtonX2 = ImGui::GetItemRectMax().x;
            float nextButtonX2 = lastButtonX2 + style.ItemSpacing.x + 32.0f;

            if (nextButtonX2 < windowVisibleX2)
            {
                ImGui::SameLine();
            }
        }
        ImGui::TreePop();
    }
}

void ParticleEditor::DrawBasicSettings(ParticleConfig& config)
{
    if (ImGui::CollapsingHeader("基本設定"))
    {
        ImGui::DragFloat(LeftLabel("発光強度").c_str(), &config.intensity, 0.1f, 0.0f);

        ImGui::Separator();

        const char* blendModeItems[] =
        {
            "None",
            "Normal",
            "Add",
        };

        int currentBlendMode = static_cast<int>(config.blendMode);

        if (ImGui::Combo(LeftLabel("ブレンドモード").c_str(), &currentBlendMode, blendModeItems, IM_ARRAYSIZE(blendModeItems)))
        {
            config.blendMode = static_cast<BlendMode>(currentBlendMode);
        }

    }
}

void ParticleEditor::DrawEmitterSettings(EmitterConfig& emitterConfig, const std::string& selectedPresetName)
{
    if (ImGui::CollapsingHeader("エミッター設定"))
    {
        bool hasValueChanged = false;

        hasValueChanged |= ImGui::DragFloat3(LeftLabel("位置").c_str(), &emitterConfig.position.x, 0.1f);
        ImGui::Separator();
        hasValueChanged |= ImGui::DragFloat3(LeftLabel("追従オフセット").c_str(), &emitterConfig.followOffset.x, 0.1f);

        ImGui::Separator();
        bool isIntervalEdited = ImGui::DragFloat(LeftLabel("発生間隔 (秒)").c_str(), &emitterConfig.spawnInterval, 0.01f);
        hasValueChanged |= isIntervalEdited;
        if (ImGui::IsItemDeactivatedAfterEdit())
        {
            if (emitterConfig.spawnInterval <= 0.01f)
            {
                emitterConfig.spawnInterval = 0.01f;
            }
            hasValueChanged = true;
        }

        if (ImGui::IsItemActive() && isIntervalEdited)
        {
            if (emitterConfig.spawnInterval <= 0.0f)
            {
                hasValueChanged = false;
            }
        }
        hasValueChanged |= ImGui::DragFloat(LeftLabel("生存時間").c_str(), &emitterConfig.lifetime, 0.01f, 0.0f, 10.0f);
        ImGui::Separator();
        hasValueChanged |= ImGui::DragInt(LeftLabel("発生数").c_str(), &emitterConfig.amount, 1, 0);
        ImGui::Separator();
        hasValueChanged |= ImGui::DragFloat(LeftLabel("再生時間").c_str(), &emitterConfig.duration, 0.001f);

        ImGui::Separator();
        hasValueChanged |= ImGui::Checkbox(LeftLabel("ループ").c_str(), &emitterConfig.looping);
        ImGui::Separator();
        hasValueChanged |= ImGui::Checkbox(LeftLabel("生成時に再生").c_str(), &emitterConfig.playOnAwake);

        if (hasValueChanged)
        {
            ApplyEmitterConfigToLiveEmitters(selectedPresetName);
        }
    }
}

void ParticleEditor::DrawParticleModules(ParticleConfig& config)
{
    if (!ImGui::CollapsingHeader("パーティクル設定")) return;

    DrawVelocityModule(config.velocity);
    ImGui::Separator();
    DrawPhysicsModule(config.physics);
    ImGui::Separator();
    DrawRotationModule(config.rotation);
    ImGui::Separator();
    DrawShapeModule(config.shape);
    ImGui::Separator();
    DrawParticleTexturePalette("テクスチャモジュール", config.texture.textureName, config);
    ImGui::Separator();
    DrawColorModule(config.colorOverLifetime);
    ImGui::Separator();
    DrawSizeModule(config.sizeOverLifetime);
    ImGui::Separator();
    DrawAttractionModule(config.attraction);
    ImGui::Separator();
    DrawTrailModule(config.trail, config);
    ImGui::Separator();
    DrawNoiseModule(config.noise);
}

void ParticleEditor::DrawVelocityModule(VelocityModule& velocity)
{
    if (ImGui::TreeNode("初速モジュール"))
    {
        ImGui::Checkbox(LeftLabel("有効##Velocity").c_str(), &velocity.enabled);
        ImGui::DragFloat(LeftLabel("速度").c_str(), &velocity.speed, 0.01f, 0.0f, 1000.0f);
        ImGui::Checkbox(LeftLabel("ランダム方向").c_str(), &velocity.randomDirection);

        if (velocity.randomDirection)
        {
            ImGui::SliderFloat(LeftLabel("拡散角度").c_str(), &velocity.angleRange, 0.0f, 360.0f, "%.0f 度");
        }

        ImGui::DragFloat3(LeftLabel("方向").c_str(), &velocity.direction.x, 0.01f);

        ImGui::TreePop();
    }
}

void ParticleEditor::DrawPhysicsModule(PhysicsModule& physics)
{
    if (ImGui::TreeNode("物理モジュール"))
    {
        ImGui::Checkbox(LeftLabel("有効##Physics").c_str(), &physics.enabled);
        ImGui::DragFloat3(LeftLabel("重力").c_str(), &physics.gravity.x, 0.1f);
        ImGui::DragFloat(LeftLabel("空気抵抗").c_str(), &physics.drag, 0.001f, 0.0f, 1.0f);

        ImGui::Separator();
        ImGui::Checkbox(LeftLabel("風の影響を受ける").c_str(), &physics.affectedByWind);
        if (physics.affectedByWind)
        {
            ImGui::DragFloat(LeftLabel("風の影響度").c_str(), &physics.windInfluence, 0.01f, 0.0f, 10.0f);
        }

        ImGui::TreePop();
    }
}

void ParticleEditor::DrawRotationModule(RotationOverLifetimeModule& rotation)
{
    if (ImGui::TreeNode("回転モジュール"))
    {
        ImGui::Checkbox(LeftLabel("有効##Rotation").c_str(), &rotation.enabled);
        ImGui::Separator();
        ImGui::Checkbox(LeftLabel("ビルボード").c_str(), &rotation.isBillboard);
        ImGui::Separator();

        ImGui::Text("初期角度");
        ImGui::DragFloat3(LeftLabel("最小##StartRotMin").c_str(), &rotation.minStartRotation.x, 1.0f);
        ImGui::DragFloat3(LeftLabel("最大##StartRotMax").c_str(), &rotation.maxStartRotation.x, 1.0f);

        ImGui::Separator();
        ImGui::Text("回転速度");
        if (rotation.isBillboard)
        {
            ImGui::DragFloat(LeftLabel("最小速度 (2D)").c_str(), &rotation.minAngularVelocity2D, 1.0f);
            ImGui::DragFloat(LeftLabel("最大速度 (2D)").c_str(), &rotation.maxAngularVelocity2D, 1.0f);
        }
        else
        {
            ImGui::DragFloat3(LeftLabel("最小速度 (3D)").c_str(), &rotation.minAngularVelocity3D.x, 1.0f);
            ImGui::DragFloat3(LeftLabel("最大速度 (3D)").c_str(), &rotation.maxAngularVelocity3D.x, 1.0f);
        }

        ImGui::TreePop();
    }
}

void ParticleEditor::DrawShapeModule(ShapeModule& shape)
{
    if (ImGui::TreeNode("エミッター形状モジュール"))
    {
        const char* shapeTypes[] = { "点", "ボックス", "球" };
        int currentShapeType = static_cast<int>(shape.type);

        if (ImGui::Combo(LeftLabel("形状タイプ").c_str(), &currentShapeType, shapeTypes, IM_ARRAYSIZE(shapeTypes)))
        {
            shape.type = (ShapeModule::Type)currentShapeType;
        }

        ImGui::Separator();

        switch (shape.type)
        {
        case ShapeModule::Type::Box:
            ImGui::DragFloat3(LeftLabel("ボックスサイズ").c_str(), &shape.boxSize.x, 0.1f);
            break;
        case ShapeModule::Type::Sphere:
            ImGui::DragFloat3(LeftLabel("半径").c_str(), &shape.radius.x, 0.1f);
            ImGui::Checkbox(LeftLabel("縁から放出").c_str(), &shape.emitFromEdge);
            break;
        case ShapeModule::Type::Point:
            break;
        }

        ImGui::TreePop();
    }
}

void ParticleEditor::DrawColorModule(ColorOverLifetimeModule& color)
{
    if (ImGui::TreeNode("生存期間中の色"))
    {
        ImGui::Checkbox(LeftLabel("有効##Color").c_str(), &color.enabled);

        Vector4 startColorVector = Math::Uint32ToColorVector(color.startColor);
        if (ImGui::ColorEdit4(LeftLabel("開始色").c_str(), &startColorVector.x))
        {
            color.startColor = Math::ColorVectorToUint32(startColorVector);
        }

        Vector4 endColorVector = Math::Uint32ToColorVector(color.endColor);
        if (ImGui::ColorEdit4(LeftLabel("終了色").c_str(), &endColorVector.x))
        {
            color.endColor = Math::ColorVectorToUint32(endColorVector);
        }

        ImGui::Separator();

        ImGui::TreePop();
    }
}

void ParticleEditor::DrawSizeModule(SizeOverLifetimeModule& size)
{
    if (ImGui::TreeNode("生存期間中のサイズ"))
    {
        ImGui::Checkbox(LeftLabel("有効##Size").c_str(), &size.enabled);
        ImGui::DragFloat3(LeftLabel("開始サイズ").c_str(), &size.startScale.x, 0.01f);
        ImGui::DragFloat3(LeftLabel("終了サイズ").c_str(), &size.endScale.x, 0.01f);

        ImGui::Separator();
        ImGui::Checkbox(LeftLabel("振動").c_str(), &size.oscillate);
        if (size.oscillate)
        {
            ImGui::DragFloat(LeftLabel("周波数").c_str(), &size.frequency, 0.1f, 0.0f, 100.0f);
        }

        ImGui::TreePop();
    }
}

void ParticleEditor::DrawAttractionModule(AttractionModule& attraction)
{
    if (ImGui::TreeNode("引力モジュール"))
    {
        ImGui::Checkbox(LeftLabel("有効##Attraction").c_str(), &attraction.enabled);

        if (attraction.enabled)
        {
            ImGui::DragFloat(LeftLabel("引力の強さ").c_str(), &attraction.strength, 0.1f, -500.0f, 500.0f);

            ImGui::Separator();
            ImGui::Text("静的ターゲット (ターゲット未設定時)");
            ImGui::DragFloat3(LeftLabel("座標##AttractionTarget").c_str(), &attraction.target.x, 0.1f);

            ImGui::Separator();
            ImGui::Text("動的ターゲット (SetTargetToFollow使用時)");
            ImGui::DragFloat3(LeftLabel("オフセット##AttractionOffset").c_str(), &attraction.offset.x, 0.1f);
        }
        ImGui::TreePop();
    }
}

void ParticleEditor::DrawTrailModule(TrailModule& trail, ParticleConfig& config)
{
    if (ImGui::TreeNode("トレイルモジュール"))
    {
        ImGui::Checkbox(LeftLabel("有効##Trail").c_str(), &trail.enabled);

        if (trail.enabled)
        {
            ImGui::DragFloat(LeftLabel("太さ").c_str(), &trail.width, 0.1f, 0.1f, 10.0f);
            ImGui::DragFloat(LeftLabel("発光強度").c_str(), &trail.emissiveIntensity, 0.1f, 0.0f, 100.0f);
            ImGui::DragFloat(LeftLabel("寿命").c_str(), &trail.lifetime, 0.1f, 0.1f, 5.0f);
            ImGui::DragFloat(LeftLabel("最小頂点距離").c_str(), &trail.minVertexDistance, 0.01f, 0.01f, 10.0f);

            ImGui::Separator();

            DrawParticleTexturePalette("トレイルテクスチャ選択", trail.textureName, config);

            ImGui::Separator();

            const char* jitterModes[] = { "滑らか", "ランダム" };
            int currentJitter = static_cast<int>(trail.jitterMode);
            if (ImGui::Combo(LeftLabel("揺れタイプ").c_str(), &currentJitter, jitterModes, IM_ARRAYSIZE(jitterModes)))
            {
                trail.jitterMode = static_cast<JitterMode>(currentJitter);
            }

            ImGui::Text("ジッター (形状変形)");
            ImGui::DragFloat(LeftLabel("強さ").c_str(), &trail.jitterStrength, 0.1f, 0.0f, 50.0f);
            ImGui::DragFloat(LeftLabel("周波数").c_str(), &trail.jitterFrequency, 0.1f, 0.1f, 100.0f);
            ImGui::DragFloat(LeftLabel("変動速度").c_str(), &trail.jitterSpeed, 0.1f, 0.0f, 100.0f);
            ImGui::DragFloat(LeftLabel("位相 (位置ずらし)").c_str(), &trail.jitterPhase, 0.01f, -10.0f, 10.0f);

            ImGui::Separator();

            ImGui::Text("太さの変化");
            ImGui::DragFloat(LeftLabel("先端スケール").c_str(), &trail.headWidthScale, 0.01f, 0.0f, 5.0f);
            ImGui::DragFloat(LeftLabel("末尾スケール").c_str(), &trail.tailWidthScale, 0.01f, 0.0f, 5.0f);

            ImGui::Separator();

            const char* alignModes[] = { "カメラ向き", "回転追従" };
            int currentAlign = static_cast<int>(trail.alignment);
            if (ImGui::Combo(LeftLabel("向きの制御").c_str(), &currentAlign, alignModes, IM_ARRAYSIZE(alignModes)))
            {
                trail.alignment = static_cast<TrailAlignment>(currentAlign);
            }

            ImGui::Separator();

            ImGui::Text("カラー推移");
            ImGui::ColorEdit4(LeftLabel("開始色 (根元)").c_str(), &trail.startColor.x);
            ImGui::ColorEdit4(LeftLabel("終了色 (先端)").c_str(), &trail.endColor.x);
        }

        ImGui::TreePop();
    }
}

void ParticleEditor::DrawNoiseModule(NoiseModule& noise)
{
    if (ImGui::TreeNode("ノイズモジュール"))
    {
        ImGui::Checkbox(LeftLabel("有効##Noise").c_str(), &noise.enabled);
        if (noise.enabled)
        {
            const char* typeNames[] = { "Simplex", "Curl " };
            int currentType = static_cast<int>(noise.type);
            if (ImGui::Combo(LeftLabel("タイプ").c_str(), &currentType, typeNames, IM_ARRAYSIZE(typeNames)))
            {
                noise.type = static_cast<NoiseModule::NoiseType>(currentType);
            }

            ImGui::DragFloat(LeftLabel("強度").c_str(), &noise.strength, 0.1f, 0.0f, 100.0f);

            ImGui::DragFloat(LeftLabel("周波数").c_str(), &noise.frequency, 0.002f, 0.001f, 0.5f, "%.3f");
            ImGui::DragFloat(LeftLabel("スクロール速度").c_str(), &noise.scrollSpeed, 0.01f, 0.0f, 10.0f);

            if (noise.type == NoiseModule::NoiseType::Simplex)
            {
                ImGui::Checkbox(LeftLabel("XYZ軸で分離").c_str(), &noise.separateAxes);
            }
        }

        ImGui::TreePop();
    }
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

void ParticleEditor::DrawPreviewControls(const std::string& presetName)
{
#ifdef ENABLE_IMGUI
    if (ImGui::Button("プレビュー"))
    {
        StartPreview(presetName);
    }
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

    if (ImGui::TreeNode("プレビューの設定"))
    {
        ImGui::Checkbox(LeftLabel("カメラの前に付いてくる").c_str(), &isPreviewFollowingCamera_);
        ImGui::DragFloat(LeftLabel("カメラからの距離 (m)").c_str(), &previewDistance_, 0.1f, 0.5f, 100.0f);
        ImGui::Checkbox(LeftLabel("終わったら繰り返す").c_str(), &isPreviewRepeating_);
        ImGui::TreePop();
    }
#endif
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
