#include "pch.h"
#include "NoiseTextureGenerator.h"
#include "DevError.h"
#include "Engine.h"
#include "GraphicsDevice.h"
#include "RootSignatureManager.h"
#include "PSOManager.h"

namespace FS
{

void NoiseTextureGenerator::Initialize(Engine* engine)
{
    engine_ = engine;
}

GeneratedTextureData NoiseTextureGenerator::Generate3DPerlinNoise(
    ID3D12GraphicsCommandList* commandList,
    uint32_t width, uint32_t height, uint32_t depth)
{
    ID3D12Device* device = engine_->GetGraphicsDevice()->GetDevice();
    ShaderDescriptorHeap* shaderDescriptorHeap = engine_->GetShaderDescriptorHeap();

    GeneratedTextureData result;

    D3D12_HEAP_PROPERTIES heapProps = {};
    heapProps.Type = D3D12_HEAP_TYPE_DEFAULT;

    D3D12_RESOURCE_DESC resourceDesc = {};
    resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE3D;
    resourceDesc.Width = width;
    resourceDesc.Height = height;
    resourceDesc.DepthOrArraySize = depth;
    resourceDesc.MipLevels = 1;
    resourceDesc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    resourceDesc.SampleDesc.Count = 1;
    resourceDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    resourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;

    DevError::FatalIfFailed(device->CreateCommittedResource(
        &heapProps,
        D3D12_HEAP_FLAG_NONE,
        &resourceDesc,
        D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
        nullptr,
        IID_PPV_ARGS(&result.resource)
    ), "CreateCommittedResource");
    result.resource->SetName(L"3D_PerlinNoise_Texture");

    D3D12_UNORDERED_ACCESS_VIEW_DESC uavDesc = {};
    uavDesc.Format = resourceDesc.Format;
    uavDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE3D;
    uavDesc.Texture3D.MipSlice = 0;
    uavDesc.Texture3D.FirstWSlice = 0;
    uavDesc.Texture3D.WSize = depth;
    uint32_t uavIndex = shaderDescriptorHeap->CreateUAV(result.resource.Get(), uavDesc);

    D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
    srvDesc.Format = resourceDesc.Format;
    srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE3D;
    srvDesc.Texture3D.MipLevels = 1;
    srvDesc.Texture3D.MostDetailedMip = 0;
    result.srvIndex = shaderDescriptorHeap->CreateSRV(result.resource.Get(), srvDesc);

    commandList->SetComputeRootSignature(engine_->GetRootSignatureManager()->GetRootSignature("Generate3DNoiseCS"));
    commandList->SetPipelineState(engine_->GetPSOManager()->GetPSO("Generate3DNoise.CS"));

    ID3D12DescriptorHeap* heaps[] = { shaderDescriptorHeap->GetHeap() };
    commandList->SetDescriptorHeaps(1, heaps);

    commandList->SetComputeRootDescriptorTable(0, shaderDescriptorHeap->GetGPUHandle(uavIndex));

    uint32_t dispatchX = (width + 7) / 8;
    uint32_t dispatchY = (height + 7) / 8;
    uint32_t dispatchZ = (depth + 7) / 8;
    commandList->Dispatch(dispatchX, dispatchY, dispatchZ);

    // 書き終えたので、霧のシェーダーから読めるようにする
    D3D12_RESOURCE_BARRIER barrier = {};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = result.resource.Get();
    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    commandList->ResourceBarrier(1, &barrier);

    return result;
}

}
