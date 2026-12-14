#pragma once
#include "AnimationData.h" 
#include "AnimationManager.h" 
#include "BlendMode.h" 
#include "RenderCommon.h" 
#include "Easing.h" 

namespace FS
{

class Engine;

/// 骨で動くモデルで、アニメーションを切り替えるときは前の姿勢とブレンドしてつなぐ
class AnimationModel
{
public:
    AnimationModel(Engine* engine, const std::string& modelName, const std::string& animationName,
        std::source_location location = std::source_location::current());
    /// モデルとアニメーションをすでに持っているときに使う
    AnimationModel(Engine* engine, const ModelData* modelData, const Animation* animation);
    ~AnimationModel();

    AnimationModel(const AnimationModel&) = delete;
    AnimationModel& operator=(const AnimationModel&) = delete;

    void Update();

    void Draw();

    /// 再生中と同じアニメーションなら、ループと速度だけ変えて最初には戻さないので、毎フレーム呼んでもよい
    /// 終わったものをもう一度流すときはResetAnimationを呼ぶ
    /// 名前が見つからないときは何もしない
    void Play(const std::string& animationName, bool isLoop = true, float speedScale = 1.0f, float blendTime = 0.2f);
    void Play(const Animation* animation, bool isLoop = true, float speedScale = 1.0f, float blendTime = 0.2f);

    /// ブレンドせずに切り替え、最初から流す
    void SetAnimation(const std::string& animationName);

    void SetAnimation(const Animation* animation);

    void ResetAnimation();

    /// 次のUpdateで初期姿勢から作り直すので、Updateのあとに毎フレーム呼び、最後にPostUpdateSkeletonを呼ぶ
    void AddJointRotationOffset(const std::string& jointName, const Quaternion& offsetRotation);

    /// AddJointRotationOffsetのあと、子の骨とスキニングの行列を計算し直す
    void PostUpdateSkeleton();

    /// 指定した骨を、アニメーションで水平に動かさない
    void SetInPlaceJoint(const std::string& jointName);

    void Stop() { isPlaying_ = false; }
    void Resume() { isPlaying_ = true; }

    void SetSpeedScale(float speedScale) { speedScale_ = speedScale; }
    void SetIsLoop(bool isLoop) { isLoop_ = isLoop; }
    void SetEasing(EasingType type) { easingType_ = type; }

    void SetTransform(const WorldTransform& transform) { transform_ = transform; }
    void SetUVTransform(const UVTransform& uvTransform); // すべてのマテリアルに掛ける

    // ここからは、すべてのマテリアルにまとめて掛ける
    void SetTexture(const std::string& textureName);
    void SetEnvironmentMapTexture(const std::string& textureName);
    void SetToonRampTexture(const std::string& textureName);
    void SetDissolveTexture(const std::string& textureName);
    void SetNormalMapTexture(const std::string& textureName);

    void SetColor(const Vector4& color);
    void SetColor(uint32_t color);
    void SetBaseColor(const Vector4& color) { baseColor_ = color; }
    void SetBaseColor(uint32_t color);
    void SetEmissiveIntensity(float intensity);

    void SetEnableOutline(bool enable);
    void SetOutlineWidth(float width);
    void SetOutlineColor(const Vector4& color);
    void SetOutlineColor(uint32_t color);

    void SetEnableDissolve(bool enable);

    void SetRenderGroup(RenderGroup group) { renderGroup_ = group; }
    void SetBlendMode(BlendMode blendMode) { blendMode_ = blendMode; }

    // indexのマテリアルだけに掛ける
    void SetMaterialColor(size_t index, const Vector4& color);
    void SetMaterialColor(size_t index, uint32_t color);

    bool IsPlaying() const { return isPlaying_; }
    bool IsFinished() const { return isFinished_; }
    bool IsLoop() const { return isLoop_; }
    float GetAnimationTime() const { return animationTime_; }
    float GetNormalizedTime() const;
    float GetSpeedScale() const { return speedScale_; }

    WorldTransform& GetTransform() { return transform_; }
    const WorldTransform& GetTransform() const { return transform_; }

    const Skeleton& GetSkeleton() const { return skeleton_; }

    /// 見つからないときは、モデルのワールド行列を返す
    Matrix4x4 GetJointWorldMatrix(const std::string& jointName) const;

    /// ':'より前が付いた骨の名前を、後ろの名前から探す
    std::string FindJointName(std::string_view boneName) const;

    MaterialData* GetMaterialData(size_t index = 0);
    const MaterialData* GetMaterialData(size_t index = 0) const;

    MaterialHandle* GetMaterialHandle(size_t index = 0);
    Vector4* GetMaterialColorPtr(size_t index);
    size_t GetMaterialCount() const { return materials_.size(); }
    /// 同じモデルのほかのAnimationModelと、マテリアルの定数バッファを共有する
    void ShareMaterialsFrom(const AnimationModel* sourceModel);
    /// 定数バッファは自分の物のまま、中身とテクスチャの指定を写す
    void CopyMaterialsFrom(const AnimationModel* sourceModel);

    const Vector4& GetBaseColor() const { return baseColor_; }

    /// uvTransformDataを変えたあとに呼び、行列に直す
    void UpdateUV();

    float* GetSpeedScalePtr() { return &speedScale_; }
    bool* GetIsLoopPtr() { return &isLoop_; }

    const ModelData* GetModelData() const { return animeModelData_.modelData; }

    /// CPUで計算したパレットで動かした頂点の位置を、モデルの座標で返す
    Vector3 GetSkinnedVertexPosition(size_t meshIndex, size_t vertexIndex) const;

private:
    bool IsValidMaterialIndex(size_t index) const;

    /// SetInPlaceJointで指定した骨の水平の動きを、初期姿勢の位置に戻す
    void ApplyInPlace();

private:
    Engine* engine_ = nullptr;

    std::vector<MaterialHandle> materials_;

    AnimatedModelData animeModelData_;

    /// モデル全体の色
    Vector4 baseColor_ = { 1.0f, 1.0f, 1.0f, 1.0f };

    Skeleton skeleton_;
    SkinCluster skinCluster_;
    WorldTransform transform_;

    // 再生の状態
    float animationTime_ = 0.0f;
    float speedScale_ = 1.0f;
    bool isLoop_ = true;
    bool isPlaying_ = false;
    bool isFinished_ = false;
    EasingType easingType_ = EasingType::EaseLinear;

    // 切り替えるときにブレンドする、前のアニメーション
    const Animation* prevAnimation_ = nullptr; 
    float prevAnimationTime_ = 0.0f;           
    bool prevIsLoop_ = true;
    float prevSpeedScale_ = 1.0f;
    float blendDuration_ = 0.0f;               
    float blendTimer_ = 0.0f;                  
    bool isBlending_ = false;                  

    // その場で動かす骨と、その骨の親のモデル空間での向き
    std::optional<int32_t> inPlaceJointIndex_;
    Matrix4x4 inPlaceParentMatrix_ = Matrix4x4::MakeIdentity();
    Matrix4x4 inPlaceParentInverse_ = Matrix4x4::MakeIdentity();

    BlendMode blendMode_ = BlendMode::kBlendModeNone;
    RenderGroup renderGroup_ = RenderGroup::Opaque;
};

}