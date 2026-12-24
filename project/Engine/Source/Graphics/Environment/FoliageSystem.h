#pragma once
#include "WorldTransform.h"
#include "Structures.h"
#include "Mesh.h"

namespace FS
{

class Engine;

/// 地形の上に、密度マップに沿って植物をGPUで生やす
class FoliageSystem
{
public:
    explicit FoliageSystem(Engine* engine);
    ~FoliageSystem() = default;

    /// InitializeRendererより前に呼び、植物の種類を足す
    void AddFoliageType(
        const std::string& albedoTextureName,
        const std::string& densityMapName,
        const MeshData& meshData,
        const FoliageMaterialData& defaultMaterial,
        const FoliageGenerationData& defaultGenData);

    void InitializeRenderer();

    /// 密度マップとハイトマップから、地形の上に植物を生やす
    void Generate(const std::string& heightMapName);

    /// 毎フレーム、カリングの設定をレンダラーに渡す
    void Update();

    /// 生やし直さずに、設定の値だけを変える
    void UpdateConfigs(const std::vector<FoliageLayer>& layers);

    void Reset();

    [[nodiscard]] FoliageCullingData* GetCullingData() { return &cullingData_; }
    [[nodiscard]] FoliageMaterialData* GetMaterialData(size_t index);

private:
    Engine* engine_ = nullptr;
    FoliageCullingData cullingData_{};

    /// 植物の種類1つ分
    struct FoliageTypeInfo
    {
        uint32_t albedoSrvHandle = 0;
        uint32_t densityMapSrvHandle = 0;
        std::unique_ptr<Mesh> mesh;
        FoliageMaterialData material{};
        FoliageGenerationData genData{};
    };

    std::vector<FoliageTypeInfo> foliageTypes_;
    bool isRendererInitialized_ = false;
};

}
