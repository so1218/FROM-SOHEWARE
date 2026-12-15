#pragma once
#include "Vector2.h"
#include "UVTransform.h"
#include "Structures.h"
#include "UIAnchor.h"

namespace FS
{

class Engine;

/// スプライトのディゾルブと発光の設定
struct SpriteMaterial
{
    int32_t enableDissolve = 0; // GPUに合わせて0か1
    float dissolveThreshold = 0.5f;
    float edgeWidth = 0.05f;
    float edgeIntensity = 2.0f;
    Vector3 edgeColor = { 1.0f, 0.5f, 0.0f };
    float emissiveIntensity = 1.0f;
};

/// 画面に2Dの画像を1枚描く
class Sprite
{
public:
    Sprite(Engine* engine);
    void Draw();

    void SetTexture(const std::string& textureName);
    void SetTextureHandle(uint32_t textureHandle) { textureHandle_ = textureHandle; }
    void SetDissolveTexture(const std::string& textureName);
    void SetColor(const Vector4& color);

    /// screenAnchorの位置からのずれで、高さ720のUIの座標
    void SetPosition(const Vector2& position) { position_ = position; }
    void SetSize(const Vector2& size) { size_ = size; }
    /// ラジアン
    void SetRotation(float rotation) { rotation_ = rotation; }
    /// 画像のどこをpositionに合わせるかで、0~1
    void SetAnchorPoint(const Vector2& anchorPoint) { anchorPoint_ = anchorPoint; }

    /// 画面のどこを原点にするかで、0~1
    void SetScreenAnchor(const Vector2& screenAnchor) { screenAnchor_ = screenAnchor; }

    /// screenAnchorとanchorPointを同じ位置にそろえる
    void SetAnchor(UIAnchor anchor)
    {
        screenAnchor_ = ToAnchorVector(anchor);
        anchorPoint_ = screenAnchor_;
    }
    const Vector2& GetScreenAnchor() const { return screenAnchor_; }
    void SetLayerOrder(int order) { layerOrder_ = order; }
    void SetIsVisible(bool isVisible) { isVisible_ = isVisible; }
    void SetUVTransform(const UVTransform& uvTransform) { uvTransform_ = uvTransform; }

    /// テクスチャの一部だけを描き、xyに左上、zwに右下のUVを入れる
    void SetUVRect(const Vector4& uvRect) { uvRect_ = uvRect; }

    /// colorは0xRRGGBBAA
    void SetColor(uint32_t color) { color_ = color; }

    void SetEnableDissolve(bool enable) { material_.enableDissolve = enable ? 1 : 0; }
    SpriteMaterial* GetMaterial() { return &material_; }
    const SpriteMaterial* GetMaterial() const { return &material_; }

    Vector2& GetPosition() { return position_; }
    const Vector2& GetPosition() const { return position_; }

    Vector2& GetSize() { return size_; }
    const Vector2& GetSize() const { return size_; }

    float& GetRotation() { return rotation_; }
    const float& GetRotation() const { return rotation_; }

    uint32_t GetColor() const { return color_; }
    uint32_t* GetColorPointer() { return &color_; }

    UVTransform& GetUVTransform() { return uvTransform_; }
    const UVTransform& GetUVTransform() const { return uvTransform_; }

    int GetLayerOrder() const { return layerOrder_; }
    bool GetIsVisible() const { return isVisible_; }
    const Vector2& GetAnchorPoint() const { return anchorPoint_; }

    std::string& GetTextureName() { return textureName_; }
    std::string& GetDissolveTextureName() { return dissolveTextureName_; }
    bool* GetIsVisiblePointer() { return &isVisible_; }
    int* GetLayerOrderPointer() { return &layerOrder_; }
    Vector2* GetAnchorPointPointer() { return &anchorPoint_; }
    Vector4* GetUVRectPointer() { return &uvRect_; }
    Vector2* GetScreenAnchorPointer() { return &screenAnchor_; }

private:
    Engine* engine_ = nullptr;

    SpriteMaterial material_;                    

    Vector2 position_ = { 0.0f, 0.0f };
    Vector2 screenAnchor_ = { 0.0f, 0.0f }; // 左上
    Vector2 size_ = { 1.0f, 1.0f };
    float rotation_ = 0.0f;
    Vector2 anchorPoint_ = { 0.0f, 0.0f };         

    uint32_t color_ = 0xFFFFFFFF;

    uint32_t textureHandle_ = 0;
    uint32_t dissolveTextureHandle_ = 0;

    std::string textureName_ = "white1x1";
    std::string dissolveTextureName_ = "white1x1";

    UVTransform uvTransform_;
    Vector4 uvRect_ = { 0.0f, 0.0f, 1.0f, 1.0f };  

    bool isVisible_ = true;
    int layerOrder_ = 0;
};

}