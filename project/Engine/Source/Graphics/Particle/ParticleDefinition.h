#pragma once
#include "Easing.h"
#include "WorldTransform.h"
#include "MathUtils.h"
#include "BlendMode.h"
#include "TextureManager.h"
#include "Structures.h"

namespace FS
{

/// 粒を出す場所の形
struct ShapeModule
{
    enum class Type { Point, Box, Sphere };

    bool enabled = true;     
    Type type = Type::Point;  

    /// 球の軸ごとの半径で、0の軸は平らになる
    Vector3 radius = { 10.0f, 10.0f, 10.0f }; 
    /// trueなら表面だけ、falseなら中まで均一に出す
    bool emitFromEdge = false;              

    Vector3 boxSize = { 20.0f, 20.0f, 20.0f };

    /// 形の中からランダムに選んだ、エミッターから見た位置を返す
    Vector3 GetInitialPositionOffset() const;
};

/// 出たときの速さと向き
struct VelocityModule
{
    bool enabled = true;
    float speed = 4.0f;
    bool randomDirection = true;
    /// directionを中心にした円錐の開き角(度)
    float angleRange = 60.0f;
    Vector3 direction = { 0.0f, 1.0f, 0.0f };

    Vector3 GetInitialVelocity() const
    {
        if (randomDirection)
        {
            Vector3 centerDirection = direction.Normalize();

            // directionを軸にした座標を作る
            Vector3 up = { 0.0f, 1.0f, 0.0f };
            // 軸がYとほぼ平行だと外積が0になるので、Xを使う
            if (abs(centerDirection.y) > 0.999f) {
                up = { 1.0f, 0.0f, 0.0f };
            }
            Vector3 tangent = centerDirection.Cross(up).Normalize();
            Vector3 bitangent = centerDirection.Cross(tangent);

            float phi = Math::RandomFloat(0.0f, 2.0f * Math::PI);
            // cosを一様に選ぶと、円錐の中に偏らずに散る
            float maxAngleRad = (angleRange / 2.0f) * (Math::PI / 180.0f);
            float cosTheta = Math::RandomFloat(cosf(maxAngleRad), 1.0f);
            float theta = acosf(cosTheta);

            Vector3 spreadDirection =
                (tangent * cosf(phi) * sinf(theta)) +
                (bitangent * sinf(phi) * sinf(theta)) +
                (centerDirection * cosf(theta));

            return spreadDirection.Normalize() * speed;
        }
        else
        {
            return direction.Normalize() * speed;
        }
    }
};

/// 重力と空気抵抗と風
struct PhysicsModule
{
    bool enabled = false;              
    Vector3 gravity = { 0.0f, -9.8f, 0.0f }; 
    /// 1秒あたりに速さを減らす割合
    float drag = 0.0f;                 

    bool affectedByWind = false;         
    float windInfluence = 1.0f;           
};

/// 粒を回す
struct RotationOverLifetimeModule
{
    bool enabled = false;             
    bool isBillboard = true;           

    /// ビルボードのときの、画面の上で回す角速度(度/秒)
    float minAngularVelocity2D = 0.0f;
    float maxAngularVelocity2D = 5.0f;

    /// ビルボードでないときの、軸ごとの角速度(度/秒)
    Vector3 minAngularVelocity3D = { 0.0f, 0.0f, 0.0f };
    Vector3 maxAngularVelocity3D = { 0.0f, 0.0f, 0.0f };

    /// 出たときの角度(度)
    Vector3 minStartRotation = { 0.0f, 0.0f, 0.0f };
    Vector3 maxStartRotation = { 0.0f, 0.0f, 360.0f };

    bool randomStartRotation = true;    
};

/// 寿命に合わせて色を変え、色は0xRRGGBBAAで持つ
struct ColorOverLifetimeModule
{
    enum class Mode : int
    {
        Single = 0,            
        RandomBetweenTwo = 1   
    };

    bool enabled = true;         
    /// RandomBetweenTwoはエディターに2つ目の色を出すだけで、まだ色には使われない
    Mode mode = Mode::Single;   

    unsigned int startColor = 0xffffffff;  
    unsigned int endColor = 0xffffff00;    
    unsigned int startColor2 = 0xffffffff; 
    unsigned int endColor2 = 0xffffff00;  
    EasingType easingType = EasingType::EaseLinear;

    Vector4 Evaluate(float t) const
    {
        float easedProgress = Easing::Evaluate(this->easingType, t);  
        Vector4 startVec = Math::Uint32ToColorVector(startColor);
        Vector4 endVec = Math::Uint32ToColorVector(endColor);
        return Math::Lerp(startVec, endVec, easedProgress);         
    }
};

/// 寿命に合わせて大きさを変える
struct SizeOverLifetimeModule
{
    bool enabled = true;
    Vector3 startScale = { 1.0f, 1.0f, 1.0f };
    Vector3 endScale = { 0.0f, 0.0f, 0.0f };
    EasingType easingType = EasingType::EaseLinear;

    /// trueならイージングを使わず、寿命のあいだにfrequency回行き来する
    bool oscillate = false;
    float frequency = 1.0f;

    Vector3 Evaluate(float t) const
    {
        if (oscillate)
        {
            float sineWave = sinf(t * frequency * 2.0f * Math::PI);
            float easedProgress = sineWave * 0.5f + 0.5f;
            return Math::Lerp(startScale, endScale, easedProgress);
        }
        else
        {
            float easedProgress = Easing::Evaluate(this->easingType, t);

            return Math::Lerp(startScale, endScale, easedProgress);
        }
    }
};

/// 粒に貼るテクスチャ
struct ParticleTextureModule
{
    bool enabled = false;
    std::string textureName = "white1x1";
    uint32_t textureHandle = 0; 

    /// textureNameを変えたら呼ぶ
    void RefreshHandle()
    {
        textureHandle = TextureManager::GetInstance().Get(textureName);
    }
};

/// ノイズで速度を揺らす
struct NoiseModule
{
    enum class NoiseType
    {
        Simplex, 
        Curl    
    };

    bool enabled = false;
    NoiseType type = NoiseType::Simplex;

    float strength = 1.0f;     
    float frequency = 0.05f;   
    float scrollSpeed = 0.5f; 

    /// Simplexのとき、falseなら3軸に同じ値を足す
    bool separateAxes = true;  
};

/// 粒を1点へ吸い寄せる
struct AttractionModule
{
    bool enabled = false;
    /// 吸い寄せる先が渡されていないときに使う位置
    Vector3 target = { 0.0f, 0.0f, 0.0f }; 
    /// 吸い寄せる先からのずれ
    Vector3 offset = { 0.0f, 0.0f, 0.0f };
    float strength = 1.0f;               
};

/// 跡の帯をカメラに向けるか、粒の向きに合わせるか
enum class TrailAlignment
{
    View,      
    Transform  
};

enum class JitterMode
{
    Smooth = 0, 
    Random = 1  
};

/// 粒の通った跡に帯を描く
struct TrailModule
{
    bool enabled = false;
    /// 跡の点が残る秒数
    float lifetime = 0.5f;
    float width = 1.0f;
    /// 前の点からこれだけ動いたら点を足す
    float minVertexDistance = 0.1f;
    std::string textureName = "white1x1";

    Vector4 startColor = { 1, 1, 1, 1 };
    Vector4 endColor = { 1, 1, 1, 0 };

    TrailAlignment alignment = TrailAlignment::View;

    float headWidthScale = 1.0f;
    float tailWidthScale = 1.0f;

    // 帯の揺れ
    JitterMode jitterMode = JitterMode::Smooth;
    float jitterStrength = 0.0f;
    float jitterFrequency = 10.0f;
    float jitterSpeed = 0.0f;
    float jitterPhase = 0.0f;

    float emissiveIntensity = 1.0f;
};

struct TrailPoint
{
    Vector3 position;
    Quaternion rotation;
    /// 点を足したときの粒のage
    float time; 
};

/// プリセットの粒の見た目と動き
struct ParticleConfig
{
    uint32_t textureIndex;
    Vector3 initialPosition;
    Vector4 baseColor;
    float intensity = 1.0f;
    BlendMode blendMode = BlendMode::kBlendModeAdd;

    VelocityModule velocity;
    SizeOverLifetimeModule sizeOverLifetime;
    ColorOverLifetimeModule colorOverLifetime;
    PhysicsModule physics;
    RotationOverLifetimeModule rotation;
    ShapeModule shape;
    ParticleTextureModule texture;
    TrailModule trail;
    AttractionModule attraction;
    NoiseModule noise;

    ParticleConfig()
    {
        initialPosition = { 0.0f,0.0f,0.0f };
        baseColor = { 1.0f,1.0f,1.0f,1.0f };
    }

    /// テクスチャの名前を変えたら呼ぶ
    void RefreshResources()
    {
        texture.RefreshHandle();
    }
};

/// 出ている粒1つ
struct ParticleState
{
    WorldTransform transform;
    Vector4 color;
    Vector3 velocity;
    Vector3 currentAngularVelocity = { 0.0f, 0.0f, 0.0f };
    /// 角速度で回すので、回転はオイラー角で持つ
    Vector3 rotation = { 0.0f, 0.0f, 0.0f };
    Vector3 initialPosition;

    float lifetime = 0.0f;
    float age = 0.0f;
    float trailSeed = 0.0f;

    /// 指す先を消す前に、ParticleSystem::ReleaseAttractionTargetを呼ぶ
    const WorldTransform* attractionTarget = nullptr;

    /// ParticleSystem::definitions_の中を指す
    const ParticleConfig* config = nullptr;

    std::deque<TrailPoint> trailHistory;

    ParticleState() = default;
};

/// エミッターの出し方で、時間は秒
struct EmitterConfig
{
    Vector3 position = { 0.0f, 0.0f, 0.0f };
    float spawnInterval = 0.1f;
    float lifetime = 4.0f;     
    int amount = 1;            
    /// 負なら終わらない
    float duration = -0.1f;     
    bool looping = true;       
    bool playOnAwake = true;    
    Vector3 followOffset = { 0.0f, 0.0f, 0.0f };
};

/// プリセット1つ分の、粒とエミッターの設定
struct ParticleDefinition
{
    ParticleConfig particleConfig;
    EmitterConfig emitterConfig;
};

}