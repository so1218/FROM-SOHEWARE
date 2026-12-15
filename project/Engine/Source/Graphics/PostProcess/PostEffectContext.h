#pragma once
#include "SRVManager.h"
#include "RootSignatureManager.h"

#include <cstdint>
#include <d3d12.h>

namespace FS
{ 

/// どのパスにも渡す、共通のマネージャーと入力
struct PostEffectContext
{
    SRVManager* srvManager = nullptr;
    RootSignatureManager* rootSignatureManager = nullptr;

    uint32_t sceneColorSrvIndex = 0;
    uint32_t sceneDepthSrvIndex = 0;
    uint32_t normalSrvIndex = 0;

    /// コピー元用のヒープの位置を返す
    D3D12_CPU_DESCRIPTOR_HANDLE GetCopySourceHandleCPU(uint32_t index) const {
        return srvManager->GetCopySourceHandleCPU(index);
    }
    D3D12_GPU_DESCRIPTOR_HANDLE GetGPUHandle(uint32_t index) const {
        return srvManager->GetSRVHandleGPU(index);
    }
};

}