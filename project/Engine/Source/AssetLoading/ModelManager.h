#pragma once
#include "Structures.h" 

namespace FS
{

class Engine;

/// 読み込んだモデルを、ファイル名で引けるように持つ
class ModelManager
{
public:
    static ModelManager& GetInstance()
    {
        static ModelManager instance;
        return instance;
    }

    ModelManager(const ModelManager&) = delete;
    ModelManager& operator=(const ModelManager&) = delete;

    /// Engine/Assets/Models と Assets/Models の .gltf と .obj をすべて読む
    void LoadAllModels(Engine* engine);

    /// 同じ名前がもうあるときは、読まずにエラーを出す
    void Load(const std::string& name, const std::string& path);

    /// 見つからないときは、エラーを出して nullptr を返す
    const ModelData* Get(const std::string& name, std::source_location location = std::source_location::current()) const;

    /// 並び順は決まっていない
    std::vector<std::string> GetLoadedModelNames() const;

    void Clear();

private:
    ModelManager() = default;
    ~ModelManager() = default;

    Engine* engine_ = nullptr;

    std::unordered_map<std::string, std::unique_ptr<ModelData>> models_;
};

}