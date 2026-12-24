#pragma once
#include "Quaternion.h"
#include "Structures.h"
#include "WorldTransform.h"

namespace FS
{

class ShaderDescriptorHeap;

/// 1つの頂点に効く骨の数の上限
static uint32_t constexpr kNumMaxInfluence = 4;

template<typename tValue>
struct Keyframe
{
    float time; // 秒
    tValue value;
};

using KeyframeVector3 = Keyframe<Vector3>;
using KeyframeQuaternion = Keyframe <Quaternion>;

template<typename tValue>
struct AnimationCurve
{
    std::vector< Keyframe <tValue>> keyframes;
};

struct NodeAnimation
{
    AnimationCurve<Vector3> translate;
    AnimationCurve<Quaternion> rotate;
    AnimationCurve<Vector3> scale;
};

struct Animation
{
    float duration; // 全体の長さ(秒)
    /// キーはノードの名前
    std::map<std::string, NodeAnimation> nodeAnimations;
    std::string rootNodeName;
};

struct AnimatedModelData
{
    const ModelData* modelData = nullptr;
    const Animation* currentAnimation = nullptr;
};

struct Joint
{
    WorldTransform transform;
    WorldTransform initialTransform; // アニメーションにキーが無い成分は、この姿勢のまま
    Matrix4x4 localMatrix;
    Matrix4x4 skeletonSpaceMatrix;
    std::string name;
    std::vector<int32_t> children;
    int32_t index;
    std::optional<int32_t> parent; // ルートの骨はnullopt
};

struct Skeleton
{
    int32_t root;
    std::map<std::string, int32_t> jointMap; // キーは骨の名前
    std::vector<Joint> joints; // 親は子より前に並ぶ
};

struct VertexInfluence
{
    std::array<float, kNumMaxInfluence> weights;
    std::array<int32_t, kNumMaxInfluence> jointIndices;
};

/// 1つの骨のスキニングの行列で、GPUのパレットに並べる
struct WellForGPU
{
    Matrix4x4 skeletonSpaceMatrix; // 位置に掛ける
    Matrix4x4 skeletonSpaceInverseTransposeMatrix; // 法線に掛ける
};

/// スキニングでGPUに渡す、頂点の重みと骨の行列
struct SkinCluster
{
    /// メッシュごとの、頂点に効く骨と重み
    struct MeshInfluence
    {
        Microsoft::WRL::ComPtr<ID3D12Resource> influenceResource;
        D3D12_VERTEX_BUFFER_VIEW influenceBufferView;
        std::span<VertexInfluence> mappedInfluence;
    };
    std::vector<MeshInfluence> meshInfluences;

    std::vector<Matrix4x4> inverseBindPoseMatrices;

    /// CPUで計算した最新のパレットで、GPU用のメモリより速く読める
    std::vector<WellForGPU> palette;
    /// 最後にGPUへ書き込んだパレットで、次に書き込むときに1フレーム前のパレットになる
    std::vector<WellForGPU> uploadedPalette;

    // 今のフレームのパレット
    Microsoft::WRL::ComPtr<ID3D12Resource> paletteResource;
    std::span<WellForGPU> mappedPalette;
    uint32_t paletteSrvIndex;

    // 1フレーム前のパレット
    Microsoft::WRL::ComPtr<ID3D12Resource> previousPaletteResource;
    std::span<WellForGPU> previousMappedPalette;
    uint32_t previousPaletteSrvIndex;
};

Skeleton CreateSkeleton(const Node& rootNode);

void ApplyAnimation(Skeleton& skeleton, const Animation& animation, float animationTime);
/// blendFactorが0でprevAnimation、1でcurrentAnimationの姿勢になる
void ApplyBlendAnimation(
    Skeleton& skeleton,
    const Animation& previousAnimation, float previousTime,
    const Animation& currentAnimation, float currentTime,
    float blendFactor);
void UpdateSkeleton(Skeleton& skeleton);
SkinCluster CreateSkinCluster(
    const Microsoft::WRL::ComPtr<ID3D12Device>& device,
    const Skeleton& skeleton,
    const ModelData& modelData,
    ShaderDescriptorHeap* shaderDescriptorHeap);
/// CPUでスケルトンからパレットを計算するだけなので、1フレームに何度呼んでもよい
void UpdateSkinCluster(SkinCluster& skinCluster, const Skeleton& skeleton);
/// 計算したパレットをGPUに書き込み、前フレームのパレットもここで決まるので1フレームに1回だけ呼ぶ
void UploadSkinCluster(SkinCluster& skinCluster);

}
