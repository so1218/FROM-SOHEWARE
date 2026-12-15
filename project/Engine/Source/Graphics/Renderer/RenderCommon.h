#pragma once
#include "Vector.h"
#include "Matrix.h"
#include "Structures.h"
#include "Mesh.h"
#include "AnimationData.h"
#include "BlendMode.h"
#include "Frustum.h"

namespace FS
{

/// スキニングするモデルは骨の行列を使うので、まとめて描くときに分ける
enum class RenderType
{
    Model,
    Skinning,
};

/// 描く順番と、まとめて描く単位
enum class RenderGroup
{
    Background = 0,   
    Opaque,           
    AlphaTest,        
    Grid,             
    Skybox,           
    Transparent,      
    Particle,         
    Trail,            
    UI                
};

/// 積まれたメッシュ1つ分
struct ModelSubmission
{
    const ModelData* modelData;     
    uint32_t meshIndex;             
    MaterialInstance material;  
    uint32_t textureHandle;         
    uint32_t envMapSrvHandle;       
    uint32_t toonRampHandle;        
    uint32_t dissolveTextureHandle; 
    uint32_t normalMapHandle;		
    uint32_t color;                 
    Matrix4x4 worldMatrix;          

    BlendMode blendMode = BlendMode::kBlendModeNormal;  

    // アウトライン設定
    bool enableOutline;               
    float outlineWidth;               
    Vector4 outlineColor;             

    size_t instanceIndex;             

    const SkinCluster* skinCluster = nullptr;

    float depth = 0.0f;                      

    CullMode cullMode;
    DepthMode depthMode;

    RenderType type;                 
    RenderGroup group;               

    int layerOrder = 0;              

    Vector4 instancingColor;         
    Matrix4x4 wvpMatrix;             
    Matrix4x4 worldInverseTranspose;
    Matrix4x4 previousWorldMatrix;    

    /// ビット0がカメラ、ビット1から先が影のカスケードに映っているか
    uint8_t viewMask;        
};

struct RenderBatch
{
    const ModelSubmission* baseSubmission; 
    uint32_t instanceCount;                
    uint32_t startInstanceLocation;        
};

struct RenderSettings
{
    BlendMode blendMode = BlendMode::kBlendModeNone;
    CullMode cullMode = CullMode::Back;
    DepthMode depthMode = DepthMode::Write;
    RenderGroup renderGroup = RenderGroup::Opaque;
};

namespace RenderingPreset
{

/// ふつうの不透明
static const RenderSettings Standard =
{
    BlendMode::kBlendModeNone, CullMode::Back, DepthMode::Write, RenderGroup::Opaque
};

/// 草のように両面を描く不透明
static const RenderSettings StandardNoCull =
{
    BlendMode::kBlendModeNone, CullMode::None, DepthMode::Write, RenderGroup::Opaque
};

/// ガラスのような半透明
static const RenderSettings Transparent =
{
    BlendMode::kBlendModeNormal, CullMode::Back, DepthMode::ReadOnly, RenderGroup::Transparent
};

/// 爆発のような加算で、両面を描き深度を書かない
static const RenderSettings AddNoCull =
{
    BlendMode::kBlendModeAdd, CullMode::None, DepthMode::ReadOnly, RenderGroup::Transparent
};

/// 深度を見ずに、常に手前に描く半透明
static const RenderSettings TransparentNoDepth =
{
    BlendMode::kBlendModeNormal, CullMode::None, DepthMode::None, RenderGroup::Transparent
};

/// グリッド
static const RenderSettings Grid =
{
    BlendMode::kBlendModeNormal, CullMode::None, DepthMode::ReadOnly, RenderGroup::Transparent
};

}

}