#include "pch.h"
#include "ParticleRenderer.h"
#include "GraphicsDevice.h"
#include "CommandManager.h"
#include "PSOManager.h"
#include "RootSignatureManager.h"
#include "LightManager.h"
#include "ShaderDescriptorHeap.h"
#include "FrameConstants.h"
#include "GpuBufferFactory.h"
#include "PostEffectManager.h"
#include "PIXColors.h"

namespace FS
{

void ParticleRenderer::Initialize(const RenderEnvironment& env)
{
    // インスタンスバッファをフレームの数だけ作り、順に使う
    for (int i = 0; i < kFrameCount; ++i)
    {
        particleInstanceBuffer_[i] = GpuBufferFactory::CreateMappedBuffer(
            env.device->GetDevice(),
            kMaxCount,
            &mappedInstanceData_[i]
        );
    }

    // 毎フレーム確保しないように、上限の数だけ先に取る
    requests_.reserve(kMaxCount);
}

void ParticleRenderer::BeginFrame()
{
    lastFrameCount_ = static_cast<uint32_t>(requests_.size());
    requests_.clear();

    currentFrameIndex_ = (currentFrameIndex_ + 1) % kFrameCount;
}

void ParticleRenderer::Submit(const WorldTransform& worldTransform, uint32_t color, uint32_t textureIndex, float rotationZ, BlendMode blendMode, bool isBillboard, float intensity)
{
    if (requests_.size() >= kMaxCount) return;

    ParticleRequest req;

    req.data.position = { worldTransform.GetWorldMatrix().m[3][0], worldTransform.GetWorldMatrix().m[3][1], worldTransform.GetWorldMatrix().m[3][2] };

    req.data.scale.x = sqrtf(worldTransform.GetWorldMatrix().m[0][0] * worldTransform.GetWorldMatrix().m[0][0] + worldTransform.GetWorldMatrix().m[0][1] * worldTransform.GetWorldMatrix().m[0][1] + worldTransform.GetWorldMatrix().m[0][2] * worldTransform.GetWorldMatrix().m[0][2]);
    req.data.scale.y = sqrtf(worldTransform.GetWorldMatrix().m[1][0] * worldTransform.GetWorldMatrix().m[1][0] + worldTransform.GetWorldMatrix().m[1][1] * worldTransform.GetWorldMatrix().m[1][1] + worldTransform.GetWorldMatrix().m[1][2] * worldTransform.GetWorldMatrix().m[1][2]);

    req.data.color = Math::Uint32ToColorVector(color);
    req.data.rotationZ = rotationZ;
    const Quaternion& rotation = worldTransform.rotation_;
    req.data.rotation = { rotation.x, rotation.y, rotation.z, rotation.w };
    req.data.intensity = intensity;

    // 最上位ビットにビルボードかどうか、下の31ビットにテクスチャの番号を詰める
    uint32_t billboardFlag = isBillboard ? 0x80000000 : 0x00000000;
    req.data.textureAndFlags = (textureIndex & 0x7FFFFFFF) | billboardFlag;

    req.blendMode = blendMode;
    req.textureIndex = textureIndex;

    requests_.push_back(req);
}

void ParticleRenderer::Draw(const RenderEnvironment& env)
{
    if (requests_.empty()) return;

    auto* commandList = env.commandManager->GetCommandList();

    PIXScopedEvent(commandList, FS::PIXColors::Geometry, "Particle Pass (%zu Requests)", requests_.size());

    std::stable_sort(requests_.begin(), requests_.end(), [](const ParticleRequest& a, const ParticleRequest& b) {
        return a.blendMode < b.blendMode;
        });
    ParticleInstanceData* dstBase = mappedInstanceData_[currentFrameIndex_];
    for (size_t i = 0; i < requests_.size(); ++i)
    {
        dstBase[i] = requests_[i].data;
    }

    commandList->SetGraphicsRootSignature(env.rootSignatureManager->GetRootSignature("Particle"));
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    commandList->SetGraphicsRootConstantBufferView(1, env.frameConstants->GetResource()->GetGPUVirtualAddress());
    commandList->SetGraphicsRootDescriptorTable(3, env.shaderDescriptorHeap->GetGPUHandle(0));

    D3D12_GPU_VIRTUAL_ADDRESS bufferGPUAddress = particleInstanceBuffer_[currentFrameIndex_]->GetGPUVirtualAddress();

    BlendMode lastBlendMode = static_cast<BlendMode>(-1);
    ID3D12PipelineState* currentPSO = nullptr;

    size_t drawCallStart = 0;
    while (drawCallStart < requests_.size())
    {
        const auto& startReq = requests_[drawCallStart];

        // ブレンドモードが変わった時だけPSOをセット
        if (startReq.blendMode != lastBlendMode)
        {
            currentPSO = env.psoManager->GetPSO(GetPSOName(startReq.blendMode));
            if (currentPSO)
            {
                commandList->SetPipelineState(currentPSO);
            }
            lastBlendMode = startReq.blendMode;
        }

        size_t drawCallEnd = drawCallStart + 1;
        while (drawCallEnd < requests_.size())
        {
            if (requests_[drawCallEnd].blendMode != startReq.blendMode)
            {
                break;
            }
            drawCallEnd++;
        }

        uint32_t instanceCount = static_cast<uint32_t>(drawCallEnd - drawCallStart);

        commandList->SetGraphicsRootShaderResourceView(0, bufferGPUAddress + (sizeof(ParticleInstanceData) * drawCallStart));

        commandList->DrawInstanced(6, instanceCount, 0, 0);

        drawCallStart = drawCallEnd;
    }
}

std::string ParticleRenderer::GetPSOName(BlendMode blendMode)
{
    switch (blendMode)
    {
    case kBlendModeNone:      return "ParticleOpaque";
    case kBlendModeAdd:       return "ParticleAdditive";
    case kBlendModeNormal:
    default:                  return "ParticleAlphaBlend";
    }
}

}
