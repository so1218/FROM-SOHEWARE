#include "pch.h"
#include "SkyboxRenderer.h"
#include "DevError.h"
#include "GraphicsDevice.h"
#include "CommandManager.h"
#include "PSOManager.h"
#include "RootSignatureManager.h"
#include "LightManager.h"
#include "ShaderDescriptorHeap.h"
#include "FrameConstants.h"
#include "GpuBufferFactory.h"
#include "PostEffectManager.h"
#include "ShapeGenerator.h"
#include "Material.h"
#include "PIXColors.h"

namespace FS
{

void SkyboxRenderer::Initialize(const RenderEnvironment& env)
{
    std::vector<VertexData> vertices;
    std::vector<uint32_t> indices;

    ShapeGenerator::CreateSkyboxMesh(vertices, indices);
    skyboxMesh_.Initialize(env.device->GetDevice(), vertices, indices);

    skyboxWvpResource_ = GpuBufferFactory::CreateBufferResource(env.device->GetDevice(), sizeof(TransformationMatrix));
    DevError::FatalIfFailed(skyboxWvpResource_->Map(0, nullptr, reinterpret_cast<void**>(&mappedSkyboxWvp_)), "Map");

    skyboxMaterialHandle_ = CreateMaterial(env.device->GetDevice());
    skyboxMaterialHandle_.materialData->color = { 1.0f, 1.0f, 1.0f, 1.0f };
}

void SkyboxRenderer::BeginFrame()
{
    isSubmitted_ = false;
}

void SkyboxRenderer::Submit(const WorldTransform& worldTransform, uint32_t color, uint32_t cubeTextureSrvIndex)
{
    currentTransform_ = worldTransform;
    currentColor_ = color;
    currentTextureIndex_ = cubeTextureSrvIndex;
    isSubmitted_ = true;
}

void SkyboxRenderer::Draw(const RenderEnvironment& env, const Matrix4x4& viewMatrix, const Matrix4x4& projectionMatrix)
{
    if (!isSubmitted_) return;

    auto* commandList = env.commandManager->GetCommandList();

    PIXScopedEvent(commandList, FS::PIXColors::Geometry, "Skybox Pass");

    // 空がカメラについてくるよう、ビュー行列から平行移動を除く
    Matrix4x4 view = viewMatrix;
    view.m[3][0] = 0.0f;
    view.m[3][1] = 0.0f;
    view.m[3][2] = 0.0f;

    Matrix4x4 wvpMatrix = currentTransform_.GetWorldMatrix() * view * projectionMatrix;
    memcpy(mappedSkyboxWvp_, &wvpMatrix, sizeof(TransformationMatrix));

    skyboxMaterialHandle_.materialData->color = Math::Uint32ToColorVector(currentColor_);

    commandList->SetPipelineState(env.psoManager->GetPSO("Skybox"));
    commandList->SetGraphicsRootSignature(env.rootSignatureManager->GetRootSignature("Skybox"));
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    commandList->IASetVertexBuffers(0, 1, &skyboxMesh_.GetVertexBufferView());
    commandList->IASetIndexBuffer(&skyboxMesh_.GetIndexBufferView());

    commandList->SetGraphicsRootConstantBufferView(0, skyboxMaterialHandle_.resource->GetGPUVirtualAddress());
    commandList->SetGraphicsRootConstantBufferView(1, skyboxWvpResource_->GetGPUVirtualAddress());
    commandList->SetGraphicsRootDescriptorTable(2, env.shaderDescriptorHeap->GetGPUHandle(currentTextureIndex_));

    commandList->DrawIndexedInstanced(static_cast<uint32_t>(skyboxMesh_.GetIndexCount()), 1, 0, 0, 0);
}

}
