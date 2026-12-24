#include "pch.h"
#include "Mesh.h"
#include "DevError.h"
#include "GpuBufferFactory.h"

namespace FS
{

void Mesh::InitializeVertexOnly(ID3D12Device* device, const std::vector<VertexData>& vertices)
{
    vertexCount_ = vertices.size();
    size_t bufferSize = sizeof(VertexData) * vertexCount_;

    vertexResource_ = GpuBufferFactory::CreateBufferResource(device, bufferSize);

    DevError::FatalIfFailed(vertexResource_->Map(0, nullptr, reinterpret_cast<void**>(&vertexData_)), "Map");
    std::memcpy(vertexData_, vertices.data(), bufferSize);

    vertexBufferView_.BufferLocation = vertexResource_->GetGPUVirtualAddress();
    vertexBufferView_.SizeInBytes = static_cast<uint32_t>(sizeof(VertexData) * vertices.size());
    vertexBufferView_.StrideInBytes = sizeof(VertexData);
}

void Mesh::Initialize(ID3D12Device* device, const std::vector<VertexData>& vertices, const std::vector<uint32_t>& indices)
{
    InitializeVertexOnly(device, vertices);

    indexCount_ = indices.size();
    size_t indexBufferSize = sizeof(uint32_t) * indexCount_;

    indexResource_ = GpuBufferFactory::CreateBufferResource(device, indexBufferSize);

    uint32_t* mappedIndex = nullptr;
    DevError::FatalIfFailed(indexResource_->Map(0, nullptr, reinterpret_cast<void**>(&mappedIndex)), "Map");
    std::memcpy(mappedIndex, indices.data(), indexBufferSize);
    indexResource_->Unmap(0, nullptr);

    indexBufferView_.BufferLocation = indexResource_->GetGPUVirtualAddress();
    indexBufferView_.SizeInBytes = static_cast<uint32_t>(sizeof(uint32_t) * indices.size());
    indexBufferView_.Format = DXGI_FORMAT_R32_UINT;
}

void Mesh::InitializeVertexTrail(ID3D12Device* device, size_t maxVertexCount)
{
    vertexCount_ = static_cast<UINT>(maxVertexCount);

    const size_t bufferSize = sizeof(TrailVertexData) * maxVertexCount;
    vertexResource_ = GpuBufferFactory::CreateBufferResource(device, bufferSize);

    vertexBufferView_.BufferLocation = vertexResource_->GetGPUVirtualAddress();
    vertexBufferView_.SizeInBytes = static_cast<UINT>(bufferSize);
    vertexBufferView_.StrideInBytes = sizeof(TrailVertexData);
}

void Mesh::CreateDynamicMesh(ID3D12Device* device, size_t maxVertexCount, size_t stride)
{
    vertexCount_ = maxVertexCount;

    size_t bufferSize = stride * vertexCount_;

    vertexResource_ = GpuBufferFactory::CreateBufferResource(device, bufferSize);

    vertexBufferView_.BufferLocation = vertexResource_->GetGPUVirtualAddress();
    vertexBufferView_.SizeInBytes = static_cast<uint32_t>(bufferSize);
    vertexBufferView_.StrideInBytes = static_cast<uint32_t>(stride);
}

}
