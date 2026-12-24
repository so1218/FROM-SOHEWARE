#include "pch.h"
#include "SpriteRenderer.h"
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
#include "Logger.h"
#include "PIXColors.h"

namespace FS
{

void SpriteRenderer::Initialize(const RenderEnvironment& env, int clientWidth, int clientHeight)
{
    ID3D12Device* device = env.device->GetDevice();

    // フレームごとに1つずつ持つ、インスタンスのバッファ
    for (uint32_t frameIndex = 0; frameIndex < kFrameBufferCount; ++frameIndex)
    {
        instanceBuffers_[frameIndex] =
            GpuBufferFactory::CreateBufferResource(device, sizeof(SpriteInstance) * kMaxInstanceCount);
        DevError::FatalIfFailed(instanceBuffers_[frameIndex]->Map(0, nullptr, reinterpret_cast<void**>(&mappedInstanceBuffers_[frameIndex])), "Map");
    }

    frameConstantBuffer_ = GpuBufferFactory::CreateBufferResource(device, sizeof(SpriteFrameConstants));
    DevError::FatalIfFailed(frameConstantBuffer_->Map(0, nullptr, reinterpret_cast<void**>(&mappedFrameConstants_)), "Map");
    mappedFrameConstants_->projection = Matrix4x4::MakeOrthographic(
        0.0f, 0.0f, static_cast<float>(clientWidth), static_cast<float>(clientHeight), 0.0f, 100.0f);

    submittedSprites_.reserve(1024);
}

void SpriteRenderer::BeginFrame()
{
    submittedSprites_.clear();
}

void SpriteRenderer::Submit(const SpriteInstance& instance, int layerOrder)
{
    if (submittedSprites_.size() >= kMaxInstanceCount)
    {
        if (!hasWarnedOverflow_)
        {
            LOG_WARN("スプライトが上限の {} 枚を超えたので、超えた分は描かない", kMaxInstanceCount);
            hasWarnedOverflow_ = true;
        }
        return;
    }
    submittedSprites_.push_back({ instance, layerOrder });
}

void SpriteRenderer::Draw(const RenderEnvironment& env)
{
    lastDrawCount_ = static_cast<uint32_t>(submittedSprites_.size());
    if (lastDrawCount_ == 0)
    {
        return;
    }

    std::stable_sort(submittedSprites_.begin(), submittedSprites_.end(),
        [](const SubmittedSprite& a, const SubmittedSprite& b)
        {
            return a.layerOrder < b.layerOrder;
        });

    SpriteInstance* instanceDestination = mappedInstanceBuffers_[currentFrameIndex_];
    for (size_t i = 0; i < submittedSprites_.size(); ++i)
    {
        instanceDestination[i] = submittedSprites_[i].instance;
    }

    ID3D12GraphicsCommandList* commandList = env.commandManager->GetCommandList();
    PIXScopedEvent(commandList, FS::PIXColors::UI, "Sprite Pass (%u Sprites)", lastDrawCount_);

    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    commandList->SetPipelineState(env.psoManager->GetPSO("Sprite"));
    commandList->SetGraphicsRootSignature(env.rootSignatureManager->GetRootSignature("Sprite"));

    commandList->SetGraphicsRootConstantBufferView(
        0, frameConstantBuffer_->GetGPUVirtualAddress());
    commandList->SetGraphicsRootShaderResourceView(
        1, instanceBuffers_[currentFrameIndex_]->GetGPUVirtualAddress());
    commandList->SetGraphicsRootDescriptorTable(
        2, env.shaderDescriptorHeap->GetGPUHandle(0));

    commandList->DrawInstanced(6, lastDrawCount_, 0, 0);

    currentFrameIndex_ = (currentFrameIndex_ + 1) % kFrameBufferCount;
}

}
