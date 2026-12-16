#pragma once
#include "RenderCommon.h"
#include "Structures.h"
#include "TerrainRenderer.h"

namespace FS
{

class Engine;

/// ハイトマップの1ピクセルを1頂点とした地形
class Terrain
{
public:
    struct Parameters
    {
        float maxHeight = 20.0f;
        float cellSize = 1.0f; // 頂点の間隔
    };

    Terrain(Engine* engine);
    /// 地形はステージごとに作り直されるので、自分で確保したSRVを返す
    ~Terrain();

    void Draw();

    bool LoadFromHeightmap(const std::string& heightmapTextureName, float cellSize);

    /// CPUで作った高さから作る
    bool LoadFromHeightRatios(const std::vector<float>& heightRatios, uint32_t width, uint32_t height, float cellSize, float maxHeight);

    /// 遠景の地形として描く
    void SetDrawAsVista(bool isVista) { isVista_ = isVista; }
    /// 質感と模様の位置を、つながる先の地形にそろえる
    void ShareMaterialFrom(const Terrain* source) { materialSource_ = source; }
    /// XZがこの範囲に収まるチャンクは描かない
    void SetHiddenArea(const Vector2& min, const Vector2& max);

    /// 地形の中心の位置
    Vector3& GetPosition() { return position_; }

    /// 位置や高さ、ハイトマップが変わるたびに増える
    uint32_t GetShapeVersion() const { return shapeVersion_; }
    void MarkShapeChanged() { ++shapeVersion_; }

    /// 地形の外か、高さを持っていないときはfalseを返す
    bool GetHeightAt(float worldX, float worldZ, float& outHeight) const;
    /// 地形の外なら0
    float GetHeight(float worldX, float worldZ) const;
    /// originからdirectionへmaxDistanceまで進め、最初に地面の下へ入る所を返す
    bool Raycast(const Vector3& origin, const Vector3& direction, float maxDistance, Vector3& outPoint) const;

    Parameters& GetParams() { return params_; }
    const Parameters& GetParams() const { return params_; }
    float GetHeightScale() const { return params_.maxHeight; }

    Vector2 GetCenterXZ() const { return { position_.x, position_.z }; }
    float GetCenterY() const { return position_.y; }
    Vector2 GetSizeXZ() const;

    std::string* GetHeightmapNamePointer() { return &heightmapTextureName_; }
    const std::string& GetHeightmapName() const { return heightmapTextureName_; }
    uint32_t* GetHeightmapHandlePointer() { return &heightMapHandle_; }

    TerrainMaterial& GetMaterial() { return material_; }

    /// 高さの地図のSRVの番号
    uint32_t GetHeightmapHandle() const { return heightMapHandle_; }
    bool HasHeightData() const { return !heightRatios_.empty(); }
    /// ワールドのXZから高さの地図のUVにする変換
    void GetTexcoordTransform(Vector2& outOrigin, Vector2& outScale) const;

private:
    struct Chunk
    {
        uint32_t startX = 0;
        uint32_t startZ = 0;
        // チャンクの高さの範囲で、カリングに使う
        float minHeightRatio = 0.0f;
        float maxHeightRatio = 0.0f;
    };

    static constexpr uint32_t kChunkCellCount = 64;

    /// heightRatios_と大きさを入れたあとに呼び、チャンクとメッシュを作り直す
    void RebuildFromHeights(uint32_t width, uint32_t height, float cellSize);
    void UploadOwnedHeightMap();

    void CreateChunks();
    void CreateMesh();
    TerrainDrawData CreateDrawData() const;

    float GetHeightRatio(uint32_t x, uint32_t z) const { return heightRatios_[z * heightMapWidth_ + x]; }
    /// ハイトマップの(0, 0)のピクセルにあたる頂点の、高さ0での位置
    Vector3 GetOrigin() const;

    Engine* engine_ = nullptr;
    TerrainMaterial material_;
    Vector3 position_ = { 0.0f, 0.0f, 0.0f };
    Parameters params_;
    uint32_t shapeVersion_ = 0;

    std::string heightmapTextureName_;
    uint32_t heightMapHandle_ = 0;
    uint32_t heightMapWidth_ = 0;
    uint32_t heightMapHeight_ = 0;
    std::vector<float> heightRatios_;

    // 1チャンクのマス数
    uint32_t chunkCellsX_ = 0;
    uint32_t chunkCellsZ_ = 0;
    std::vector<Chunk> chunks_;
    std::vector<TerrainChunkData> visibleChunks_;

    bool isVista_ = false;
    const Terrain* materialSource_ = nullptr;
    bool hasHiddenArea_ = false;
    Vector2 hiddenAreaMin_ = { 0.0f, 0.0f };
    Vector2 hiddenAreaMax_ = { 0.0f, 0.0f };

    /// LoadFromHeightRatiosで作る高さのテクスチャ
    Microsoft::WRL::ComPtr<ID3D12Resource> ownedHeightMap_;
    uint32_t ownedHeightMapSrvIndex_ = 0;
    bool hasOwnedHeightMapSrv_ = false;

    Microsoft::WRL::ComPtr<ID3D12Resource> vertexBuffer_;
    Microsoft::WRL::ComPtr<ID3D12Resource> indexBuffer_;
    D3D12_VERTEX_BUFFER_VIEW vertexBufferView_{};
    D3D12_INDEX_BUFFER_VIEW indexBufferView_{};
    uint32_t indexCount_ = 0;
};

}
