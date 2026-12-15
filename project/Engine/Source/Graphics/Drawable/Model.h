#pragma once
#include "WorldTransform.h"
#include "BlendMode.h" 
#include "RenderCommon.h" 

namespace FS
{

class Engine;

/// 読み込んだモデルを1つ置いて描く
/// 最初は同じモデルのほかのModelとマテリアルを共有し、色などを変えたときに自分専用に作り直す
class Model
{
public:
    Model(Engine* engine, const std::string& modelName, std::source_location location = std::source_location::current());
    /// 読み込み済みのModelDataから作る
    Model(Engine* engine, const ModelData* modelData);
    ~Model() = default;

    void Draw();

    void SetTransform(const WorldTransform& transform) { transform_ = transform; }
    const WorldTransform& GetTransform() const { return transform_; }
    WorldTransform& GetTransform() { return transform_; }

    // ここからは、すべてのマテリアルにまとめて掛ける
    void SetTexture(const std::string& textureName);
    void SetEnvironmentMapTexture(const std::string& textureName);
    void SetToonRampTexture(const std::string& textureName);
    void SetDissolveTexture(const std::string& textureName);
    void SetNormalMapTexture(const std::string& textureName);

    /// sourceModelとマテリアルを共有する
    void ShareMaterialsFrom(const Model* sourceModel);
    /// 共有しているマテリアルを、自分専用に作り直す
    /// まとめて掛ける関数は中で呼ぶので、ふつうは自分で呼ばなくてよい
    void MakeMaterialUnique();

    void SetUVTransform(const UVTransform& uvTransform);

    void SetColor(const Vector4& color);
    void SetColor(uint32_t color);
    void SetEmissiveIntensity(float intensity);
    /// マテリアルは触らず、モデル自体の色を変える
    void SetBaseColor(const Vector4& color) { baseColor_ = color; }
    void SetBaseColor(uint32_t color);

    void SetEnableOutline(bool enable);
    void SetOutlineWidth(float width);
    void SetOutlineColor(const Vector4& color);
    void SetOutlineColor(uint32_t color);

    void SetEnableDissolve(bool enable);

    void SetRenderGroup(RenderGroup group) { renderGroup_ = group; }
    void SetBlendMode(BlendMode blendMode) { blendMode_ = blendMode; }
    void SetCullMode(CullMode mode) { cullMode_ = mode; }
    void SetDepthMode(DepthMode mode) { depthMode_ = mode; }

    // indexのマテリアルだけに掛ける
    void SetMaterialColor(size_t index, const Vector4& color);
    void SetMaterialColor(size_t index, uint32_t color);

    MaterialData* GetMaterialData(size_t index = 0);
    const MaterialData* GetMaterialData(size_t index = 0) const;

    MaterialHandle* GetMaterialHandle(size_t index = 0);

    const std::string& GetName() const { return name_; }

    const Vector4& GetBaseColor() const { return baseColor_; }

    size_t GetMaterialCount() const { return materials_.size(); }

    void ApplyRenderSettings(const RenderSettings& settings);

    const ModelData* GetModelData() const { return modelData_; }

private:
    bool IsValidMaterialIndex(size_t index) const;

private:
    Engine* engine_ = nullptr;
    const ModelData* modelData_ = nullptr;
    std::string name_;

    Vector4 baseColor_ = { 1.0f, 1.0f, 1.0f, 1.0f };

    /// メッシュごとに1つ
    std::vector<MaterialHandle> materials_;
    bool isMaterialsUnique_ = false;

    WorldTransform transform_;

    BlendMode blendMode_ = BlendMode::kBlendModeNone;
    RenderGroup renderGroup_ = RenderGroup::Opaque;
    CullMode cullMode_ = CullMode::Back;
    DepthMode depthMode_ = DepthMode::Write;
};

}