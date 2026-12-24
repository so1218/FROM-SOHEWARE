#include "pch.h"
#include "FoliageField.h"
#include "EditorGui.h"
#include "Inspector.h"
#include "ImGuiManager.h"

FoliageField::FoliageField(FS::Engine* engine, FS::Terrain* terrain, const std::string& groupName) : FS::GameObject(), engine_(engine), terrain_(terrain)
{
    foliageSystem_ = std::make_unique<FS::FoliageSystem>(engine_);
    binder_ = std::make_unique<FS::PropertyBinder>(engine_, groupName);
}

void FoliageField::Initialize()
{
    layers_.clear();
    if (foliageSystem_)
    {
        foliageSystem_->Reset();
    }

    AddFoliageLayer("Flower_01", "flower_01");
    AddFoliageLayer("Foliage_01", "foliage_01");
    AddFoliageLayer("Foliage_02", "foliage_02");

    for (size_t i = 0; i < layers_.size(); ++i)
    {
        SetupBinderForLayer(i);
    }

    binder_->Bind("MaxDrawDistance", &cullingData_.maxDrawDistance, 300.0f, 1.0f, 10.0f, 2000.0f);
    binder_->Bind("ThinStartDistance", &cullingData_.thinStartDistance, 150.0f, 1.0f, 10.0f, 2000.0f);
    binder_->Bind("MaxThinningRate", &cullingData_.maxThinningRate, 0.95f, 0.01f, 0.0f, 1.0f);

    float maxRadius = 0.0f;
    float maxYOffset = 0.0f;

    // 植物の種類とレンダラーは、最初の1回だけ作る
    for (const auto& layer : layers_)
    {
        const FS::ModelData* modelData = FS::ModelManager::GetInstance().Get(layer.modelName);
        if (modelData && !modelData->meshes.empty())
        {
            const auto& meshPart = modelData->meshes[0];

            // カリングの半径は、メッシュのAABBから求める
            FS::Vector3 minPosition = meshPart.localAABB.min;
            FS::Vector3 maxPosition = meshPart.localAABB.max;

            float currentYOffset = (minPosition.y + maxPosition.y) * 0.5f;
            FS::Vector3 size = { maxPosition.x - minPosition.x, maxPosition.y - minPosition.y, maxPosition.z - minPosition.z };
            float currentRadius = std::sqrt(size.x * size.x + size.y * size.y + size.z * size.z) * 0.5f;

            // 層がいくつかあるときは、一番大きいモデルに合わせる
            if (currentRadius > maxRadius)
            {
                maxRadius = currentRadius;
                maxYOffset = currentYOffset;
            }

            foliageSystem_->AddFoliageType(
                layer.albedoName, layer.densityMapName,
                meshPart, layer.material, layer.genData
            );
        }
    }

    cullingData_.modelRadius = std::max(maxRadius, 1.0f);
    cullingData_.modelCenterYOffset = maxYOffset;

    foliageSystem_->InitializeRenderer();
    GenerateFoliage();
}

void FoliageField::AddFoliageLayer(const std::string& layerName, const std::string& modelName)
{
    FS::FoliageLayer layer;
    layer.name = layerName;
    layer.modelName = modelName;

    layer.genData.maxInstanceCount = 50000;
    layer.genData.gridSpacing = 0.5f;
    layer.genData.minScale = 0.8f;
    layer.genData.maxScale = 1.2f;

    layer.material.alphaCutoff = 0.5f;
    layer.material.windResponse = 1.0f;
    layer.material.shadowDensity = 1.0f;

    layer.material.interactStrength = 1.0f;
    layer.material.trailFlattenWeight = 0.8f;

    layers_.push_back(layer);
}

void FoliageField::SetupBinderForLayer(size_t layerIndex)
{
    auto& layer = layers_[layerIndex];
    std::string prefix = layer.name + "_";

    binder_->Bind(prefix + "MaxInstances", &layer.uiMaxInstances, 50000, 1000, 1000, 500000);
    binder_->Bind(prefix + "GridSpacing", &layer.genData.gridSpacing, 0.5f, 0.01f, 0.05f, 10.0f);
    binder_->Bind(prefix + "MinScale", &layer.genData.minScale, 0.8f, 0.01f, 0.1f, 5.0f);
    binder_->Bind(prefix + "MaxScale", &layer.genData.maxScale, 1.2f, 0.01f, 0.1f, 5.0f);
    binder_->Bind(prefix + "ColorIntensity", &layer.material.colorIntensity, 1.0f, 0.05f, 0.1f, 5.0f);
    binder_->Bind(prefix + "AlphaCutoff", &layer.material.alphaCutoff, 0.5f, 0.01f, 0.0f, 1.0f);
    binder_->Bind(prefix + "WindResponse", &layer.material.windResponse, 1.0f, 0.01f, 0.0f, 5.0f);

    binder_->Bind(prefix + "FlutterSpeed", &layer.material.flutterSpeed, 2.0f, 0.1f, 0.0f, 10.0f);
    binder_->Bind(prefix + "FlutterScale", &layer.material.flutterScale, 0.1f, 0.01f, 0.0f, 1.0f);
    binder_->Bind(prefix + "PlantHeight", &layer.material.plantHeight, 1.0f, 0.1f, 0.1f, 10.0f);

    binder_->Bind(prefix + "ShadowDensity", &layer.material.shadowDensity, 1.0f, 0.01f, 0.0f, 1.0f);

    binder_->Bind(prefix + "InteractStrength", &layer.material.interactStrength, 1.0f, 0.01f, 0.0f, 5.0f);
    binder_->Bind(prefix + "TrailFlattenWeight", &layer.material.trailFlattenWeight, 0.8f, 0.01f, 0.0f, 1.0f);

    layer.material.shadowNormalBias = 0.005f;
    layer.material.shadowBias = 0.001f;

    binder_->BindColor(prefix + "BaseColor", &layer.material.baseColor, { 1.0f, 1.0f, 1.0f });
    binder_->BindTexture(prefix + "DensityMap", &layer.densityMapName, &layer.densityMapHandle, "white1x1", FS::TextureType::Noise);
    binder_->BindTexture(prefix + "Albedo", &layer.albedoName, &layer.albedoHandle, "white1x1", FS::TextureType::Albedo);
}

void FoliageField::GenerateFoliage()
{
    needsRegenerate_ = false;
    generatedTerrainVersion_ = terrain_->GetShapeVersion();

    const FS::Vector2 areaSize = terrain_->GetSizeXZ();
    for (auto& layer : layers_)
    {
        layer.genData.terrainCenter = terrain_->GetCenterXZ();
        layer.genData.terrainWidth = areaSize.x;
        layer.genData.terrainDepth = areaSize.y;

        // 地形全体を敷き詰めるのに必要な数
        uint32_t gridX = static_cast<uint32_t>(std::ceil(areaSize.x / layer.genData.gridSpacing));
        uint32_t gridZ = static_cast<uint32_t>(std::ceil(areaSize.y / layer.genData.gridSpacing));
        uint32_t neededFoliageCount = gridX * gridZ;

        layer.genData.maxInstanceCount = std::min(
            static_cast<uint32_t>(layer.uiMaxInstances),
            neededFoliageCount
        );
    }

    foliageSystem_->UpdateConfigs(layers_);
    foliageSystem_->Generate(terrain_->GetHeightmapName());
}

void FoliageField::Update()
{
    // 設定か地形が変わったときだけ作り直す
    if (needsRegenerate_ || terrain_->GetShapeVersion() != generatedTerrainVersion_)
    {
        GenerateFoliage();
    }

    // 色や風などはエディターですぐ確かめられるように、毎フレーム送る
    for (size_t i = 0; i < layers_.size(); ++i)
    {
        auto* materialData = foliageSystem_->GetMaterialData(i);
        if (materialData)
        {
            *materialData = layers_[i].material;
        }
    }

    auto* cullingData = foliageSystem_->GetCullingData();
    if (cullingData)
    {
        *cullingData = cullingData_;
    }

    foliageSystem_->UpdateConfigs(layers_);
    foliageSystem_->Update();
}

void FoliageField::DebugGui()
{
    if (!FS::Inspector::Begin(FS::InspectorCategory::kEnvironment, "植物", binder_.get()))
    {
        return;
    }

    // 生える範囲とハイトマップは地形から取る
    if (FS::EditorGui::Section("距離による省略", ImGuiTreeNodeFlags_DefaultOpen))
    {
        binder_->Draw("MaxDrawDistance", "描く一番遠い距離");
        binder_->Draw("ThinStartDistance", "間引き始める距離");
        binder_->Draw("MaxThinningRate", "一番遠くで間引く割合");

        if (ImGui::Button("今すぐ作り直す"))
        {
            needsRegenerate_ = true;
        }
    }

    for (size_t i = 0; i < layers_.size(); ++i)
    {
        FS::FoliageLayer& layer = layers_[i];
        const std::string prefix = layer.name + "_";

        ImGui::PushID(static_cast<int>(i));
        if (FS::EditorGui::Section(layer.name.c_str()))
        {
            FS::EditorGui::SubHeading("生やし方 (変えると作り直す)");
            needsRegenerate_ |= binder_->Draw(prefix + "MaxInstances", "数の上限");
            needsRegenerate_ |= binder_->Draw(prefix + "GridSpacing", "間隔");
            needsRegenerate_ |= binder_->Draw(prefix + "MinScale", "大きさ (最小)");
            needsRegenerate_ |= binder_->Draw(prefix + "MaxScale", "大きさ (最大)");
            needsRegenerate_ |= binder_->Draw(prefix + "DensityMap", "密度マップ");

            FS::EditorGui::SubHeading("見た目");
            binder_->Draw(prefix + "Albedo", "テクスチャ");
            binder_->Draw(prefix + "BaseColor", "色");
            binder_->Draw(prefix + "ColorIntensity", "明るさの倍率");
            binder_->Draw(prefix + "AlphaCutoff", "透明にする境目のアルファ");
            binder_->Draw(prefix + "ShadowDensity", "影の濃さ");

            FS::EditorGui::SubHeading("風");
            binder_->Draw(prefix + "WindResponse", "風を受ける強さ");
            binder_->Draw(prefix + "FlutterSpeed", "細かい揺れの速さ");
            binder_->Draw(prefix + "FlutterScale", "細かい揺れの幅");
            binder_->Draw(prefix + "PlantHeight", "揺れの基準にする高さ");

            FS::EditorGui::SubHeading("踏んだときの倒れ方");
            binder_->Draw(prefix + "InteractStrength", "押し倒す強さ");
            binder_->Draw(prefix + "TrailFlattenWeight", "通った跡が倒れたまま残る割合");
        }
        ImGui::PopID();
    }

    FS::Inspector::End();
}
