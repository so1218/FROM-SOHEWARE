#ifndef SHADER_CONSTANTS_HLSLI
#define SHADER_CONSTANTS_HLSLI

#ifdef __cplusplus
#include "MathUtils.h" 
#include "WorldTransform.h"

#define float4x4 FS::Matrix4x4
#define float4 FS::Vector4
#define float3 FS::Vector3
#define float2 FS::Vector2
#define float32_t float
#define uint uint32_t

#else

#endif

#define NONE                0
#define PIXELATION          (1 << 0)
#define VIGNETTE            (1 << 1)
#define SCREEN_NOISE        (1 << 2)
#define CHROM_ABERRATION    (1 << 3)
#define RADIAL_BLUR         (1 << 4)

#define MAX_DIRECTIONAL_LIGHTS 2
#define MAX_POINT_LIGHTS 10
#define MAX_SPOT_LIGHTS 4

// シャドウマップ
#define MAX_CASCADE_COUNT 3
#define SHADOW_MAP_RESOLUTION 2048.0f

// ライティングのやり方と、光源の種類
#define SHADING_MODEL_HALFLAMBERT 0
#define SHADING_MODEL_PHONG 1
#define SHADING_MODEL_TOON 2
#define SHADING_MODEL_PBR 3
#define LIGHT_POINT 4
#define LIGHT_SPOT 5

#define MAX_FOG_EFFECTORS 4
#define MAX_FOG_VOLUMES 32

// SpriteInstance の drawMode
#define SPRITE_DRAW_MODE_NORMAL   0
#define SPRITE_DRAW_MODE_SDF_TEXT 1

// 1 つの物体の行列
struct TransformationMatrix
{
    float4x4 WVP;
    float4x4 World;
    float4x4 WorldInverseTranspose;
    float4 WorldColor;
    float4x4 PrevWorld;
};

// そのフレームの全部の描画で共通の値
struct FrameData
{
    float4x4 viewMatrix;
    float4x4 projectionMatrix;
    
    float4x4 viewProjectionMatrix;
    float4x4 invViewProj;
    float4x4 invProjMatrix;

    float3 cameraWorldPosition;
    float prevTime;
    
    float3 cameraRight;
    float nearClip;
    
    float3 cameraUp;
    float farClip;

    float3 mainLightDirection;
    float time;
    
    float3 mainLightColor;
    float mainLightVolumetricScatteringIntensity;

    float2 iResolution;
    float2 screenResolution;
    
    float4x4 lightViewProj;
    
    float4x4 prevViewProj;
    
    uint frameIndex;
    float3 prevCameraWorldPosition;
    
    float deltaTime;
    float3 cullingCameraPosition;
    
    float4 frustumPlanes[6];
    
};

// ライティングに渡す、1 点の表面の情報
struct SurfaceData
{
    float3 albedo; 
    float3 pbrAlbedo; 
    float3 specularColor; 
    float3 normal; 
    float roughness; 
    float metalness; 
    float shininess; 
    float diffuseReflection;
    uint lightMode;
};

// モデルのマテリアル
struct MaterialData
{
    float4x4 uvTransform;
    float4 color;

    int enableLighting;
    int lightMode;
    float shininess;
    float environmentMapIntensity;
    
    float4 specularColor;
    
    float diffuseReflection;
    int addShadow;
    float shadowBias;
    float shadowDensity;
    
    float shadowSoftness;
    float shadowEnvStrength;
    int isArtGrid;
    float alphaTestThreshold;

    int enableRim;
    float rimPower;
    float rimIntensity;
    float emissiveIntensity;
    
    float3 rimColor;
    int rimUseLightDir;

    int enableDissolve;
    float3 edgeColor;

    float dissolveThreshold;
    float edgeWidth;
    float edgeIntensity;
    int enableNormalMap;
    
    float normalTiling;
    float normalIntensity;
    float roughness;
    float metalness;
    
    float4 outlineColor;
    
    float outlineWidth;
    int enableOutline;
    float shadowNormalBias;
    int dissolveMode;          

    float dissolveHeightMin;    
    float dissolveHeightMax;
    int enableWetness;
    float wetnessPadding;
};

// スプライトや文字 1 枚分 
struct SpriteInstance
{
    float2 position; 
    float2 size; 

    float2 pivot;
    float rotation; 
    uint textureIndex; 

    float4 color; 

    float4 uvRect;

    float4 uvMatrix;
    
    float2 uvTranslate;
    uint dissolveTextureIndex;
    float dissolveThreshold;

    float3 edgeColor;
    float edgeWidth;

    float edgeIntensity;
    float emissiveIntensity;
    uint enableDissolve;
    uint drawMode;
    
    float4 outlineColor;
    
    float outlineThickness;
    float edgeSoftness;  
    float2 padding;
};

// スプライト全体で共通の値 
struct SpriteFrameConstants
{
    float4x4 projection; 
};

// 風などの環境
struct GlobalEnvironmentData
{
    float wetness;
    float rainIntensity;
    float2 windDirection; 
    
    float4 ambientSkyColor;     
    float4 ambientGroundColor;  
    
    float windSpeed;
    float windTurbulence;
    float2 windOffset;
    
    float windTime;
    // モデルや木の幹の濡れ具合 (0 ~ 1)
    // 地面より早く濡れきる
    float surfaceWetness;
    // 濡れきったときの粗さと、色の暗さ (掛ける値)
    float wetRoughness;
    float wetDarkening;
};

// 空と雲
struct AtmosphereSkyData
{
    float2 windVelocity;
    float cloudThreshold;        
    float cloudScale;
    
    float cloudShadowBrightness; 
    float skyGradientExponent;
    float sunAtmosphereGlow;
    float cloudBumpScale;
    
    float3 zenithColor;
    float cloudEdgeSoftness;
    
    float3 horizonColor;
    float cloudAbsorption;
    
    float3 sunDirection;
    float starDensity;        

    float starGridSize;       
    float starSize;           
    float starBrightness;
    float starTwinkleSpeed;

    float starTwinkleAmount;  
    float3 starPadding;
};

// 軌跡のマテリアル
struct TrailMaterialData
{
    float jitterStrength;
    float jitterFrequency;
    float jitterSpeed;
    float jitterPhase;
    
    int jitterMode;
    float emissiveIntensity;
    float instanceSeed;
};

// 平行光源 1 つ分
struct DirectionalLight
{
    float4 color;
    float3 direction;
    float intensity;
    
    float4x4 viewProj;
    
    int enable;
    float volumetricScatteringIntensity;
    float2 padding;
};

// 点光源 1 つ分
struct PointLight
{
    float4 color;
    
    float3 position;
    float intensity;
    
    float radius;
    float padding;
    int enable;
    float volumetricScatteringIntensity;
};

// スポットライト 1 つ分
struct SpotLight
{
    float4 color;
    
    float3 position;
    float intensity;
    
    float3 direction;
    float distance;
    
    float padding;
    float cosAngle;
    int enable;
    float volumetricScatteringIntensity;
};

// パーティクル 1 つ分
struct ParticleInstanceData
{
    float3 position;
    float rotationZ;
    
    float2 scale; 
    float intensity; 
    uint textureAndFlags; 

    float4 color;

    float4 rotation;    // ビルボードでないときの向き (クォータニオン)
};

// 画面演出
struct PostEffectData
{
    float pixelationSize;
    float2 screenResolution;
    float totalTime;

    float2 vignetteEllipseScale;
    float vignetteAmount;
    float vignetteRadius;

    float3 vignetteColor;
    float vignetteSoftness;

    float noiseAmount;
    float noiseSpeed;
    float noiseScale;
    int flag;

    float2 chromaOffset;
    float2 radialBlurCenter;

    float radialBlurStrength;
    
    float overlayVignetteAmount;
    float overlayVignetteStart; 
    float overlayVignetteEnd;   
    float3 overlayVignetteColor;
};

// ブルームのために明るいところを取り出す設定
struct BrightExtractSettings
{
    float threshold;
    float intensity;
};

// ブルーム 
struct BloomSettings
{
    float2 texelSize; 
    float radius;
};

// 被写界深度
struct DoFSettings
{
    float focusDistance;
    float focusRange;
    float transitionRange;
    float bokehRadius;
    
    float bokehHighlightThreshold;
    float bokehHighlightIntensity;
};

// 最後に全部を合成する設定
struct FinalCompositeSettings
{
    float bloomIntensity;
    int enableDoF;
    int enableSSAO;
    int enableSSR;
    
    float ssrIntensity;
    int enableVolumetricFog; 
    float dofStrength; 
};

// SSAO
struct SSAOSettings
{
    float radius;
    float intensity;
    float bias;
    int sampleCount;

    float fadeStart;
    float fadeEnd;
};

// 深度と法線を見ながらぼかす設定 
struct BilateralBlurSettings
{
    float2 texelSize;
    float2 direction;
    
    float depthTolerance;
    float normalTolerance;
};

// 草や霧を押しのけるもの 1 つ分 
struct InteractionEntity
{
    float3 position; 
    float radius;
    
    float3 velocity; 
    float maxVerticalDist; 
    
    float forceMultiplier;
    float3 padding;
};

// 草や霧を押しのけた跡の地図を作る設定
struct InteractionConstants
{
    uint entityCount;
    float worldSize;
    float2 centerWorldPos; 
    float2 prevCenterWorldPos;
    
    float2 terrainCenter; 
    float2 terrainSize; 
    
    float trailDuration; 
    float terrainHeightScale; 
    float2 padding;
};

// 草 1 本分 
struct GrassInstanceData
{
    float4 posAndHeight; 
    float4 rotationAndWidth;
};

// 草のマテリアル
struct GrassMaterialData
{
    float3 rootColor;
    float grassNormalBlend;

    float3 tipColor;
    float sssStrength;

    float3 sssColor;
    float interactStrength;

    float flattenFactor;
    float trailFlattenWeight;
    float windSpeedMultiplier;
    float gustScale;
    
    float gustStrength;
    float flutterAmount;
    float shadowDensity;
    float shadowNormalBias;
    
    float shadowBias;
    float windFlattenStrength;
    float nearFadeMinDist;
    float nearFadeMaxDist;
};

// 草のカリング
struct GrassCullingData
{
    float maxDrawDistance; 
    float thinStartDistance; 
    float maxThinningRate; 
    float maxWidthMultiplier; 
    
    float lodDistance1; 
    float lodDistance2;
    uint totalInstanceCount;
};

// 草の生成
struct GrassGenerationData
{
    float2 terrainCenter;
    float terrainWidth;
    float terrainDepth;

    uint maxGrassCount;
    float gridSpacing;
    float minHeight;
    float maxHeight;
    
    float minWidth;
    float maxWidth;
    float densityThreshold;
};

#define MAX_GRASS_FIRE_IGNITIONS 16

// 草に火がつく場所 1 つ分
struct GrassFireIgnition
{
    float2 position; 
    float radius;
    float strength;  
};

// 草の延焼
struct GrassFireConstants
{
    float2 areaCenter;       
    float2 areaSize;

    float deltaTime;
    float burnDuration;      
    float spreadRate;        
    float rainSpreadDistanceRate;  

    float rainSuppression;   
    float densityThreshold;  
    float coolingRate;       
    uint ignitionCount;

    uint resetRequested;     
    uint isActive;           
    float charHeightRatio;   
    float maxSpreadDistance; 

    float3 scorchColor;      
    float groundScorchDarkness; 

    float3 charColor;       
    float charColorPadding;

    GrassFireIgnition ignitions[MAX_GRASS_FIRE_IGNITIONS];
};

// 木 1 本分
struct TreeInstanceData
{
    float4x4 worldMatrix;
    float lodFade;  
};

// 描く木のインスタンスの開始番号
struct TreeInstanceOffset
{
    uint baseInstanceIndex;
    uint isLeaf;
};

// 木のカリング
struct TreeCullingData
{
    float maxDrawDistance; 
    float approxTreeHeight; 
    float approxTreeRadius; 
    uint totalInstanceCount;
    
    float4 frustumPlanes[6];
};

// 木の葉のマテリアル
struct LeafMaterialData
{
    float gustScale;         
    float gustStrength;      
    float trunkFlexibility;  
    float leafFlutterAmount; 

    float diffuseWrap;
    float sssStrength;
    float alphaCutoff;
    float shadowDensity;

    float3 sssColor;
    float shadowNormalBias;

    float3 colorTint;
    float shadowBias;

    float treeHeight;
    float baseRoughness;
    float baseAO;
    float nearFadeMinDist;

    float nearFadeMaxDist;
    float windSpeedMultiplier;  
};

// 木の幹のマテリアル
struct TrunkMaterialData
{
    float4 color;

    float roughness;
    float environmentMapIntensity;
    float normalIntensity;
    float shadowDensity;

    float shadowBias;
    float shadowNormalBias;
    float shadowSoftness;
    float nearFadeMinDist;

    float nearFadeMaxDist;
};

// 植物 1 つ分
struct FoliageInstanceData
{
    float4 posAndScale; 
    float4 rotationQuat;
};

//  植物のマテリアル
struct FoliageMaterialData
{
    float3 baseColor;
    float alphaCutoff;

    float shadowDensity;
    float shadowBias;
    float shadowNormalBias;
    float windResponse;      

    float plantHeight;       
    float flutterSpeed;      
    float flutterScale;      
    float interactStrength;  

    float trailFlattenWeight;
    float colorIntensity;    
};

// 植物の生成
struct FoliageGenerationData
{
    float2 terrainCenter;
    float terrainWidth;
    float terrainDepth;
    
    uint maxInstanceCount;
    float gridSpacing;
    float minScale; 
    float maxScale;
};

// 植物のカリング
struct FoliageCullingData
{
    float maxDrawDistance; 
    float thinStartDistance; 
    float maxThinningRate;
    float modelRadius;
    
    float modelCenterYOffset; 
};

// インスタンシングで描くモデル 1 つ分
struct Object3DInstanceData
{
    float4x4 World;
    float4x4 WorldInverseTranspose;
    float4 WorldColor;
    float4x4 PrevWorld;
};

// 描くインスタンスの開始番号
struct InstanceOffset
{
    int gBaseInstanceIndex;
};

// ボリュメトリックフォグ
struct VolumetricFogSettings
{
    float3 albedo;         
    float extinctionScale;  
    
    float anisotropy;
    float extinction;      
    float heightDensity;    
    float baseHeight;
    
    float3 ambientLight;
    float heightFalloff;
    
    float temporalWeight;
    float maxDistance;
    float noiseScale;
    float noiseDistortion;
    
    float coverage; 
    float erosion;
    float noiseFeather; 
    float noiseIntensity;
    
    float windSpeedMultiplier;
    float terrainFollow;
    float terrainFogOffset;
    float terrainBaseY;

    float2 terrainTexcoordOrigin;
    float2 terrainTexcoordScale;

    float terrainMaxHeight;
    uint hasTerrain;
    float2 terrainPadding;
};

// 霧を深度を見ながらぼかす設定
struct FogBilateralSettings
{
    int blurRadius; 
    float spatialSigma; 
    float depthSigma;
};

// 形と範囲を決めた霧 1 つ分
struct FogVolume
{
    float4x4 worldToLocal;

    float3 color;
    float density;

    float3 noiseScale; 
    float noiseIntensity;

    float3 windDirection; 
    float windSpeed; 

    float coverage; 
    float blendDistance; 
    float erosion; 
    float noiseFeather; 

    float distortionAmount; 
    float heightFalloff; 
    int type; 
    float pad;
};

// 霧の押しのけ
struct FogInteractionData
{
    float2 trailCenter;         
    float trailWorldSize;       
    uint hasTrailMap;

    float trailThreshold;       
    float trailCarve;           
    float trailWarp;            
    float trailSwirl;           

    float trailHeight;          
    float rimBoost;             
    float trailResponseWeight;  
    // 渦の乱れ
    // 回転角に足すノイズの強さ (ラジアン)
    float swirlTurbulence;

    // 削る境目をノイズで崩す量 (跡の強さ 0 ~ 1 に足す)
    float carveBreakup;
    // 乱れの模様の細かさ (1/m)
    float turbulenceScale;
    // 乱れの模様が変わる速さ
    float turbulenceSpeed;
    float interactionPadding;
};

// 形と範囲を決めた霧の一覧 
struct FogVolumeBuffer
{
    FogVolume volumes[MAX_FOG_VOLUMES];
    
    uint volumeCount;
    float3 pad; 
};

// 影のカスケードの行列と分け目 
struct ShadowData
{
    float4x4 cascadeLightViewProj[MAX_CASCADE_COUNT]; 
    float4 cascadeSplits; 
};

// 今描いているカスケードの番号
struct CascadeConstant
{
    uint cascadeIndex;
};

// 地形の大きさと高さ
struct TerrainSettings
{
    float3 origin;         
    float maxHeight;
    float cellSize;       
    float texelSize;       
    uint heightMapWidth;
    uint heightMapHeight;
    
    float2 texcoordOrigin;
    float2 texcoordScale;
};

// 地形のマテリアル
struct TerrainMaterialData
{
    float4 color;

    float roughness;
    float metalness;
    float environmentMapIntensity;
    float emissiveIntensity;

    int addShadow;
    float shadowBias;
    float shadowNormalBias;
    float shadowDensity;

    float shadowSoftness;
    float shadowEnvStrength;
    int enableNormalMap;
    float normalTiling;

    float normalIntensity;
    float wetness;        
    float rippleScale;     
    float rippleSpeed;

    float rippleStrength;
    float rippleSize;
    float rippleFrequency;
    float padding;
};

// 地形のチャンク 1 つ分
struct TerrainChunkData
{
    uint startX;
    uint startZ;
};

// 雷の見た目 
struct LightningMaterial
{
    float3 coreColor;
    float coreThickness;  
    
    float3 fringeColor;
    float corePower;
    
    float glowPower;
    float emissiveIntensity;
};

// バッファビューアーの表示のしかた
#define BUFFER_VIEW_MODE_LINEAR_DEPTH 0
#define BUFFER_VIEW_MODE_NORMAL 1
#define BUFFER_VIEW_MODE_RANGE 2
#define BUFFER_VIEW_MODE_COLOR 3
#define BUFFER_VIEW_MODE_ALPHA_RANGE 4
#define BUFFER_VIEW_MODE_RAW 5

// バッファビューアーで、読んだ値を表示用の色に直すときの値
struct BufferViewConstants
{
    uint outputWidth;
    uint outputHeight;
    uint mode;
    uint sliceIndex;

    float rangeMin;
    float rangeMax;
    float nearClip;
    float farClip;
};

#endif 