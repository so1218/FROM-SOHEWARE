#include "pch.h"
#include "ModelLoader.h"
#include "Logger.h"
#include "DevError.h"

namespace FS
{

ModelData ModelLoader::LoadModel(const std::string& filePath)
{
    ModelData modelData;
    Assimp::Importer importer;

    std::filesystem::path path(filePath);
    std::string directoryPath = path.parent_path().string();

    // DirectXはUVの原点が左上なので、上下を反転して読む
    const aiScene* scene = importer.ReadFile(
        filePath,
        aiProcess_Triangulate |
        aiProcess_FlipUVs |
        aiProcess_CalcTangentSpace
    );

    if (!scene || scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE || !scene->mRootNode)
    {
        DevError::Report(std::format("モデルを読めなかった: {}\n{}", filePath, importer.GetErrorString()));
        return modelData;
    }

    if (!scene->HasMeshes())
    {
        DevError::Report(std::format("モデルにメッシュが無いので、読まなかった: {}\nアニメーションだけのファイルなら、メッシュを含めずに書き出し直す", filePath));
        return modelData;
    }

    modelData.rootNode = ReadNode(scene->mRootNode);

    for (uint32_t meshIndex = 0; meshIndex < scene->mNumMeshes; ++meshIndex)
    {
        aiMesh* mesh = scene->mMeshes[meshIndex];
        MeshData meshPart;

        if (!mesh->HasNormals())
        {
            LOG_WARN("{} 番目のメッシュ \"{}\" に法線が無いので、上向きの法線を使う: {}", meshIndex, mesh->mName.C_Str(), filePath);
        }
        if (!mesh->HasTextureCoords(0))
        {
            LOG_WARN("{} 番目のメッシュ \"{}\" に UV が無いので、UV を 0 にする: {}", meshIndex, mesh->mName.C_Str(), filePath);
        }

        ProcessMesh(mesh, meshPart);
        LoadMaterialForMesh(scene, mesh, meshPart, directoryPath);
        modelData.meshes.push_back(std::move(meshPart));
    }
    for (auto& meshPart : modelData.meshes)
    {
        CalculateSmoothNormals(meshPart.vertices);
    }

    return modelData;
}

void ModelLoader::ProcessMesh(aiMesh* mesh, MeshData& outMeshData)
{
    Vector3 minPosition = { FLT_MAX, FLT_MAX, FLT_MAX };
    Vector3 maxPosition = { -FLT_MAX, -FLT_MAX, -FLT_MAX };

    for (unsigned int i = 0; i < mesh->mNumVertices; ++i)
    {
        VertexData vertex;

        vertex.position.x = mesh->mVertices[i].x;
        vertex.position.y = mesh->mVertices[i].y;
        vertex.position.z = mesh->mVertices[i].z;
        vertex.position.w = 1.0f;

        // glTFとobjは右手系なので、Xを反転して左手系にし、法線と接線、ノード、骨も同じように反転する
        vertex.position.x *= -1;

        minPosition.x = (std::min)(minPosition.x, vertex.position.x);
        minPosition.y = (std::min)(minPosition.y, vertex.position.y);
        minPosition.z = (std::min)(minPosition.z, vertex.position.z);
        maxPosition.x = (std::max)(maxPosition.x, vertex.position.x);
        maxPosition.y = (std::max)(maxPosition.y, vertex.position.y);
        maxPosition.z = (std::max)(maxPosition.z, vertex.position.z);

        if (mesh->HasNormals())
        {
            vertex.normal = { mesh->mNormals[i].x, mesh->mNormals[i].y, mesh->mNormals[i].z };
            vertex.normal.x *= -1.0f;
        }
        else
        {
            vertex.normal = { 0.0f, 1.0f, 0.0f };
        }

        if (mesh->HasTextureCoords(0))
        {
            vertex.texcoord = { mesh->mTextureCoords[0][i].x, mesh->mTextureCoords[0][i].y };
        }
        else
        {
            vertex.texcoord = { 0.0f, 0.0f };
        }

        if (mesh->HasTangentsAndBitangents())
        {
            vertex.tangent.x = mesh->mTangents[i].x * -1.0f;
            vertex.tangent.y = mesh->mTangents[i].y;
            vertex.tangent.z = mesh->mTangents[i].z;
        }
        else
        {
            vertex.tangent = { 0.0f, 0.0f, 0.0f };
        }

        if (mesh->HasVertexColors(0))
        {
            vertex.color.x = mesh->mColors[0][i].r;
            vertex.color.y = mesh->mColors[0][i].g;
            vertex.color.z = mesh->mColors[0][i].b;
            vertex.color.w = mesh->mColors[0][i].a;
        }
        else
        {
            vertex.color = { 1.0f, 1.0f, 1.0f, 1.0f };
        }

        outMeshData.vertices.push_back(vertex);
    }

    outMeshData.localAABB.min = minPosition;
    outMeshData.localAABB.max = maxPosition;

    // Xを反転すると面が裏返るので、頂点の順番を入れ替える
    for (unsigned int i = 0; i < mesh->mNumFaces; ++i)
    {
        aiFace face = mesh->mFaces[i];
        if (face.mNumIndices == 3)
        {
            outMeshData.indices.push_back(face.mIndices[0]);
            outMeshData.indices.push_back(face.mIndices[2]);
            outMeshData.indices.push_back(face.mIndices[1]);
        }
    }

    for (uint32_t boneIndex = 0; boneIndex < mesh->mNumBones; ++boneIndex)
    {
        aiBone* bone = mesh->mBones[boneIndex];
        std::string jointName = bone->mName.C_Str();
        JointWeightData& jointWeightData = outMeshData.skinClusterData[jointName];

        aiMatrix4x4 bindPoseMatrixAssimp = bone->mOffsetMatrix.Inverse();
        aiVector3D scale, translation;
        aiQuaternion rotation;
        bindPoseMatrixAssimp.Decompose(scale, rotation, translation);
        Matrix4x4 bindPoseMatrix = Matrix4x4::MakeAffine(
            { scale.x,scale.y,scale.z }, { rotation.x,-rotation.y,-rotation.z,rotation.w }, { -translation.x,translation.y,translation.z }
        );
        jointWeightData.inverseBindPoseMatrix = Matrix4x4::Inverse(bindPoseMatrix);

        // 頂点はメッシュごとに持つので、vertexIdはそのまま使える
        for (uint32_t weightIndex = 0; weightIndex < bone->mNumWeights; ++weightIndex)
        {
            outMeshData.skinClusterData[jointName].vertexWeights.push_back(
                { bone->mWeights[weightIndex].mWeight, bone->mWeights[weightIndex].mVertexId }
            );
        }
    }
}

void ModelLoader::LoadMaterialForMesh(const aiScene* scene, aiMesh* mesh, MeshData& outMeshData, const std::string& directoryPath)
{
    outMeshData.textureData.textureFilePath = "";

    // 使うのはベースカラーだけで、法線マップなどはマテリアルの設定で指定する
    aiMaterial* material = scene->mMaterials[mesh->mMaterialIndex];
    aiString texturePath;
    if (material->GetTexture(aiTextureType_BASE_COLOR, 0, &texturePath) != AI_SUCCESS &&
        material->GetTexture(aiTextureType_DIFFUSE, 0, &texturePath) != AI_SUCCESS)
    {
        return;
    }

    const std::string pathString = texturePath.C_Str();

    // "*0"のような名前は、モデルに埋め込まれたテクスチャ
    if (!pathString.empty() && pathString[0] == '*')
    {
        DevError::Report(std::format("モデルに埋め込まれたテクスチャには対応していない: {}\nテクスチャを別のファイルにして書き出し直す", directoryPath));
        return;
    }

    try
    {
        // モデルと同じフォルダにあるものとして探す
        const std::filesystem::path fullTexturePath = std::filesystem::path(directoryPath) / std::filesystem::path(pathString).filename();
        outMeshData.textureData.textureFilePath = fullTexturePath.string();
    }
    catch (const std::system_error& error)
    {
        DevError::Report(std::format("テクスチャのパスを読めなかったので、テクスチャを付けない: {}\n{}", pathString, error.what()));
    }
}

Node ModelLoader::ReadNode(aiNode* node)
{
    Node result;

    aiVector3D scale, translation;
    aiQuaternion rotation;
    node->mTransformation.Decompose(scale, rotation, translation);

    result.transform.scale_ = { scale.x, scale.y, scale.z };

    result.transform.rotation_ = { rotation.x, -rotation.y, -rotation.z, rotation.w };

    result.transform.translation_ = { -translation.x, translation.y, translation.z };

    result.localMatrix = Matrix4x4::MakeAffine(
        result.transform.scale_,
        result.transform.rotation_,
        result.transform.translation_
    );

    result.name = node->mName.C_Str();

    result.meshIndices.resize(node->mNumMeshes);
    for (unsigned int i = 0; i < node->mNumMeshes; ++i)
    {
        result.meshIndices[i] = node->mMeshes[i];
    }

    result.children.resize(node->mNumChildren);

    for (uint32_t childIndex = 0; childIndex < node->mNumChildren; ++childIndex)
    {
        result.children[childIndex] = ReadNode(node->mChildren[childIndex]);
    }

    return result;
}

void ModelLoader::CalculateSmoothNormals(std::vector<VertexData>& vertices)
{
    std::map<std::tuple<float, float, float>, Vector3> smoothNormalByPosition;

    for (const auto& vertex : vertices)
    {
        auto key = std::make_tuple(vertex.position.x, vertex.position.y, vertex.position.z);
        smoothNormalByPosition[key] += vertex.normal;
    }

    for (auto& pair : smoothNormalByPosition)
    {
        pair.second = pair.second.Normalize();
    }

    for (auto& vertex : vertices)
    {
        auto key = std::make_tuple(vertex.position.x, vertex.position.y, vertex.position.z);
        vertex.smoothNormal = smoothNormalByPosition[key];
    }
}

}
