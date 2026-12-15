#pragma once
#include "Structures.h"    

namespace FS
{

/// 頂点とインデックスのバッファとビューを持つ
class Mesh
{
public:
    void InitializeVertexOnly(ID3D12Device* device, const std::vector<VertexData>& vertices);

    void Initialize(ID3D12Device* device, const std::vector<VertexData>& vertices, const std::vector<uint32_t>& indices);

    /// TrailVertexDataをmaxVertexCount個書ける、空の頂点バッファを作る
    void InitializeVertexTrail(ID3D12Device* device, size_t maxVertexCount);

    void CreateDynamicMesh(ID3D12Device* device, size_t maxVertexCount, size_t stride);

    size_t GetVertexCount() const { return vertexCount_; }
    size_t GetIndexCount() const { return indexCount_; }

    ID3D12Resource* GetVertexResource() const { return vertexResource_.Get(); }

    const D3D12_VERTEX_BUFFER_VIEW& GetVertexBufferView() const { return vertexBufferView_; }
    const D3D12_INDEX_BUFFER_VIEW& GetIndexBufferView() const { return indexBufferView_; }

    void SetVertexCount(size_t count) { vertexCount_ = count; }
    void SetIndexCount(size_t count) { indexCount_ = count; }

private:
    Microsoft::WRL::ComPtr<ID3D12Resource> vertexResource_;
    Microsoft::WRL::ComPtr<ID3D12Resource> indexResource_;

    D3D12_VERTEX_BUFFER_VIEW vertexBufferView_{};
    D3D12_INDEX_BUFFER_VIEW indexBufferView_{};

    VertexData* vertexData_ = nullptr;
    size_t vertexCount_ = 0;
    size_t indexCount_ = 0;
};

}