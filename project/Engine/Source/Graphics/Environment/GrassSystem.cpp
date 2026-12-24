#include "pch.h"
#include "GrassSystem.h"
#include "Engine.h"
#include "TextureManager.h"

namespace FS
{

GrassSystem::GrassSystem(Engine* engine, const std::string& windMapTextureName)
    : engine_(engine)
{
    engine_->GetRendererManager()->InitializeGrass();
    SetWindMapTexture(windMapTextureName);
}

void GrassSystem::Generate(const GrassGenerationData& genData, const std::string& heightMapName, const std::string& densityMapName)
{
    auto* rendererManager = engine_->GetRendererManager();

    uint32_t heightMapHandle = TextureManager::GetInstance().Get(heightMapName);
    uint32_t densityMapHandle = TextureManager::GetInstance().Get(densityMapName);

    rendererManager->GenerateGrass(genData, heightMapHandle, densityMapHandle);
}

void GrassSystem::Update()
{
    if (!engine_) return;

    auto* rendererManager = engine_->GetRendererManager();

    rendererManager->SetGrassRenderingParams(windMapTextureHandle_, materialData_, cullingData_);
}

void GrassSystem::SetWindMapTexture(const std::string& textureName)
{
    windMapTextureHandle_ = TextureManager::GetInstance().Get(textureName);
}

}
