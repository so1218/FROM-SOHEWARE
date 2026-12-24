#pragma once
#include "WorldTransform.h"
#include "Structures.h"

namespace FS
{

class Engine;

/// 地形の上に草をGPUで生やし、描画の設定をレンダラーに渡す
class GrassSystem
{
public:
    GrassSystem(Engine* engine, const std::string& windMapTextureName);

    /// ステージを読むときに1回だけ呼び、GPUで草を生やす
    void Generate(const GrassGenerationData& genData, const std::string& heightMapName, const std::string& densityMapName);

    /// 毎フレーム、マテリアルとカリングの設定をレンダラーに渡す
    void Update();

    void SetWindMapTexture(const std::string& textureName);
    GrassMaterialData* GetMaterialData() { return &materialData_; }
    GrassCullingData* GetCullingData() { return &cullingData_; }

private:
    Engine* engine_ = nullptr;
    GrassMaterialData materialData_{};
    GrassCullingData cullingData_{};
    uint32_t windMapTextureHandle_ = 0;
};

}
