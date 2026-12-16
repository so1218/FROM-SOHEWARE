#pragma once
#include "VertexTypes.h"
#include "MaterialTypes.h"
#include "WorldTransform.h"

// 読み込んだモデルのメッシュとノード

namespace FS
{

struct TextureData
{
    std::string textureFilePath;
    uint32_t textureHandle = 0;
};

struct AABB
{
    Vector3 min;
    Vector3 max;
};

struct VertexWeightData
{
    float weight;
    uint32_t vertexIndex;
};

struct JointWeightData
{
    Matrix4x4 inverseBindPoseMatrix;
    std::vector<VertexWeightData> vertexWeights;
};

struct Node
{
    WorldTransform transform;
    Matrix4x4 localMatrix;
    std::string name;
    std::vector<Node> children;
    std::vector<unsigned int> meshIndices; // ModelData::meshesの番号
};

struct MeshData
{
    std::vector<VertexData> vertices;
    std::vector<uint32_t> indices;

    MaterialInstance material;
    TextureData textureData;

    /// ジョイント名ごとの、このメッシュの頂点のウェイト
    std::map<std::string, JointWeightData> skinClusterData;

    AABB localAABB;
};

struct ModelData
{
    std::vector<MeshData> meshes;

    /// モデルを使う全員で共有し、書きかえるときはMakeMaterialUniqueで複製する
    std::vector<MaterialInstance> defaultMaterials;

    Node rootNode;
};

}
