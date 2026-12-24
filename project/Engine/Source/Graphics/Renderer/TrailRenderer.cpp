#include "pch.h"
#include "TrailRenderer.h"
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
#include "PIXColors.h"

namespace FS
{

void TrailRenderer::Initialize(const RenderEnvironment& env)
{
    const uint32_t kMaxTotalVertices = kMaxTrailCount * kMaxTrailVertices * 2;
    trailBatch_.verticesCPU.reserve(kMaxTotalVertices);

    trailBatch_.mesh.InitializeVertexTrail(env.device->GetDevice(), kMaxTotalVertices);

    trailBatch_.materialResource = GpuBufferFactory::CreateMappedConstantBufferArray(
        env.device->GetDevice(),
        kMaxTrailCount,
        &trailBatch_.mappedMaterial
    );

    trailBatch_.wvpResource = GpuBufferFactory::CreateMappedConstantBuffer(
        env.device->GetDevice(),
        &trailBatch_.mappedWvp
    );
}

void TrailRenderer::BeginFrame()
{
    lastFrameCount_ = submittedCount_;
    submittedCount_ = 0;

    trailBatch_.verticesCPU.clear();
    trailBatches_.clear();
}

void TrailRenderer::Submit(const std::vector<TrailPoint>& points, const TrailModule& config, const Vector3& cameraPosition, float instanceSeed)
{
    if (submittedCount_ >= kMaxTrailCount || points.size() < 2) return;

    const uint32_t textureHandle = TextureManager::GetInstance().Get(config.textureName);

    TrailMaterialData materialData{};
    materialData.jitterStrength = config.jitterStrength;
    materialData.jitterFrequency = config.jitterFrequency;
    materialData.jitterSpeed = config.jitterSpeed;
    materialData.jitterMode = static_cast<int>(config.jitterMode);
    materialData.jitterPhase = config.jitterPhase;
    materialData.emissiveIntensity = config.emissiveIntensity;
    materialData.instanceSeed = instanceSeed;

    // 前と同じ設定なら、そのバッチに足す
    bool isNewBatch = trailBatches_.empty();
    if (!isNewBatch)
    {
        const auto& last = trailBatches_.back();
        isNewBatch = (last.textureHandle != textureHandle) ||
            (std::memcmp(&last.materialData, &materialData, sizeof(TrailMaterialData)) != 0);
    }

    if (isNewBatch)
    {
        trailBatches_.push_back({ static_cast<uint32_t>(trailBatch_.verticesCPU.size()), 0, textureHandle, materialData });
    }

    const float invLastIndex = 1.0f / static_cast<float>(points.size() - 1);

    Vector3 previousLeft{}, prevRight{};
    float previousU = 0.0f;
    Vector4 previousColor{};

    for (size_t i = 0; i < points.size(); ++i)
    {
        const Vector3& position = points[i].position;

        Vector3 forward = (i < points.size() - 1)
            ? (points[i + 1].position - position).Normalize()
            : (position - points[i - 1].position).Normalize();

        Vector3 right;
        if (config.alignment == TrailAlignment::View)
        {
            Vector3 toCamera = (cameraPosition - position).Normalize();
            right = toCamera.Cross(forward).Normalize();
        }
        else
        {
            Vector3 up = points[i].rotation.RotateVector({ 0.0f, 1.0f, 0.0f });
            right = up.Cross(forward).Normalize();
        }

        if (right.LengthSq() < 0.001f)
        {
            right = Vector3(0.0f, 1.0f, 0.0f).Cross(forward).Normalize();
        }

        const float progress = static_cast<float>(i) * invLastIndex;
        const float halfWidth = config.width * std::lerp(config.tailWidthScale, config.headWidthScale, progress) * 0.5f;

        const Vector3 currentLeft = position - right * halfWidth;
        const Vector3 currentRight = position + right * halfWidth;
        const Vector4 currentColor(
            std::lerp(config.endColor.x, config.startColor.x, progress),
            std::lerp(config.endColor.y, config.startColor.y, progress),
            std::lerp(config.endColor.z, config.startColor.z, progress),
            std::lerp(config.endColor.w, config.startColor.w, progress)
        );

        if (i > 0)
        {
            trailBatch_.verticesCPU.push_back({ { previousLeft.x,    previousLeft.y,    previousLeft.z,    1.0f }, { previousU, 0.0f }, previousColor });
            trailBatch_.verticesCPU.push_back({ { currentLeft.x, currentLeft.y, currentLeft.z, 1.0f }, { progress,     0.0f }, currentColor });
            trailBatch_.verticesCPU.push_back({ { prevRight.x,   prevRight.y,   prevRight.z,   1.0f }, { previousU, 1.0f }, previousColor });

            trailBatch_.verticesCPU.push_back({ { prevRight.x,   prevRight.y,   prevRight.z,   1.0f }, { previousU, 1.0f }, previousColor });
            trailBatch_.verticesCPU.push_back({ { currentLeft.x, currentLeft.y, currentLeft.z, 1.0f }, { progress,     0.0f }, currentColor });
            trailBatch_.verticesCPU.push_back({ { currentRight.x,currentRight.y,currentRight.z,1.0f }, { progress,     1.0f }, currentColor });

            trailBatches_.back().vertexCount += 6;
        }

        previousLeft = currentLeft;
        prevRight = currentRight;
        previousU = progress;
        previousColor = currentColor;
    }

    submittedCount_++;
}

void TrailRenderer::Draw(const RenderEnvironment& env, const Matrix4x4& viewProjection)
{
    if (trailBatches_.empty() || trailBatch_.verticesCPU.empty()) return;

    auto* commandList = env.commandManager->GetCommandList();

    PIXScopedEvent(commandList, FS::PIXColors::Geometry, "Trail Pass");

    TrailVertexData* mappedVertices = nullptr;
    DevError::FatalIfFailed(trailBatch_.mesh.GetVertexResource()->Map(0, nullptr, reinterpret_cast<void**>(&mappedVertices)), "Map");
    memcpy(mappedVertices, trailBatch_.verticesCPU.data(), sizeof(TrailVertexData) * trailBatch_.verticesCPU.size());
    trailBatch_.mesh.GetVertexResource()->Unmap(0, nullptr);

    D3D12_VERTEX_BUFFER_VIEW vbView = trailBatch_.mesh.GetVertexBufferView();
    vbView.SizeInBytes = static_cast<uint32_t>(sizeof(TrailVertexData) * trailBatch_.verticesCPU.size());
    commandList->IASetVertexBuffers(0, 1, &vbView);

    commandList->SetPipelineState(env.psoManager->GetPSO("Trail"));
    commandList->SetGraphicsRootSignature(env.rootSignatureManager->GetRootSignature("Trail"));
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    trailBatch_.mappedWvp->WVP = viewProjection;
    trailBatch_.mappedWvp->World = Matrix4x4::MakeIdentity();
    commandList->SetGraphicsRootConstantBufferView(0, trailBatch_.wvpResource->GetGPUVirtualAddress());
    commandList->SetGraphicsRootConstantBufferView(2, env.frameConstants->GetResource()->GetGPUVirtualAddress());

    const uint32_t alignedSize = (sizeof(TrailMaterialData) + 255) & ~255;
    D3D12_GPU_VIRTUAL_ADDRESS materialBaseAddress = trailBatch_.materialResource->GetGPUVirtualAddress();
    uint8_t* mappedMaterialBytes = reinterpret_cast<uint8_t*>(trailBatch_.mappedMaterial);

    for (size_t i = 0; i < trailBatches_.size(); ++i)
    {
        const auto& batch = trailBatches_[i];
        if (batch.vertexCount == 0) continue;

        PIXScopedEvent(commandList, FS::PIXColors::Geometry, "Trail Batch %zu (Vertices: %u)", i, batch.vertexCount);

        const uint32_t offset = static_cast<uint32_t>(i) * alignedSize;

        memcpy(mappedMaterialBytes + offset, &batch.materialData, sizeof(TrailMaterialData));
        commandList->SetGraphicsRootConstantBufferView(1, materialBaseAddress + offset);

        commandList->SetGraphicsRootDescriptorTable(3, env.shaderDescriptorHeap->GetGPUHandle(batch.textureHandle));

        commandList->DrawInstanced(batch.vertexCount, 1, batch.startVertexIndex, 0);
    }
}

}
