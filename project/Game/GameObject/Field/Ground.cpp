#include "pch.h"
#include "Ground.h"
#include "EditorGui.h"
#include "Inspector.h"
#include "ImGuiManager.h"
#include "PostEffectManager.h"

using namespace FS;

Ground::Ground(Engine* engine, const std::string& groupName) : GameObject()
{
    engine_ = engine;

    // 保存したハイトマップがあれば、Initializeで読み直される
    terrain_ = std::make_unique<FS::Terrain>(engine_);
    terrain_->LoadFromHeightmap("noise_39", 1.0f);

    binder_ = std::make_unique<PropertyBinder>(engine_, groupName);
    interactionSystem_ = std::make_unique<WorldInteractionSystem>(engine_);
}

void Ground::Initialize()
{
    BindTerrain();

    interactionSystem_->Initialize();
    interactionSystem_->SetTerrain(terrain_.get());
}

void Ground::Update()
{
    interactionSystem_->Update();

    // 高さの霧を、この地形に沿わせる
    if (PostEffectManager* postEffectManager = engine_->GetPostEffectManager())
    {
        postEffectManager->GetVolumetricFogPass()->SubmitGroundTerrain(*terrain_);
    }
}

void Ground::Draw()
{
    terrain_->Draw();
    interactionSystem_->Draw();
}

void Ground::DebugGui()
{
    if (Inspector::Begin(InspectorCategory::kEnvironment, "地面", binder_.get(), this))
    {
        DrawTerrainEditor();
        Inspector::End();
    }

    interactionSystem_->DebugGui();
}

void Ground::BindTerrain()
{
    Terrain* terrain = terrain_.get();
    auto onShapeChanged = [terrain]() { terrain->MarkShapeChanged(); };

    binder_->Bind("Terrain_Position", &terrain->GetPosition(), { 0.0f, 0.0f, 0.0f }, 1.0f, onShapeChanged);
    binder_->BindTexture("Terrain_Heightmap", terrain->GetHeightmapNamePointer(), terrain->GetHeightmapHandlePointer(), "white1x1", TextureType::Noise,
        [terrain]()
        {
            terrain->LoadFromHeightmap(terrain->GetHeightmapName(), terrain->GetParams().cellSize);
        });
    binder_->Bind("Terrain_MaxHeight", &terrain->GetParams().maxHeight, 20.0f, 0.1f, 0.0f, 500.0f, onShapeChanged);

    TerrainMaterial& material = terrain->GetMaterial();
    TerrainMaterialData* data = material.data;

    binder_->BindTexture("Terrain_AlbedoMap", &material.albedoMapName, &material.albedoMapHandle, "white1x1", TextureType::Albedo);
    binder_->BindColor("Terrain_Color", &data->color, { 1.0f, 1.0f, 1.0f, 1.0f });
    binder_->Bind("Terrain_Roughness", &data->roughness, 1.0f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Terrain_Metalness", &data->metalness, 0.0f, 0.01f, 0.0f, 1.0f);
    binder_->BindTexture("Terrain_EnvMapTex", &material.environmentMapName, &material.environmentMapHandle, "pureSky", TextureType::CubeMap);
    binder_->Bind("Terrain_EnvMapInt", &data->environmentMapIntensity, 0.5f, 0.01f, 0.0f, 10.0f);
    binder_->Bind("Terrain_Emissive", &data->emissiveIntensity, 1.0f, 0.1f, 0.0f, 100.0f);

    binder_->BindBool("Terrain_AddShadow", &data->addShadow, true);
    binder_->Bind("Terrain_ShadowDens", &data->shadowDensity, 0.8f, 0.01f, 0.0f, 0.99f);
    binder_->Bind("Terrain_ShadowEnv", &data->shadowEnvStrength, 0.0f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Terrain_ShadowBias", &data->shadowBias, 0.0005f, 0.0001f, 0.0f, 0.1f);
    binder_->Bind("Terrain_ShadowNormalBias", &data->shadowNormalBias, 0.0f, 0.001f, 0.0f, 1.0f);
    binder_->Bind("Terrain_ShadowSoft", &data->shadowSoftness, 0.0f, 0.01f, 0.0f, 5.0f);

    binder_->BindBool("Terrain_NormEnable", &data->enableNormalMap, false);
    binder_->BindTexture("Terrain_NormalMapTex", &material.normalMapName, &material.normalMapHandle, "normal_01", TextureType::Normal);
    binder_->Bind("Terrain_NormTile", &data->normalTiling, 1.0f, 0.1f, 0.1f, 100.0f);
    binder_->Bind("Terrain_NormInten", &data->normalIntensity, 1.0f, 0.01f, 0.0f, 10.0f);

    binder_->Bind("Terrain_Wetness", &data->wetness, 0.0f, 0.01f, 0.0f, 1.0f);
    binder_->BindTexture("Terrain_RippleMap", &material.rippleMapName, &material.rippleMapHandle, "normal_31", TextureType::Normal);
    binder_->Bind("Terrain_RippleScale", &data->rippleScale, 0.4f, 0.01f, 0.01f, 50.0f);
    binder_->Bind("Terrain_RippleStren", &data->rippleStrength, 10.0f, 0.1f, 0.0f, 50.0f);
    binder_->Bind("Terrain_RippleSize", &data->rippleSize, 0.0f, 0.01f, 0.0f, 10.0f);
    binder_->Bind("Terrain_RippleSpeed", &data->rippleSpeed, 0.4f, 0.01f, 0.0f, 20.0f);
    binder_->Bind("Terrain_RippleFreq", &data->rippleFrequency, 6.0f, 0.1f, 0.01f, 20.0f);
}

void Ground::DrawTerrainEditor()
{
    const TerrainMaterialData* data = terrain_->GetMaterial().data;

    if (EditorGui::Section("形", ImGuiTreeNodeFlags_DefaultOpen))
    {
        binder_->Draw("Terrain_Position", "位置");
        binder_->Draw("Terrain_Heightmap", "ハイトマップ");
        binder_->Draw("Terrain_MaxHeight", "一番高い所の高さ");
    }

    if (EditorGui::Section("質感", ImGuiTreeNodeFlags_DefaultOpen))
    {
        binder_->Draw("Terrain_AlbedoMap", "テクスチャ");
        binder_->Draw("Terrain_Color", "色");
        binder_->Draw("Terrain_Roughness", "粗さ");
        binder_->Draw("Terrain_Metalness", "金属らしさ");
        binder_->Draw("Terrain_EnvMapTex", "環境マップ");
        binder_->Draw("Terrain_EnvMapInt", "環境マップの強さ");
        binder_->Draw("Terrain_Emissive", "自分で光る強さ");

        EditorGui::SubHeading("法線マップ");
        binder_->Draw("Terrain_NormEnable", "使う");
        if (data->enableNormalMap != 0)
        {
            binder_->Draw("Terrain_NormalMapTex", "テクスチャ");
            binder_->Draw("Terrain_NormTile", "繰り返す回数");
            binder_->Draw("Terrain_NormInten", "凹凸の強さ");
        }
    }

    if (EditorGui::Section("影"))
    {
        binder_->Draw("Terrain_AddShadow", "影を受ける");
        if (data->addShadow != 0)
        {
            binder_->Draw("Terrain_ShadowDens", "影の濃さ");
            binder_->Draw("Terrain_ShadowEnv", "影の中で環境光を弱める割合");
            binder_->Draw("Terrain_ShadowBias", "深度のバイアス");
            binder_->Draw("Terrain_ShadowNormalBias", "法線方向のバイアス");
            binder_->Draw("Terrain_ShadowSoft", "影の縁の柔らかさ");
        }
    }

    if (EditorGui::Section("雨で濡れる"))
    {
        binder_->Draw("Terrain_Wetness", "濡れ具合");
        EditorGui::SubHeading("雨の波紋");
        binder_->Draw("Terrain_RippleMap", "法線マップ");
        binder_->Draw("Terrain_RippleScale", "細かさ");
        binder_->Draw("Terrain_RippleStren", "凹凸の強さ");
        binder_->Draw("Terrain_RippleSize", "広がる大きさ");
        binder_->Draw("Terrain_RippleSpeed", "広がる速さ");
        binder_->Draw("Terrain_RippleFreq", "出る多さ");
    }
}
