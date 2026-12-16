#include "pch.h"
#include "AnimationModel.h"
#include "TimeManager.h"
#include "ModelManager.h"
#include "AnimationManager.h"
#include "TextureManager.h"
#include "Engine.h"
#include "GraphicsDevice.h"
#include "Material.h"
#include "ShaderDescriptorHeap.h"
#include "DevError.h"

namespace FS
{

AnimationModel::AnimationModel(Engine* engine, const std::string& modelName, const std::string& animationName,
    std::source_location location)
    : AnimationModel(engine,
        ModelManager::GetInstance().Get(modelName, location),
        AnimationManager::GetInstance().Get(animationName))
{
}

AnimationModel::AnimationModel(Engine* engine, const ModelData* modelData, const Animation* animation)
    : engine_(engine)
{
    assert(engine_ != nullptr);
    assert(modelData != nullptr);
    assert(animation != nullptr);

    animeModelData_.modelData = modelData;
    animeModelData_.currentAnimation = animation;

    materials_.reserve(animeModelData_.modelData->meshes.size());
    for (const auto& mesh : animeModelData_.modelData->meshes)
    {
        MaterialInstance newMaterial = CreateMaterial(engine_->GetGraphicsDevice()->GetDevice());

        auto& textureManager = TextureManager::GetInstance();

        newMaterial.textureHandle = textureManager.Get("white1x1");
        newMaterial.envMapHandle = textureManager.Get("pureSky"); 
        newMaterial.toonRampHandle = textureManager.Get("toonRamp_01");    
        newMaterial.dissolveMapHandle = textureManager.Get("white1x1"); 
        newMaterial.normalMapHandle = textureManager.Get("white1x1");

        if (newMaterial.materialData)
        {
            newMaterial.materialData->uvTransform = newMaterial.uvTransformData.MakeMatrix();
        }

        materials_.push_back(newMaterial);
    }

    skeleton_ = CreateSkeleton(animeModelData_.modelData->rootNode);
    skinCluster_ = CreateSkinCluster(
        engine_->GetGraphicsDevice()->GetDevice(),
        skeleton_,
        *animeModelData_.modelData,
        engine_->GetShaderDescriptorHeap()
    );

    animationTime_ = 0.0f;
    isPlaying_ = true;
}

AnimationModel::~AnimationModel()
{
    if (engine_ && engine_->GetShaderDescriptorHeap())
    {
        engine_->GetShaderDescriptorHeap()->Free(skinCluster_.paletteSrvIndex);
        engine_->GetShaderDescriptorHeap()->Free(skinCluster_.previousPaletteSrvIndex);
    }
}

void AnimationModel::Update()
{
    const Animation* animation = animeModelData_.currentAnimation;
    const bool hasDuration = (animation != nullptr) && (animation->duration > 0.0f);

    if (isPlaying_)
    {
        // ブレンドの長さは再生速度によらず秒で数え、アニメーションの時間にだけ再生速度を掛ける
        const float deltaTime = TimeManager::GetInstance().GetDeltaTime();
        const float animationDeltaTime = deltaTime * speedScale_;

        if (hasDuration && !isFinished_)
        {
            const float duration = animation->duration;
            animationTime_ += animationDeltaTime;
            if (isLoop_)
            {
                animationTime_ = std::fmod(animationTime_, duration);
                if (animationTime_ < 0.0f)
                {
                    animationTime_ += duration;
                }
            }
            else if (animationTime_ >= duration)
            {
                animationTime_ = duration;
                isFinished_ = true;
            }
        }

        // 前のアニメーションも流し続け、ブレンドの時間が過ぎたら切り替えを終える
        if (isBlending_ && previousAnimation_)
        {
            blendTimer_ += deltaTime;
            previousAnimationTime_ += deltaTime * previousSpeedScale_;
            if (previousAnimation_->duration > 0.0f)
            {
                // ループしないアニメーションは最後の姿勢で止める
                previousAnimationTime_ = wasLooping_
                    ? std::fmod(previousAnimationTime_, previousAnimation_->duration)
                    : (std::min)(previousAnimationTime_, previousAnimation_->duration);
            }
            if (blendTimer_ >= blendDuration_)
            {
                isBlending_ = false;
                previousAnimation_ = nullptr;
            }
        }
    }

    // 止まっている間も毎フレーム初期姿勢から作り直す
    if (animation == nullptr)
    {
        for (Joint& joint : skeleton_.joints)
        {
            joint.transform = joint.initialTransform;
        }
    }
    else
    {
        // 再生位置にイージングをかける
        const float playbackTime = hasDuration
            ? Easing::Evaluate(easingType_, animationTime_ / animation->duration) * animation->duration
            : 0.0f;

        if (isBlending_ && previousAnimation_)
        {
            ApplyBlendAnimation(
                skeleton_,
                *previousAnimation_, previousAnimationTime_,
                *animation, playbackTime,
                blendTimer_ / blendDuration_
            );
        }
        else
        {
            ApplyAnimation(skeleton_, *animation, playbackTime);
        }
    }

    ApplyInPlace();

    UpdateSkeleton(skeleton_);
    UpdateSkinCluster(skinCluster_, skeleton_);
}

void AnimationModel::Draw()
{
    if (!engine_ || !animeModelData_.modelData) return;

    // 首や腕の補正まで終わった最終的な姿勢を、ここで1回だけGPUに送る
    UploadSkinCluster(skinCluster_);

    engine_->GetRendererManager()->SubmitAnimationModel(
        transform_,
        animeModelData_,
        skinCluster_,
        materials_,
        blendMode_,
        renderGroup_,
        baseColor_
    );
}


void AnimationModel::Play(const std::string& animationName, bool isLoop, float speedScale, float blendTime)
{
    const Animation* anim = AnimationManager::GetInstance().Get(animationName);
    if (anim)
    {
        Play(anim, isLoop, speedScale, blendTime);
    }
}

void AnimationModel::Play(const Animation* animation, bool isLoop, float speedScale, float blendTime)
{
    if (!animation) return;

    if (animeModelData_.currentAnimation == animation)
    {
        isLoop_ = isLoop;
        speedScale_ = speedScale;
        isPlaying_ = true;
        return;
    }

    if (blendTime > 0.0f && animeModelData_.currentAnimation != nullptr)
    {
        previousAnimation_ = animeModelData_.currentAnimation;
        previousAnimationTime_ = animationTime_;
        // 前のアニメーションは、前の再生のしかたのまま流す
        wasLooping_ = isLoop_;
        previousSpeedScale_ = speedScale_;
        blendDuration_ = blendTime;
        blendTimer_ = 0.0f;
        isBlending_ = true;
    }
    else
    {
        isBlending_ = false;
    }

    animeModelData_.currentAnimation = animation;
    isLoop_ = isLoop;
    speedScale_ = speedScale;

    ResetAnimation();
    isPlaying_ = true;
}

void AnimationModel::SetAnimation(const std::string& animationName)
{
    const Animation* anim = AnimationManager::GetInstance().Get(animationName);

    if (anim)
    {
        SetAnimation(anim);
    }
}

void AnimationModel::SetAnimation(const Animation* animation)
{
    if (animeModelData_.currentAnimation != animation)
    {
        animeModelData_.currentAnimation = animation;
        ResetAnimation();
    }
}

void AnimationModel::ResetAnimation()
{
    animationTime_ = 0.0f;
    isFinished_ = false;
}

void AnimationModel::AddJointRotationOffset(const std::string& jointName, const Quaternion& offsetRotation)
{
    auto it = skeleton_.jointMap.find(jointName);
    if (it != skeleton_.jointMap.end())
    {
        size_t jointIndex = it->second;
        // オフセットで回してから、アニメーションの回転で回す
        skeleton_.joints[jointIndex].transform.rotation_ =
            skeleton_.joints[jointIndex].transform.rotation_ * offsetRotation;
    }
}

void AnimationModel::PostUpdateSkeleton()
{
    UpdateSkeleton(skeleton_);
    UpdateSkinCluster(skinCluster_, skeleton_);
}

void AnimationModel::SetInPlaceJoint(const std::string& jointName)
{
    auto it = skeleton_.jointMap.find(jointName);
    if (it == skeleton_.jointMap.end())
    {
        DevError::Report(std::format("その場で動かす骨 \"{}\" がモデルに無いので、その場で動かす処理をしない\nモデルの骨の名前と合っているか確認する", jointName));
        inPlaceJointIndex_.reset();
        return;
    }
    inPlaceJointIndex_ = it->second;

    // 親までの初期姿勢をかけ合わせ、親の座標からモデルの座標への向きを求める
    inPlaceParentMatrix_ = Matrix4x4::MakeIdentity();
    for (std::optional<int32_t> parent = skeleton_.joints[it->second].parent; parent; parent = skeleton_.joints[*parent].parent)
    {
        const WorldTransform& initial = skeleton_.joints[*parent].initialTransform;
        inPlaceParentMatrix_ = inPlaceParentMatrix_ * Matrix4x4::MakeAffine(initial.scale_, initial.rotation_, initial.translation_);
    }
    inPlaceParentInverse_ = Matrix4x4::Inverse(inPlaceParentMatrix_);
}

void AnimationModel::ApplyInPlace()
{
    if (!inPlaceJointIndex_)
    {
        return;
    }

    // 初期姿勢からの動きをモデルの座標に直し、水平の成分だけ消して親の座標に戻す
    Joint& joint = skeleton_.joints[*inPlaceJointIndex_];
    const Vector3 localMove = joint.transform.translation_ - joint.initialTransform.translation_;
    Vector3 modelMove = inPlaceParentMatrix_.TransformVector(localMove);
    modelMove.x = 0.0f;
    modelMove.z = 0.0f;
    joint.transform.translation_ = joint.initialTransform.translation_ + inPlaceParentInverse_.TransformVector(modelMove);
}

std::string AnimationModel::FindJointName(std::string_view boneName) const
{
    for (const auto& [name, index] : skeleton_.jointMap)
    {
        const size_t separator = name.rfind(':');
        const std::string_view shortName = (separator == std::string::npos) ? std::string_view(name) : std::string_view(name).substr(separator + 1);
        if (shortName == boneName)
        {
            return name;
        }
    }
    return {};
}


void AnimationModel::SetUVTransform(const UVTransform& uvTransform)
{
    for (auto& material : materials_)
    {
        material.uvTransformData = uvTransform;
        if (material.materialData)
        {
            material.materialData->uvTransform = uvTransform.MakeMatrix();
        }
    }
}

void AnimationModel::SetTexture(const std::string& textureName)
{
    uint32_t handle = TextureManager::GetInstance().Get(textureName);

    for (auto& material : materials_)
    {
        material.textureHandle = handle;
    }
}

void AnimationModel::SetEnvironmentMapTexture(const std::string& textureName)
{
    uint32_t handle = TextureManager::GetInstance().Get(textureName);
    for (auto& material : materials_)
    {
        material.envMapHandle = handle;
    }
}

void AnimationModel::SetToonRampTexture(const std::string& textureName)
{
    uint32_t handle = TextureManager::GetInstance().Get(textureName);
    for (auto& material : materials_)
    {
        material.toonRampHandle = handle;
    }
}

void AnimationModel::SetDissolveTexture(const std::string& textureName)
{
    uint32_t handle = TextureManager::GetInstance().Get(textureName);
    for (auto& material : materials_)
    {
        material.dissolveMapHandle = handle;
    }
}

void AnimationModel::SetNormalMapTexture(const std::string& textureName)
{
    uint32_t handle = TextureManager::GetInstance().Get(textureName);
    for (auto& material : materials_)
    {
        material.normalMapHandle = handle;
    }
}

void AnimationModel::SetColor(const Vector4& color)
{
    for (auto& material : materials_)
    {
        if (material.materialData)
        {
            material.materialData->color = color;
        }
    }
}

void AnimationModel::SetColor(uint32_t color)
{
    SetColor(Math::Uint32ToColorVector(color));
}

void AnimationModel::SetBaseColor(uint32_t color) { baseColor_ = Math::Uint32ToColorVector(color); }

void AnimationModel::SetEmissiveIntensity(float intensity)
{
    for (auto& material : materials_)
    {
        if (material.materialData)
        {
            material.materialData->emissiveIntensity = intensity;
        }
    }
}

void AnimationModel::SetEnableOutline(bool enable)
{
    int flag = enable ? 1 : 0;
    for (auto& material : materials_)
    {
        if (material.materialData)
        {
            material.materialData->enableOutline = flag;
        }
    }
}

void AnimationModel::SetOutlineWidth(float width)
{
    for (auto& material : materials_)
    {
        if (material.materialData)
        {
            material.materialData->outlineWidth = width;
        }
    }
}

void AnimationModel::SetOutlineColor(const Vector4& color)
{
    for (auto& material : materials_)
    {
        if (material.materialData)
        {
            material.materialData->outlineColor = color;
        }
    }
}

void AnimationModel::SetOutlineColor(uint32_t color)
{
    SetOutlineColor(Math::Uint32ToColorVector(color));
}

void AnimationModel::SetEnableDissolve(bool enable)
{
    int flag = enable ? 1 : 0;
    for (auto& material : materials_)
    {
        if (material.materialData)
        {
            material.materialData->enableDissolve = flag;
        }
    }
}

void AnimationModel::UpdateUV()
{
    for (auto& material : materials_)
    {
        if (material.materialData)
        {
            material.materialData->uvTransform = material.uvTransformData.MakeMatrix();
        }
    }
}


void AnimationModel::ShareMaterialsFrom(const AnimationModel* sourceModel)
{
    // メッシュの数が違うモデルとは共有しない
    if (!sourceModel || sourceModel == this || sourceModel->materials_.size() != materials_.size()) return;

    materials_ = sourceModel->materials_;
}

void AnimationModel::CopyMaterialsFrom(const AnimationModel* sourceModel)
{
    if (!sourceModel || sourceModel == this || sourceModel->materials_.size() != materials_.size()) return;

    for (size_t i = 0; i < materials_.size(); ++i)
    {
        const MaterialInstance& source = sourceModel->materials_[i];
        if (!source.materialData) continue;

        MaterialInstance& material = materials_[i];
        // ShareMaterialsFromで共有していたら、書き換えると相手も変わるので作り直す
        if (!material.materialData || material.resource == source.resource)
        {
            MaterialInstance created = CreateMaterial(engine_->GetGraphicsDevice()->GetDevice());
            material.resource = created.resource;
            material.materialData = created.materialData;
        }

        Microsoft::WRL::ComPtr<ID3D12Resource> resource = material.resource;
        MaterialData* materialData = material.materialData;
        material = source;
        material.resource = resource;
        material.materialData = materialData;
        *materialData = *source.materialData;
    }
}

void AnimationModel::SetMaterialColor(size_t index, const Vector4& color)
{
    if (IsValidMaterialIndex(index) && materials_[index].materialData)
    {
        materials_[index].materialData->color = color;
    }
}

void AnimationModel::SetMaterialColor(size_t index, uint32_t color)
{
    SetMaterialColor(index, Math::Uint32ToColorVector(color));
}

float AnimationModel::GetNormalizedTime() const
{
    if (!animeModelData_.currentAnimation || animeModelData_.currentAnimation->duration <= 0.0f)
    {
        return 0.0f;
    }
    return animationTime_ / animeModelData_.currentAnimation->duration;
}

Matrix4x4 AnimationModel::GetJointWorldMatrix(const std::string& jointName) const
{
    auto it = skeleton_.jointMap.find(jointName);

    if (it != skeleton_.jointMap.end())
    {
        size_t jointIndex = (*it).second;
        Matrix4x4 boneSkeletonSpaceMatrix = skeleton_.joints[jointIndex].skeletonSpaceMatrix;

        return boneSkeletonSpaceMatrix * transform_.GetWorldMatrix();
    }

    return transform_.GetWorldMatrix();
}

MaterialData* AnimationModel::GetMaterialData(size_t index)
{
    if (!IsValidMaterialIndex(index)) return nullptr;
    return materials_[index].materialData;
}

const MaterialData* AnimationModel::GetMaterialData(size_t index) const
{
    if (!IsValidMaterialIndex(index)) return nullptr;
    return materials_[index].materialData;
}

MaterialInstance* AnimationModel::GetMaterial(size_t index)
{
    if (!IsValidMaterialIndex(index)) return nullptr;
    return &materials_[index];
}

Vector4* AnimationModel::GetMaterialColorPointer(size_t index)
{
    if (IsValidMaterialIndex(index) && materials_[index].materialData)
    {
        return &materials_[index].materialData->color;
    }
    return nullptr;
}

bool AnimationModel::IsValidMaterialIndex(size_t index) const
{
    return index < materials_.size();
}

Vector3 AnimationModel::GetSkinnedVertexPosition(size_t meshIndex, size_t vertexIndex) const
{
    const auto& mesh = animeModelData_.modelData->meshes[meshIndex];

    const Vector4& originalPosition = mesh.vertices[vertexIndex].position;

    const auto& influence = skinCluster_.meshInfluences[meshIndex].mappedInfluence[vertexIndex];

    Vector3 skinnedPosition = { 0.0f, 0.0f, 0.0f };

    for (int i = 0; i < kNumMaxInfluence; ++i)
    {
        float weight = influence.weights[i];
        if (weight <= 0.0f) continue;

        int32_t jointIndex = influence.jointIndices[i];

        const Matrix4x4& jointMatrix = skinCluster_.palette[jointIndex].skeletonSpaceMatrix;

        Vector3 transformedPosition;
        transformedPosition.x = originalPosition.x * jointMatrix.m[0][0] + originalPosition.y * jointMatrix.m[1][0] + originalPosition.z * jointMatrix.m[2][0] + 1.0f * jointMatrix.m[3][0];
        transformedPosition.y = originalPosition.x * jointMatrix.m[0][1] + originalPosition.y * jointMatrix.m[1][1] + originalPosition.z * jointMatrix.m[2][1] + 1.0f * jointMatrix.m[3][1];
        transformedPosition.z = originalPosition.x * jointMatrix.m[0][2] + originalPosition.y * jointMatrix.m[1][2] + originalPosition.z * jointMatrix.m[2][2] + 1.0f * jointMatrix.m[3][2];

        skinnedPosition.x += transformedPosition.x * weight;
        skinnedPosition.y += transformedPosition.y * weight;
        skinnedPosition.z += transformedPosition.z * weight;
    }

    return skinnedPosition;
}

}