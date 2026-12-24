#include "pch.h"
#include "AnimationData.h"
#include "DevError.h"
#include "TimeManager.h"
#include "GpuBufferFactory.h"
#include "MathUtils.h"
#include "ShaderDescriptorHeap.h"
#include "WorldTransform.h"

namespace FS
{

namespace
{
// キーの間は線形補間し、回転だけは球面線形補間にする
Vector3 Interpolate(const Vector3& start, const Vector3& end, float t)
{
    return Math::Lerp(start, end, t);
}

Quaternion Interpolate(const Quaternion& start, const Quaternion& end, float t)
{
    return Quaternion::Slerp(start, end, t);
}

template<typename tValue>
tValue CalculateValue(const std::vector<Keyframe<tValue>>& keyframes, float time)
{
    assert(!keyframes.empty()); // キーが無いと返す値が決まらない
    if (keyframes.size() == 1 || time <= keyframes[0].time)
    {
        return keyframes[0].value;
    }

    for (size_t index = 0; index < keyframes.size() - 1; ++index)
    {
        size_t nextIndex = index + 1;
        if (keyframes[index].time <= time && time <= keyframes[nextIndex].time)
        {
            float t = (time - keyframes[index].time) / (keyframes[nextIndex].time - keyframes[index].time);
            return Interpolate(keyframes[index].value, keyframes[nextIndex].value, t);
        }
    }

    return keyframes.back().value;
}
}

int32_t CreateJoint(const Node& node, std::optional<int32_t> parentIndex, std::vector<Joint>& joints)
{
    Joint joint;
    joint.name = node.name;
    joint.localMatrix = node.localMatrix;
    joint.skeletonSpaceMatrix = Matrix4x4::MakeIdentity();
    joint.transform = node.transform;
    joint.initialTransform = joint.transform;
    joint.index = static_cast<int32_t>(joints.size());
    joint.parent = parentIndex;
    joints.push_back(joint);
    for (const Node& childNode : node.children)
    {
        int32_t childIndex = CreateJoint(childNode, joint.index, joints);
        joints[joint.index].children.push_back(childIndex);
    }
    return joint.index;
}

Skeleton CreateSkeleton(const Node& rootNode)
{
    Skeleton skeleton;
    skeleton.root = CreateJoint(rootNode, {}, skeleton.joints);

    for (const Joint& joint : skeleton.joints)
    {
        skeleton.jointMap.emplace(joint.name, joint.index);
    }

    return skeleton;
}

namespace
{
// 初期姿勢から始めて、アニメーションにキーがある成分だけ上書きした姿勢
WorldTransform EvaluateJoint(const Joint& joint, const Animation& animation, float animationTime)
{
    WorldTransform transform = joint.initialTransform;
    auto it = animation.nodeAnimations.find(joint.name);
    if (it == animation.nodeAnimations.end())
    {
        return transform;
    }

    // キーが1つも無い成分をCalculateValueに渡すと範囲外を読むので、初期姿勢のままにする
    const NodeAnimation& nodeAnimation = it->second;
    if (!nodeAnimation.translate.keyframes.empty())
    {
        transform.translation_ = CalculateValue(nodeAnimation.translate.keyframes, animationTime);
    }
    if (!nodeAnimation.rotate.keyframes.empty())
    {
        transform.rotation_ = CalculateValue(nodeAnimation.rotate.keyframes, animationTime);
    }
    if (!nodeAnimation.scale.keyframes.empty())
    {
        transform.scale_ = CalculateValue(nodeAnimation.scale.keyframes, animationTime);
    }
    return transform;
}
}

void ApplyAnimation(Skeleton& skeleton, const Animation& animation, float animationTime)
{
    for (Joint& joint : skeleton.joints)
    {
        joint.transform = EvaluateJoint(joint, animation, animationTime);
    }
}

void ApplyBlendAnimation(
    Skeleton& skeleton,
    const Animation& previousAnimation, float previousTime,
    const Animation& currentAnimation, float currentTime,
    float blendFactor)
{
    for (Joint& joint : skeleton.joints)
    {
        // 初期値は前フレームの値ではなく、初期姿勢にしておく
        const WorldTransform previousTransform = EvaluateJoint(joint, previousAnimation, previousTime);
        const WorldTransform currentTransform = EvaluateJoint(joint, currentAnimation, currentTime);

        joint.transform.translation_ = Math::Lerp(previousTransform.translation_, currentTransform.translation_, blendFactor);
        joint.transform.rotation_ = Quaternion::Slerp(previousTransform.rotation_, currentTransform.rotation_, blendFactor);
        joint.transform.scale_ = Math::Lerp(previousTransform.scale_, currentTransform.scale_, blendFactor);
    }
}

void UpdateSkeleton(Skeleton& skeleton)
{
    // 親は子より前に並んでいるので、前から順に計算すれば親が先に決まる
    for (Joint& joint : skeleton.joints)
    {
        joint.localMatrix = Matrix4x4::MakeAffine(joint.transform.scale_, joint.transform.rotation_, joint.transform.translation_);
        if (joint.parent)
        {
            joint.skeletonSpaceMatrix = joint.localMatrix * skeleton.joints[*(joint.parent)].skeletonSpaceMatrix;
        }
        else
        {
            joint.skeletonSpaceMatrix = joint.localMatrix;
        }
    }
}

SkinCluster CreateSkinCluster(
    const Microsoft::WRL::ComPtr<ID3D12Device>& device,
    const Skeleton& skeleton,
    const ModelData& modelData,
    ShaderDescriptorHeap* shaderDescriptorHeap)
{
    SkinCluster skinCluster;

    // 今のフレームのパレット
    skinCluster.paletteResource = GpuBufferFactory::CreateBufferResource(
        device.Get(), sizeof(WellForGPU) * skeleton.joints.size());
    WellForGPU* mappedPalette = nullptr;
    DevError::FatalIfFailed(skinCluster.paletteResource->Map(0, nullptr, reinterpret_cast<void**>(&mappedPalette)), "Map");
    skinCluster.mappedPalette = { mappedPalette, skeleton.joints.size() };

    D3D12_SHADER_RESOURCE_VIEW_DESC paletteSrvDesc = {};
    paletteSrvDesc.Format = DXGI_FORMAT_UNKNOWN;
    paletteSrvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    paletteSrvDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
    paletteSrvDesc.Buffer.FirstElement = 0;
    paletteSrvDesc.Buffer.Flags = D3D12_BUFFER_SRV_FLAG_NONE;
    paletteSrvDesc.Buffer.NumElements = static_cast<uint32_t>(skeleton.joints.size());
    paletteSrvDesc.Buffer.StructureByteStride = sizeof(WellForGPU);

    skinCluster.paletteSrvIndex = shaderDescriptorHeap->CreateSRV(
        skinCluster.paletteResource.Get(), paletteSrvDesc);

    // 1フレーム前のパレット
    skinCluster.previousPaletteResource = GpuBufferFactory::CreateBufferResource(
        device.Get(), sizeof(WellForGPU) * skeleton.joints.size());
    WellForGPU* previousMappedPalette = nullptr;
    DevError::FatalIfFailed(skinCluster.previousPaletteResource->Map(0, nullptr, reinterpret_cast<void**>(&previousMappedPalette)), "Map");
    skinCluster.previousMappedPalette = { previousMappedPalette, skeleton.joints.size() };

    skinCluster.previousPaletteSrvIndex = shaderDescriptorHeap->CreateSRV(
        skinCluster.previousPaletteResource.Get(), paletteSrvDesc);

    skinCluster.palette.resize(skeleton.joints.size(),
        WellForGPU{ Matrix4x4::MakeIdentity(), Matrix4x4::MakeIdentity() });

    skinCluster.inverseBindPoseMatrices.resize(skeleton.joints.size());
    std::generate(skinCluster.inverseBindPoseMatrices.begin(),
        skinCluster.inverseBindPoseMatrices.end(), []() { return Matrix4x4::MakeIdentity(); });

    // 頂点ごとに効く骨と重み

    skinCluster.meshInfluences.resize(modelData.meshes.size());

    for (size_t i = 0; i < modelData.meshes.size(); ++i)
    {
        const auto& mesh = modelData.meshes[i];
        auto& influenceInfo = skinCluster.meshInfluences[i];

        influenceInfo.influenceResource = GpuBufferFactory::CreateBufferResource(
            device.Get(),
            sizeof(VertexInfluence) * mesh.vertices.size());

        VertexInfluence* mappedInfluence = nullptr;
        DevError::FatalIfFailed(influenceInfo.influenceResource->Map(0, nullptr, reinterpret_cast<void**>(&mappedInfluence)), "Map");
        std::memset(mappedInfluence, 0, sizeof(VertexInfluence) * mesh.vertices.size());

        influenceInfo.mappedInfluence = { mappedInfluence, mesh.vertices.size() };

        influenceInfo.influenceBufferView.BufferLocation = influenceInfo.influenceResource->GetGPUVirtualAddress();
        influenceInfo.influenceBufferView.SizeInBytes = uint32_t(sizeof(VertexInfluence) * mesh.vertices.size());
        influenceInfo.influenceBufferView.StrideInBytes = sizeof(VertexInfluence);

        for (const auto& jointWeight : mesh.skinClusterData)
        {
            auto it = skeleton.jointMap.find(jointWeight.first);
            if (it == skeleton.jointMap.end())
            {
                continue; // スケルトンに無い骨は使わない
            }

            skinCluster.inverseBindPoseMatrices[(*it).second] = jointWeight.second.inverseBindPoseMatrix;

            for (const auto& vertexWeight : jointWeight.second.vertexWeights)
            {
                auto& currentInfluence = influenceInfo.mappedInfluence[vertexWeight.vertexIndex];

                // 空いている枠に入れ、4つ埋まっていたら5本目からは捨てる
                for (uint32_t index = 0; index < kNumMaxInfluence; ++index)
                {
                    if (currentInfluence.weights[index] == 0.0f)
                    {
                        currentInfluence.weights[index] = vertexWeight.weight;
                        currentInfluence.jointIndices[index] = static_cast<int32_t>((*it).second);
                        break;
                    }
                }
            }
        }

        // 入れなかった骨の分があるので、重みの合計を1に直す
        for (auto& influence : influenceInfo.mappedInfluence)
        {
            float totalWeight = 0.0f;
            for (float w : influence.weights)
            {
                totalWeight += w;
            }

            if (totalWeight > 0.0f)
            {
                for (float& w : influence.weights)
                {
                    w /= totalWeight;
                }
            }
        }
    }

    return skinCluster;
}

void UpdateSkinCluster(SkinCluster& skinCluster, const Skeleton& skeleton)
{
    assert(skeleton.joints.size() <= skinCluster.inverseBindPoseMatrices.size());

    for (size_t jointIndex = 0; jointIndex < skeleton.joints.size(); ++jointIndex)
    {
        const Matrix4x4 skeletonSpaceMatrix =
            skinCluster.inverseBindPoseMatrices[jointIndex] * skeleton.joints[jointIndex].skeletonSpaceMatrix;
        skinCluster.palette[jointIndex].skeletonSpaceMatrix = skeletonSpaceMatrix;
        skinCluster.palette[jointIndex].skeletonSpaceInverseTransposeMatrix = Matrix4x4::Inverse(skeletonSpaceMatrix).Transpose();
    }
}

void UploadSkinCluster(SkinCluster& skinCluster)
{
    // 初めて書き込むときは前フレームがないので、今のパレットを前フレームとして扱う
    const std::vector<WellForGPU>& previousPalette =
        skinCluster.uploadedPalette.empty() ? skinCluster.palette : skinCluster.uploadedPalette;

    // GPU用のメモリは書き込むだけにして、読まない
    std::memcpy(skinCluster.previousMappedPalette.data(), previousPalette.data(), sizeof(WellForGPU) * previousPalette.size());
    std::memcpy(skinCluster.mappedPalette.data(), skinCluster.palette.data(), sizeof(WellForGPU) * skinCluster.palette.size());

    skinCluster.uploadedPalette = skinCluster.palette;
}

}
