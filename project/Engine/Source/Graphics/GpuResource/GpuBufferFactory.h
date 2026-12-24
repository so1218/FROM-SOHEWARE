#pragma once

namespace FS
{

/// バッファを作り、書き込めるようにマップする
class GpuBufferFactory
{
public:
    static Microsoft::WRL::ComPtr<ID3D12Resource> CreateBufferResource(
        ID3D12Device* device,
        size_t sizeInBytes,
        D3D12_RESOURCE_FLAGS flags = D3D12_RESOURCE_FLAG_NONE,
        D3D12_RESOURCE_STATES initialState = D3D12_RESOURCE_STATE_GENERIC_READ,
        D3D12_HEAP_TYPE heapType = D3D12_HEAP_TYPE_UPLOAD
    );

    static Microsoft::WRL::ComPtr<ID3D12Resource> CreateUAVBufferResource(ID3D12Device* device, size_t size);

    /// 頂点やインデックスのバッファを作り、マップしたまま返す
    template <typename T>
    static Microsoft::WRL::ComPtr<ID3D12Resource> CreateMappedBuffer(
        ID3D12Device* device,
        size_t elementCount,
        T** outMappedData)
    {
        size_t sizeInBytes = sizeof(T) * elementCount;
        auto buffer = CreateBufferResource(device, sizeInBytes);

        buffer->Map(0, nullptr, reinterpret_cast<void**>(outMappedData));
        return buffer;
    }

    /// 定数バッファを256バイトの倍数の大きさで作り、マップしたまま返す
    template <typename T>
    static Microsoft::WRL::ComPtr<ID3D12Resource> CreateMappedConstantBuffer(
        ID3D12Device* device,
        T** outMappedData)
    {
        // 定数バッファのビューは256バイトの倍数でないと作れない
        size_t sizeInBytes = (sizeof(T) + 255) & ~255;
        auto buffer = CreateBufferResource(device, sizeInBytes);

        buffer->Map(0, nullptr, reinterpret_cast<void**>(outMappedData));
        return buffer;
    }

    /// 1つ256バイトずつに並べた定数バッファの配列を作り、マップしたまま返す
    template <typename T>
    static Microsoft::WRL::ComPtr<ID3D12Resource> CreateMappedConstantBufferArray(
        ID3D12Device* device,
        size_t elementCount,
        T** outMappedData)
    {
        size_t alignedSizePerElement = (sizeof(T) + 255) & ~255;
        size_t totalSizeInBytes = alignedSizePerElement * elementCount;

        auto buffer = CreateBufferResource(device, totalSizeInBytes);

        buffer->Map(0, nullptr, reinterpret_cast<void**>(outMappedData));
        return buffer;
    }
};

}
