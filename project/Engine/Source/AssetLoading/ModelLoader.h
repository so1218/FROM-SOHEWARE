#pragma once
#include "Structures.h"

namespace FS
{

/// AssimpでglTFとobjを読み、左手系のModelDataにする
class ModelLoader
{
public:
    /// 読めなかったときはエラーを出し、meshesが空のModelDataを返す
    ModelData LoadModel(const std::string& filePath);

private:
    void ProcessMesh(aiMesh* mesh, MeshData& outMeshData);

    void LoadMaterialForMesh(const aiScene* scene, aiMesh* mesh, MeshData& outMeshData, const std::string& directoryPath);

    Node ReadNode(aiNode* node);

    /// 同じ位置の頂点の法線を平均してsmoothNormalに入れ、アウトラインが継ぎ目で割れないようにする
    void CalculateSmoothNormals(std::vector<VertexData>& vertices);
};

}
