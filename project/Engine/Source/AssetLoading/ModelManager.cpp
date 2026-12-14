#include "pch.h"
#include "ModelManager.h"
#include "DevError.h"
#include "ModelLoader.h"
#include "AssetFiles.h"
#include "TextureManager.h" 
#include "Engine.h" 
#include "GraphicsDevice.h"
#include "Material.h"
#include "Logger.h"

namespace FS
{

void ModelManager::LoadAllModels(Engine* engine)
{
    engine_ = engine;
    [[maybe_unused]] const auto startTime = std::chrono::steady_clock::now();

    for (const std::filesystem::path& path : CollectAssetFiles("Models", { ".gltf", ".obj" }))
    {
        // メッシュがない glTF は AnimationManager が読む
        if (!ContainsMesh(path)) continue;

        Load(GetAssetName(path), path.generic_string());
    }

    LOG_INFO("モデルを {} 個読んだ: {:.2f} 秒", models_.size(), SecondsSince(startTime));
}

void ModelManager::Load(const std::string& name, const std::string& path)
{
    if (models_.contains(name))
    {
        DevError::Report(std::format("モデルの名前 \"{}\" が重なっているので、{} は読まなかった\nファイルの名前を変える", name, path));
        return;
    }

    LOG_INFO("モデルを読む: {}", path);
    ModelLoader loader;
    ModelData data = loader.LoadModel(path.c_str());

    // 読めなかったときは ModelLoader が知らせているので、登録しない
    if (data.meshes.empty())
    {
        return;
    }

    // Model が最初に使うマテリアルを、メッシュごとに作っておく
    auto& texManager = TextureManager::GetInstance();
    for (size_t i = 0; i < data.meshes.size(); ++i)
    {
        MaterialHandle defMat = CreateMaterial(engine_->GetGraphicsDevice()->GetDevice());

        defMat.textureHandle = texManager.Get("white1x1");
        defMat.envMapHandle = texManager.Get("pureSky");
        defMat.toonRampHandle = texManager.Get("toonRamp_01");
        defMat.dissolveMapHandle = texManager.Get("white1x1");
        defMat.normalMapHandle = texManager.Get("white1x1");

        if (defMat.materialData)
        {
            defMat.materialData->uvTransform = defMat.uvTransformData.MakeMatrix();
        }

        data.defaultMaterials.push_back(defMat);
    }

    models_[name] = std::make_unique<ModelData>(std::move(data));
}

const ModelData* ModelManager::Get(const std::string& name, std::source_location location) const
{
    auto it = models_.find(name);
    if (it == models_.end())
    {
        DevError::Report(std::format("モデル \"{}\" が見つからない\nAssets/Models にその名前のモデルがあるか確認する", name), location);
        return nullptr;
    }
    return it->second.get();
}

std::vector<std::string> ModelManager::GetLoadedModelNames() const
{
    std::vector<std::string> names;
    for (const auto& pair : models_)
    {
        names.push_back(pair.first);
    }
    return names;
}

void ModelManager::Clear()
{
    models_.clear();
}

}