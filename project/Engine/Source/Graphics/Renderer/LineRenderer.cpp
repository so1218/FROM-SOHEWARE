#include "pch.h"
#include "LineRenderer.h"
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

void LineRenderer::Initialize(const RenderEnvironment& env)
{
    lineBatch_.mesh.CreateDynamicMesh(env.device->GetDevice(), kMaxVertices, sizeof(LineVertex));
    lineBatch_.verticesCPU.reserve(kMaxVertices);

    lineBatch_.wvpResource = GpuBufferFactory::CreateBufferResource(env.device->GetDevice(), sizeof(TransformationMatrix));
    DevError::FatalIfFailed(lineBatch_.wvpResource->Map(0, nullptr, reinterpret_cast<void**>(&lineBatch_.mappedWvp)), "Map");
}

void LineRenderer::BeginFrame()
{
    lastFrameCount_ = static_cast<uint32_t>(lineBatch_.verticesCPU.size() / 2);
    lineBatch_.verticesCPU.clear();
}

void LineRenderer::Submit(const Vector3& start, const Vector3& end, uint32_t color)
{
    if (lineBatch_.verticesCPU.size() >= kMaxVertices) return;

    Vector4 colorVec = Math::Uint32ToColorVector(color);
    lineBatch_.verticesCPU.push_back({ {start.x, start.y, start.z, 1.0f}, colorVec });
    lineBatch_.verticesCPU.push_back({ {end.x, end.y, end.z, 1.0f}, colorVec });
}

void LineRenderer::Draw(const RenderEnvironment& env, const Matrix4x4& viewProjection)
{
    if (lineBatch_.verticesCPU.empty()) return;

    auto* commandList = env.commandManager->GetCommandList();

    PIXScopedEvent(commandList, FS::PIXColors::Geometry, "Line Pass (Vertices: %zu)", lineBatch_.verticesCPU.size());

    lineBatch_.mappedWvp->WVP = viewProjection;

    LineVertex* mappedVertices = nullptr;
    DevError::FatalIfFailed(lineBatch_.mesh.GetVertexResource()->Map(0, nullptr, reinterpret_cast<void**>(&mappedVertices)), "Map");
    std::memcpy(mappedVertices, lineBatch_.verticesCPU.data(), sizeof(LineVertex) * lineBatch_.verticesCPU.size());
    lineBatch_.mesh.GetVertexResource()->Unmap(0, nullptr);

    commandList->SetPipelineState(env.psoManager->GetPSO("Line"));
    commandList->SetGraphicsRootSignature(env.rootSignatureManager->GetRootSignature("Line"));

    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_LINELIST);
    auto vbView = lineBatch_.mesh.GetVertexBufferView();
    commandList->IASetVertexBuffers(0, 1, &vbView);
    commandList->SetGraphicsRootConstantBufferView(0, lineBatch_.wvpResource->GetGPUVirtualAddress());

    commandList->DrawInstanced(static_cast<uint32_t>(lineBatch_.verticesCPU.size()), 1, 0, 0);
}

}
