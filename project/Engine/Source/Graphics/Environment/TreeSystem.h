#pragma once
#include "WorldTransform.h"
#include "Structures.h"

namespace FS
{

class Engine;

/// 置いた木1本
struct TreeInstance
{
    WorldTransform transform;
    const ModelData* modelData = nullptr;
    TreeMaterialHandle treeMaterial;
};

/// 置いた木を持ち、まとめてレンダラーに渡す
class TreeSystem
{
public:
    explicit TreeSystem(Engine* engine, const std::string& windMapTextureName = "noise_39");
    ~TreeSystem() = default;

    /// 葉を風で揺らすノイズのテクスチャ
    void SetWindMapTexture(const std::string& textureName);

    void Clear();
    void AddInstance(
        const WorldTransform& transform,
        const ModelData& modelData,
        const TreeMaterialHandle& treeMaterial
    );

    /// 毎フレーム、置いた木をレンダラーに渡す
    void Update();

    /// 葉と幹のマテリアルの定数バッファを作り、TreeSystemが消えるまで持つ
    [[nodiscard]] TreeMaterialHandle CreateTreeMaterial(
        const LeafMaterialData& leafData,
        const TrunkMaterialData& trunkData,
        uint32_t leafTexture, uint32_t trunkTexture,
        uint32_t trunkNormal = 0
    );

    /// 作ったマテリアルの値を書きかえる
    void UpdateLeafMaterial(TreeMaterialHandle& handle, const LeafMaterialData& data);
    void UpdateTrunkMaterial(TreeMaterialHandle& handle, const TrunkMaterialData& data);

    void SetCullingParameters(float maxDrawDistance, float treeHeight, float treeRadius);

    [[nodiscard]] uint32_t GetInstanceCount() const { return static_cast<uint32_t>(instances_.size()); }

private:
    Engine* engine_ = nullptr;
    std::vector<TreeInstance> instances_;
    uint32_t windMapTextureHandle_ = 0;

    std::vector<Microsoft::WRL::ComPtr<ID3D12Resource>> materialBuffers_;
};

}