#pragma once
#include "SRVAllocator.h" 

namespace FS
{

/// SRVとUAVを番号で配り、シェーダー用とコピー元用の2つのヒープに同じものを作る
class SRVManager
{
public:
    /// SRV/UAV/CBVを置けるヒープの大きさ
    static constexpr uint32_t kMaxDescriptorCount = 1000;

    void Initialize(ID3D12Device* device);

    uint32_t CreateSRV(ID3D12Resource* resource, const D3D12_SHADER_RESOURCE_VIEW_DESC& srvDesc);

    uint32_t CreateStructuredBufferSRV(ID3D12Resource* resource, uint32_t numElements, uint32_t stride);

    uint32_t CreateStructuredBufferUAV(ID3D12Resource* resource, uint32_t numElements, uint32_t stride);

    /// counterResourceを件数のカウンタにして、AppendとConsumeに使うUAVを作る
    uint32_t CreateAppendStructuredBufferUAV(ID3D12Resource* resource, ID3D12Resource* counterResource, uint32_t numElements, uint32_t stride);

    uint32_t CreateRawBufferSRV(ID3D12Resource* resource, uint32_t sizeInBytes);

    uint32_t CreateRawBufferUAV(ID3D12Resource* resource, uint32_t sizeInBytes);

    uint32_t CreateUAV(ID3D12Resource* resource, const D3D12_UNORDERED_ACCESS_VIEW_DESC& uavDesc);

    /// UAVの番号もこれで返す
    void FreeSRV(uint32_t index);

    D3D12_GPU_DESCRIPTOR_HANDLE GetSRVHandleGPU(uint32_t index) const;

    /// シェーダーから見えるヒープの位置
    D3D12_CPU_DESCRIPTOR_HANDLE GetSRVHandleCPU_Visible(uint32_t index) const;

    /// シェーダーから見えるヒープは読むのが遅いので、CopyDescriptorsSimpleのコピー元にはこちらを使う
    D3D12_CPU_DESCRIPTOR_HANDLE GetSRVHandleCPU_ForCopying(uint32_t index) const;

    /// GetSRVHandleCPU_Visibleと同じ位置を返す
    D3D12_CPU_DESCRIPTOR_HANDLE GetSRVHandleCPU(uint32_t index) const;

    ID3D12DescriptorHeap* GetSRVHeap() const { return srvHeap_.Get(); }

    uint32_t Allocate() { return AllocateIndex(); }

private:
    /// 空きが無いときは、続けられないので知らせて終了する
    uint32_t AllocateIndex();

    ID3D12Device* device_ = nullptr;               
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> srvHeap_;
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> srvHeapCPU_;
    uint32_t srvDescriptorSize_ = 0;

    std::unique_ptr<SRVAllocator> allocator_;
};

}