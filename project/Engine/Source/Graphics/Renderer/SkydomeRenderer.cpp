#include "pch.h"
#include "SkydomeRenderer.h"
#include "GraphicsDevice.h"
#include "CommandManager.h"
#include "PSOManager.h"
#include "RootSignatureManager.h"
#include "LightManager.h"
#include "ShaderDescriptorHeap.h"
#include "FrameConstants.h"
#include "GpuBufferFactory.h"
#include "ShapeGenerator.h"
#include "PIXColors.h"

namespace FS
{

void SkydomeRenderer::Initialize(const RenderEnvironment& env)
{
    std::vector<VertexData> vertices;
    std::vector<uint32_t> indices;
    ShapeGenerator::CreateSkydomeMesh(vertices, indices, 64, 32);
    skydomeMesh_.Initialize(env.device->GetDevice(), vertices, indices);

    for (int frameIndex = 0; frameIndex < kFrameCount; ++frameIndex)
    {
        wvpResource_[frameIndex] = GpuBufferFactory::CreateMappedConstantBuffer(env.device->GetDevice(), &mappedWvp_[frameIndex]);
        atmosphereSkyResource_[frameIndex] = GpuBufferFactory::CreateMappedConstantBuffer(env.device->GetDevice(), &mappedAtmosphereSky_[frameIndex]);
    }
}

void SkydomeRenderer::BeginFrame()
{
    isSubmitted_ = false;
    currentFrameIndex_ = (currentFrameIndex_ + 1) % kFrameCount;
}

void SkydomeRenderer::Submit(uint32_t cloudNoiseSrvIndex, const AtmosphereSkyData& atmosphereSkyData)
{
    cloudTextureIndex_ = cloudNoiseSrvIndex;
    currentAtmosphereSkyData_ = atmosphereSkyData;
    isSubmitted_ = true;
}

void SkydomeRenderer::Draw(const RenderEnvironment& env, const Matrix4x4& viewMatrix, const Matrix4x4& projectionMatrix)
{
    if (!isSubmitted_) return;

    auto* commandList = env.commandManager->GetCommandList();

    PIXScopedEvent(commandList, FS::PIXColors::Geometry, "Skydome Pass");

    // カメラが動いても空が付いてくるよう、ビュー行列から平行移動を除く
    Matrix4x4 view = viewMatrix;
    view.m[3][0] = 0.0f;
    view.m[3][1] = 0.0f;
    view.m[3][2] = 0.0f;
    Matrix4x4 wvpMatrix = view * projectionMatrix;
    memcpy(mappedWvp_[currentFrameIndex_], &wvpMatrix, sizeof(TransformationMatrix));

    memcpy(mappedAtmosphereSky_[currentFrameIndex_], &currentAtmosphereSkyData_, sizeof(AtmosphereSkyData));

    commandList->SetPipelineState(env.psoManager->GetPSO("Skydome"));
    commandList->SetGraphicsRootSignature(env.rootSignatureManager->GetRootSignature("Skydome"));
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    commandList->IASetVertexBuffers(0, 1, &skydomeMesh_.GetVertexBufferView());
    commandList->IASetIndexBuffer(&skydomeMesh_.GetIndexBufferView());

    commandList->SetGraphicsRootConstantBufferView(0, env.frameConstants->GetResource()->GetGPUVirtualAddress());
    commandList->SetGraphicsRootConstantBufferView(1, wvpResource_[currentFrameIndex_]->GetGPUVirtualAddress());
    commandList->SetGraphicsRootConstantBufferView(2, env.lightManager->GetDirectionalLightResource()->GetGPUVirtualAddress());
    commandList->SetGraphicsRootConstantBufferView(3, atmosphereSkyResource_[currentFrameIndex_]->GetGPUVirtualAddress());
    commandList->SetGraphicsRootDescriptorTable(4, env.shaderDescriptorHeap->GetGPUHandle(cloudTextureIndex_));

    commandList->DrawIndexedInstanced(static_cast<uint32_t>(skydomeMesh_.GetIndexCount()), 1, 0, 0, 0);
}

}
