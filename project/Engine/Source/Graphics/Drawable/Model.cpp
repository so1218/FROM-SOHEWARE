#include "pch.h"
#include "Model.h"
#include "ModelManager.h"
#include "TextureManager.h"
#include "Engine.h"
#include "GraphicsDevice.h"
#include "Material.h"

namespace FS
{

Model::Model(Engine* engine, const std::string& modelName, std::source_location location)
    : Model(engine, ModelManager::GetInstance().Get(modelName, location))
{
    name_ = modelName;
}

Model::Model(Engine* engine, const ModelData* modelData)
    : engine_(engine), modelData_(modelData)
{
    if (!modelData_ || !engine_) return;

    materials_ = modelData_->defaultMaterials;
    isMaterialsUnique_ = false;
}

void Model::Draw()
{
    if (!modelData_ || !engine_) return;

    engine_->GetRendererManager()->SubmitModel(
        transform_,
        *modelData_,
        materials_,
        blendMode_,
        cullMode_,
        depthMode_,
        renderGroup_,
        baseColor_
    );
}


void Model::SetUVTransform(const UVTransform& uvTransform)
{
    MakeMaterialUnique();

    for (auto& material : materials_)
    {
        material.uvTransformData = uvTransform;
        if (material.materialData)
        {
            material.materialData->uvTransform = uvTransform.MakeMatrix();
        }
    }
}

void Model::SetTexture(const std::string& textureName)
{
    MakeMaterialUnique();

    uint32_t handle = TextureManager::GetInstance().Get(textureName);

    for (auto& material : materials_)
    {
        material.textureHandle = handle;
    }
}

void Model::SetEnvironmentMapTexture(const std::string& textureName)
{
    MakeMaterialUnique();

    uint32_t handle = TextureManager::GetInstance().Get(textureName);
    for (auto& material : materials_)
    {
        material.envMapHandle = handle;
    }
}

void Model::SetToonRampTexture(const std::string& textureName)
{
    MakeMaterialUnique();

    uint32_t handle = TextureManager::GetInstance().Get(textureName);
    for (auto& material : materials_)
    {
        material.toonRampHandle = handle;
    }
}

void Model::SetDissolveTexture(const std::string& textureName)
{
    MakeMaterialUnique();

    uint32_t handle = TextureManager::GetInstance().Get(textureName);
    for (auto& material : materials_)
    {
        material.dissolveMapHandle = handle;
    }
}

void Model::SetNormalMapTexture(const std::string& textureName)
{
    MakeMaterialUnique();

    uint32_t handle = TextureManager::GetInstance().Get(textureName);
    for (auto& material : materials_)
    {
        material.normalMapHandle = handle;
    }
}

void Model::ShareMaterialsFrom(const Model* sourceModel)
{
    if (!sourceModel) return;

    // ハンドルを写すだけなので、同じMaterialDataを指す
    this->materials_ = sourceModel->materials_;

    this->isMaterialsUnique_ = false;
}

void Model::MakeMaterialUnique()
{
    if (isMaterialsUnique_) return;

    std::vector<MaterialInstance> newMaterials;
    newMaterials.reserve(materials_.size());

    for (const auto& oldMaterial : materials_)
    {
        MaterialInstance newMaterial = CreateMaterial(engine_->GetGraphicsDevice()->GetDevice());

        newMaterial.textureName = oldMaterial.textureName;
        newMaterial.textureHandle = oldMaterial.textureHandle;
        newMaterial.envMapName = oldMaterial.envMapName;
        newMaterial.envMapHandle = oldMaterial.envMapHandle;
        newMaterial.toonRampName = oldMaterial.toonRampName;
        newMaterial.toonRampHandle = oldMaterial.toonRampHandle;
        newMaterial.dissolveMapName = oldMaterial.dissolveMapName;
        newMaterial.dissolveMapHandle = oldMaterial.dissolveMapHandle;
        newMaterial.normalMapName = oldMaterial.normalMapName;
        newMaterial.normalMapHandle = oldMaterial.normalMapHandle;

        newMaterial.uvTransformData = oldMaterial.uvTransformData;

        if (newMaterial.materialData && oldMaterial.materialData)
        {
            *(newMaterial.materialData) = *(oldMaterial.materialData);
        }

        newMaterials.push_back(newMaterial);
    }

    materials_ = newMaterials;
    isMaterialsUnique_ = true;
}

void Model::SetColor(const Vector4& color)
{
    MakeMaterialUnique();

    for (auto& material : materials_)
    {
        if (material.materialData)
        {
            material.materialData->color = color;
        }
    }
}

void Model::SetColor(uint32_t color)
{
    SetColor(Math::Uint32ToColorVector(color));
}

void Model::SetBaseColor(uint32_t color) { baseColor_ = Math::Uint32ToColorVector(color); }

void Model::SetEmissiveIntensity(float intensity)
{
    MakeMaterialUnique();

    for (auto& material : materials_)
    {
        if (material.materialData)
        {
            material.materialData->emissiveIntensity = intensity;
        }
    }
}

void Model::SetEnableOutline(bool enable)
{
    MakeMaterialUnique();

    int flag = enable ? 1 : 0;
    for (auto& material : materials_)
    {
        if (material.materialData)
        {
            material.materialData->enableOutline = flag;
        }
    }
}

void Model::SetOutlineWidth(float width)
{
    MakeMaterialUnique();

    for (auto& material : materials_)
    {
        if (material.materialData)
        {
            material.materialData->outlineWidth = width;
        }
    }
}

void Model::SetOutlineColor(const Vector4& color)
{
    MakeMaterialUnique();

    for (auto& material : materials_)
    {
        if (material.materialData)
        {
            material.materialData->outlineColor = color;
        }
    }
}

void Model::SetOutlineColor(uint32_t color)
{
    SetOutlineColor(Math::Uint32ToColorVector(color));
}

void Model::SetEnableDissolve(bool enable)
{
    MakeMaterialUnique();

    int flag = enable ? 1 : 0;
    for (auto& material : materials_)
    {
        if (material.materialData)
        {
            material.materialData->enableDissolve = flag;
        }
    }
}


void Model::SetMaterialColor(size_t index, const Vector4& color)
{
    MakeMaterialUnique();

    if (IsValidMaterialIndex(index) && materials_[index].materialData)
    {
        materials_[index].materialData->color = color;
    }
}

void Model::SetMaterialColor(size_t index, uint32_t color)
{
    SetMaterialColor(index, Math::Uint32ToColorVector(color));
}

MaterialData* Model::GetMaterialData(size_t index)
{
    if (!IsValidMaterialIndex(index)) return nullptr;
    return materials_[index].materialData;
}

const MaterialData* Model::GetMaterialData(size_t index) const
{
    if (!IsValidMaterialIndex(index)) return nullptr;
    return materials_[index].materialData;
}

MaterialInstance* Model::GetMaterial(size_t index)
{
    if (!IsValidMaterialIndex(index)) return nullptr;
    return &materials_[index];
}

bool Model::IsValidMaterialIndex(size_t index) const
{
    return index < materials_.size();
}

void Model::ApplyRenderSettings(const RenderSettings& settings)
{
    SetBlendMode(settings.blendMode);
    SetCullMode(settings.cullMode);
    SetDepthMode(settings.depthMode);
    SetRenderGroup(settings.renderGroup);
}

}
