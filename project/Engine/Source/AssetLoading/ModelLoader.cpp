#include "pch.h"
#include "ModelLoader.h"
#include "Logger.h"
#include "DevError.h"

namespace FS
{

ModelData ModelLoader::LoadModel(const std::string& filePath)
{
    LOG_INFO("\n-------------------- ModelLoader::LoadModel Start --------------------");
    LOG_INFO("Loading model from: {}", filePath);

    ModelData modelData;
    Assimp::Importer importer;

    std::filesystem::path path(filePath);
    std::string directoryPath = path.parent_path().string();

    // DirectX は UV の原点が左上なので、上下を反転して読む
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
        DevError::Report(std::format("モデルにメッシュが無い: {}", filePath));
        return modelData;
    }

    modelData.rootNode = ReadNode(scene->mRootNode);

    for (uint32_t meshIndex = 0; meshIndex < scene->mNumMeshes; ++meshIndex)
    {
        aiMesh* mesh = scene->mMeshes[meshIndex];
        MeshData meshPart;

        if (!mesh->HasNormals())
        {
            LOG_WARN("メッシュ '{}' ({} 番目) に法線が無いので、上向きの法線を使う: {}", mesh->mName.C_Str(), meshIndex, filePath);
        }
        if (!mesh->HasTextureCoords(0))
        {
            LOG_WARN("メッシュ '{}' ({} 番目) に UV が無いので、(0, 0) を使う: {}", mesh->mName.C_Str(), meshIndex, filePath);
        }

        ProcessMesh(mesh, meshPart);
        LoadMaterialForMesh(scene, mesh, meshPart, directoryPath);
        modelData.meshes.push_back(std::move(meshPart));
    }
    for (auto& meshPart : modelData.meshes)
    {
        CalculateSmoothNormals(meshPart.vertices);
    }

    LOG_INFO("Model loaded successfully: {}", filePath);
    LOG_INFO("-------------------- ModelLoader::LoadModel End ----------------------\n");

    return modelData;
}

void ModelLoader::ProcessMesh(aiMesh* mesh, MeshData& outMeshData)
{
    Vector3 minPos = { FLT_MAX, FLT_MAX, FLT_MAX };
    Vector3 maxPos = { -FLT_MAX, -FLT_MAX, -FLT_MAX };

    for (unsigned int i = 0; i < mesh->mNumVertices; ++i)
    {
        VertexData vertex;

        vertex.position.x = mesh->mVertices[i].x;
        vertex.position.y = mesh->mVertices[i].y;
        vertex.position.z = mesh->mVertices[i].z;
        vertex.position.w = 1.0f;

        // glTF と obj は右手系なので、X を反転して左手系にする
        // 法線・接線・ノード・骨も同じように反転する
        vertex.position.x *= -1;

        minPos.x = (std::min)(minPos.x, vertex.position.x);
        minPos.y = (std::min)(minPos.y, vertex.position.y);
        minPos.z = (std::min)(minPos.z, vertex.position.z);
        maxPos.x = (std::max)(maxPos.x, vertex.position.x);
        maxPos.y = (std::max)(maxPos.y, vertex.position.y);
        maxPos.z = (std::max)(maxPos.z, vertex.position.z);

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

    outMeshData.localAABB.min = minPos;
    outMeshData.localAABB.max = maxPos;

    // X を反転すると面が裏返るので、頂点の順番を入れ替える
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
        aiVector3D scale, translate;
        aiQuaternion rotate;
        bindPoseMatrixAssimp.Decompose(scale, rotate, translate);
        Matrix4x4 bindPoseMatrix = Matrix4x4::MakeAffine(
            { scale.x,scale.y,scale.z }, { rotate.x,-rotate.y,-rotate.z,rotate.w }, { -translate.x,translate.y,translate.z }
        );
        jointWeightData.inverseBindPoseMatrix = Matrix4x4::Inverse(bindPoseMatrix);

        // 頂点はメッシュごとに持つので、vertexId はそのまま使える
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

    const std::string pathStr = texturePath.C_Str();

    // "*0" のような名前は、モデルに埋め込まれたテクスチャ
    if (!pathStr.empty() && pathStr[0] == '*')
    {
        DevError::Report(std::format("モデルに埋め込まれたテクスチャには対応していない: {}\nテクスチャを別のファイルにして書き出し直す", directoryPath));
        return;
    }

    try
    {
        // モデルと同じフォルダにあるものとして探す
        const std::filesystem::path fullTexturePath = std::filesystem::path(directoryPath) / std::filesystem::path(pathStr).filename();
        outMeshData.textureData.textureFilePath = fullTexturePath.string();
    }
    catch (const std::system_error& e)
    {
        DevError::Report(std::format("テクスチャの場所を読めなかった: {} ({})", pathStr, e.what()));
    }
}

Node ModelLoader::ReadNode(aiNode* node)
{
    Node result;

    aiVector3D scale, translate;
    aiQuaternion rotate;
    node->mTransformation.Decompose(scale, rotate, translate);

    result.transform.scale_ = { scale.x, scale.y, scale.z };

    result.transform.rotation_ = { rotate.x, -rotate.y, -rotate.z, rotate.w };

    result.transform.translation_ = { -translate.x, translate.y, translate.z };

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
    std::map<std::tuple<float, float, float>, Vector3> normalMap;

    for (const auto& v : vertices)
    {
        auto key = std::make_tuple(v.position.x, v.position.y, v.position.z);
        normalMap[key] += v.normal;
    }

    for (auto& pair : normalMap)
    {
        pair.second = pair.second.Normalize();
    }

    for (auto& v : vertices)
    {
        auto key = std::make_tuple(v.position.x, v.position.y, v.position.z);
        v.smoothNormal = normalMap[key];
    }
}

}