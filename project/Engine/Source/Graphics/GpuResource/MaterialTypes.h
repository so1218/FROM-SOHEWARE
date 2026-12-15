#pragma once
#include "UVTransform.h"
#include "Common/ShaderConstants.hlsli"

// マテリアルの定数バッファと、使うテクスチャ

namespace FS
{

struct MaterialInstance
{
    Microsoft::WRL::ComPtr<ID3D12Resource> resource;
    MaterialData* materialData;

    std::string textureName = "white1x1";      
    std::string envMapName = "pureSky";  
    std::string normalMapName = "white1x1";       
    std::string dissolveMapName = "white1x1";      
    std::string toonRampName = "toonRamp_01";      

    uint32_t textureHandle = 0;     
    uint32_t envMapHandle = 0;      
    uint32_t normalMapHandle = 0;  
    uint32_t dissolveMapHandle = 0; 
    uint32_t toonRampHandle = 0;    

    UVTransform uvTransformData;
};

/// 地形が使う値とテクスチャだけを持つマテリアル
struct TerrainMaterial
{
    Microsoft::WRL::ComPtr<ID3D12Resource> resource;
    TerrainMaterialData* data = nullptr;

    std::string albedoMapName = "white1x1";
    std::string environmentMapName = "pureSky";
    std::string normalMapName = "white1x1";
    std::string rippleMapName = "white1x1";

    uint32_t albedoMapHandle = 0;
    uint32_t environmentMapHandle = 0;
    uint32_t normalMapHandle = 0;
    uint32_t rippleMapHandle = 0;
};

struct TreeMaterial
{
    Microsoft::WRL::ComPtr<ID3D12Resource> leafMaterialBuffer; 
    LeafMaterialData* mappedLeafData = nullptr;

    Microsoft::WRL::ComPtr<ID3D12Resource> trunkMaterialBuffer; 
    TrunkMaterialData* mappedTrunkData = nullptr;

    uint32_t trunkTextureHandle = 0;       
    uint32_t trunkNormalMapHandle = 0;    
    uint32_t leafTextureHandle = 0;       

    /// falseのときは葉を描かない
    bool isLeafVisible = true;
};

}
