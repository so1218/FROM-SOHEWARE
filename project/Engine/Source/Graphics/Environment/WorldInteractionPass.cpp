#include "pch.h"
#include "WorldInteractionPass.h"
#include "DevError.h"
#include "Engine.h"
#include "GraphicsDevice.h"
#include "FrameConstants.h"
#include "RootSignatureManager.h"
#include "PSOManager.h"
#include "PIXColors.h"

namespace FS
{

WorldInteractionPass::~WorldInteractionPass()
{
    auto* shaderDescriptorHeap = engine_ ? engine_->GetShaderDescriptorHeap() : nullptr;
    if (!shaderDescriptorHeap) return;

    for (int i = 0; i < 2; ++i)
    {
        if (interactionSrvIndices_[i] != 0)
        {
            shaderDescriptorHeap->Free(interactionSrvIndices_[i]);
        }
        if (interactionUavIndices_[i] != 0)
        {
            shaderDescriptorHeap->Free(interactionUavIndices_[i]);
        }
    }

    if (entitySrvIndex_ != 0)
    {
        shaderDescriptorHeap->Free(entitySrvIndex_);
    }
}

void WorldInteractionPass::Initialize(Engine* engine, PSOManager* psoManager, uint32_t width, uint32_t height)
{
    engine_ = engine;
    psoManager_ = psoManager;
    width_ = width;
    height_ = height;

    ID3D12Device* device = engine_->GetGraphicsDevice()->GetDevice();
    auto* shaderDescriptorHeap = engine_->GetShaderDescriptorHeap();

    constantBuffer_ = GpuBufferFactory::CreateMappedConstantBuffer<InteractionConstants>(device, &cbData_);

    constantData_.worldSize = 200.0f;
    constantData_.trailDuration = 3.0f;
    constantData_.terrainHeightScale = 100.0f;
    constantData_.terrainCenter = { -500.0f, -500.0f };
    constantData_.terrainSize = { 1000.0f, 1000.0f };

    const uint32_t elementSize = sizeof(InteractionEntity);
    const uint32_t bufferSize = elementSize * kMaxEntities;

    CD3DX12_HEAP_PROPERTIES uploadHeapProps(D3D12_HEAP_TYPE_UPLOAD);
    CD3DX12_RESOURCE_DESC bufferDesc = CD3DX12_RESOURCE_DESC::Buffer(bufferSize);

    DevError::FatalIfFailed(device->CreateCommittedResource(
        &uploadHeapProps,
        D3D12_HEAP_FLAG_NONE,
        &bufferDesc,
        D3D12_RESOURCE_STATE_GENERIC_READ,
        nullptr,
        IID_PPV_ARGS(&entityBuffer_)
    ), "CreateCommittedResource");

    DevError::FatalIfFailed(entityBuffer_->Map(0, nullptr, reinterpret_cast<void**>(&mappedEntityBuffer_)), "Map");

    D3D12_SHADER_RESOURCE_VIEW_DESC entitySrvDesc{};
    entitySrvDesc.Format = DXGI_FORMAT_UNKNOWN;
    entitySrvDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
    entitySrvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    entitySrvDesc.Buffer.FirstElement = 0;
    entitySrvDesc.Buffer.NumElements = kMaxEntities;
    entitySrvDesc.Buffer.StructureByteStride = elementSize;
    entitySrvDesc.Buffer.Flags = D3D12_BUFFER_SRV_FLAG_NONE;

    entitySrvIndex_ = shaderDescriptorHeap->Allocate();
    device->CreateShaderResourceView(entityBuffer_.Get(), &entitySrvDesc, shaderDescriptorHeap->GetCopySourceHandleCPU(entitySrvIndex_));
    device->CreateShaderResourceView(entityBuffer_.Get(), &entitySrvDesc, shaderDescriptorHeap->GetCPUHandle(entitySrvIndex_));

    for (int i = 0; i < 2; ++i)
    {
        D3D12_DESCRIPTOR_HEAP_DESC heapDesc{};
        heapDesc.NumDescriptors = 64;
        heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        DevError::FatalIfFailed(device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&passHeap_[i])), "CreateDescriptorHeap");
    }

    auto CreateInteractionTexture = [&](Microsoft::WRL::ComPtr<ID3D12Resource>& resource, const wchar_t* name, uint32_t& uavIndex, uint32_t& srvIndex)
        {
            CD3DX12_RESOURCE_DESC desc = CD3DX12_RESOURCE_DESC::Tex2D(
                DXGI_FORMAT_R16G16B16A16_FLOAT, width_, height_, 1, 1, 1, 0,
                D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS
            );
            CD3DX12_HEAP_PROPERTIES heapProps(D3D12_HEAP_TYPE_DEFAULT);

            DevError::FatalIfFailed(device->CreateCommittedResource(
                &heapProps, D3D12_HEAP_FLAG_NONE, &desc,
                D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE, nullptr,
                IID_PPV_ARGS(&resource)
            ), "CreateCommittedResource");
            resource->SetName(name);

            D3D12_UNORDERED_ACCESS_VIEW_DESC uavDesc{};
            uavDesc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
            uavDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;

            uavIndex = shaderDescriptorHeap->Allocate();
            device->CreateUnorderedAccessView(resource.Get(), nullptr, &uavDesc, shaderDescriptorHeap->GetCopySourceHandleCPU(uavIndex));
            device->CreateUnorderedAccessView(resource.Get(), nullptr, &uavDesc, shaderDescriptorHeap->GetCPUHandle(uavIndex));

            D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
            srvDesc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
            srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
            srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            srvDesc.Texture2D.MipLevels = 1;

            srvIndex = shaderDescriptorHeap->Allocate();
            device->CreateShaderResourceView(resource.Get(), &srvDesc, shaderDescriptorHeap->GetCopySourceHandleCPU(srvIndex));
            device->CreateShaderResourceView(resource.Get(), &srvDesc, shaderDescriptorHeap->GetCPUHandle(srvIndex));
        };

    for (int i = 0; i < 2; ++i)
    {
        std::wstring name = L"WorldInteraction_Tex_" + std::to_wstring(i);
        CreateInteractionTexture(interactionTextures_[i], name.c_str(), interactionUavIndices_[i], interactionSrvIndices_[i]);
    }
}

void WorldInteractionPass::UpdateEntities(const std::vector<InteractionEntity>& entities)
{
    const uint32_t count = static_cast<uint32_t>(std::min(entities.size(), static_cast<size_t>(kMaxEntities)));
    if (count > 0 && mappedEntityBuffer_)
    {
        std::memcpy(mappedEntityBuffer_, entities.data(), sizeof(InteractionEntity) * count);
    }
    constantData_.entityCount = count;
}

void WorldInteractionPass::SetConstants(const InteractionConstants& constants)
{
    const auto currentCenter = constantData_.centerWorldPos;
    const auto previousCenter = constantData_.prevCenterWorldPos;

    constantData_ = constants;

    // 中心の位置はExecuteが決めるので、渡された値で上書きしない
    constantData_.centerWorldPos = currentCenter;
    constantData_.prevCenterWorldPos = previousCenter;
}

void WorldInteractionPass::Execute(ID3D12GraphicsCommandList* commandList, uint32_t terrainHeightMapSrvIndex, const Vector2& centerWorldPos)
{
    if (isFirstFrame_)
    {
        previousCenterWorldPosition_ = centerWorldPos;
        isFirstFrame_ = false;
    }

    const uint32_t heapIndex = frameCounter_ % 2;
    readIndex_ = heapIndex;
    writeIndex_ = (frameCounter_ + 1) % 2;

    PIXScopedEvent(commandList, FS::PIXColors::Compute, "World Interaction Pass (%ux%u, Read:%u Write:%u)",
        width_, height_, readIndex_, writeIndex_);

    constantData_.centerWorldPos = centerWorldPos;
    constantData_.prevCenterWorldPos = previousCenterWorldPosition_;
    *cbData_ = constantData_;

    ID3D12Device* device = engine_->GetGraphicsDevice()->GetDevice();
    const uint32_t handleSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

    ID3D12DescriptorHeap* heaps[] = { passHeap_[heapIndex].Get() };
    commandList->SetDescriptorHeaps(1, heaps);

    D3D12_CPU_DESCRIPTOR_HANDLE currentCPU = passHeap_[heapIndex]->GetCPUDescriptorHandleForHeapStart();
    D3D12_GPU_DESCRIPTOR_HANDLE currentGPU = passHeap_[heapIndex]->GetGPUDescriptorHandleForHeapStart();

    commandList->SetComputeRootSignature(engine_->GetRootSignatureManager()->GetRootSignature("WorldInteractionCS"));
    commandList->SetPipelineState(psoManager_->GetPSO("WorldInteractionCS"));

    commandList->SetComputeRootConstantBufferView(0, engine_->GetFrameConstants()->GetResource()->GetGPUVirtualAddress());
    commandList->SetComputeRootConstantBufferView(1, constantBuffer_->GetGPUVirtualAddress());

    const D3D12_GPU_DESCRIPTOR_HANDLE srvTableStart = currentGPU;
    const uint32_t srvIndices[3] = { entitySrvIndex_, terrainHeightMapSrvIndex, interactionSrvIndices_[readIndex_] };

    for (int i = 0; i < 3; ++i)
    {
        device->CopyDescriptorsSimple(1, currentCPU, engine_->GetShaderDescriptorHeap()->GetCopySourceHandleCPU(srvIndices[i]), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        currentCPU.ptr += handleSize;
        currentGPU.ptr += handleSize;
    }
    commandList->SetComputeRootDescriptorTable(2, srvTableStart);

    const D3D12_GPU_DESCRIPTOR_HANDLE uavTableStart = currentGPU;
    device->CopyDescriptorsSimple(1, currentCPU, engine_->GetShaderDescriptorHeap()->GetCopySourceHandleCPU(interactionUavIndices_[writeIndex_]), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    currentCPU.ptr += handleSize;
    currentGPU.ptr += handleSize;

    commandList->SetComputeRootDescriptorTable(3, uavTableStart);

    const CD3DX12_RESOURCE_BARRIER preBarrier = CD3DX12_RESOURCE_BARRIER::Transition(
        interactionTextures_[writeIndex_].Get(),
        D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE,
        D3D12_RESOURCE_STATE_UNORDERED_ACCESS
    );
    commandList->ResourceBarrier(1, &preBarrier);

    const uint32_t dispatchX = (width_ + 7) / 8;
    const uint32_t dispatchY = (height_ + 7) / 8;
    commandList->Dispatch(dispatchX, dispatchY, 1);

    const CD3DX12_RESOURCE_BARRIER postBarrier = CD3DX12_RESOURCE_BARRIER::Transition(
        interactionTextures_[writeIndex_].Get(),
        D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
        D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE
    );
    commandList->ResourceBarrier(1, &postBarrier);

    latestSrvIndex_ = interactionSrvIndices_[writeIndex_];
    previousCenterWorldPosition_ = centerWorldPos;
    frameCounter_++;
}

}
