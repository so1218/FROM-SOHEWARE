#pragma once
#include "Vector2.h"
#include "Vector4.h"
#include "UIAnchor.h"

namespace FS
{

class Engine;
class Font;
struct Glyph;

/// 行の揃え
enum class TextAlign : int32_t
{
    Left = 0,
    Center = 1,
    Right = 2,
};

enum class TextDirection : int32_t
{
    Horizontal = 0,
    Vertical = 1,
};

/// SDFのフォントで、文字列を画面に描く
class Text
{
public:
    Text(Engine* engine, const std::string& fontName = "");

    void Draw();

    void SetText(const std::string& utf8Text);
    const std::string& GetText() const { return text_; }

    void SetFont(const std::string& fontName);
    const std::string& GetFontName() const { return fontName_; }

    void SetPosition(const Vector2& position) { position_ = position; }
    void SetScreenAnchor(const Vector2& screenAnchor) { screenAnchor_ = screenAnchor; }
    void SetPivot(const Vector2& pivot) { pivot_ = pivot; }
    void SetAlign(TextAlign align) { align_ = align; }
    void SetDirection(TextDirection direction) { direction_ = direction; }

    /// 画面基準と文章の基準点を同じ位置にそろえる
    void SetAnchor(UIAnchor anchor)
    {
        screenAnchor_ = ToAnchorVector(anchor);
        pivot_ = screenAnchor_;
    }

    void SetFontSize(float fontSize) { fontSize_ = fontSize; }
    void SetLineSpacing(float lineSpacing) { lineSpacing_ = lineSpacing; }
    /// 文字と文字の間に足すすき間 
    void SetCharacterSpacing(float characterSpacing) { characterSpacing_ = characterSpacing; }
    /// 1行の長さがこれを超えたら折り返す
    void SetWrapLength(float wrapLength) { wrapLength_ = wrapLength; }
    void SetColor(const Vector4& color) { color_ = color; }
    void SetOutline(float width, const Vector4& color)
    {
        outlineWidth_ = width;
        outlineColor_ = color;
    }
    /// 文字の後ろに影を出す
    void SetShadow(const Vector2& offset, const Vector4& color, float softness = 0.0f, float spread = 0.0f)
    {
        shadowOffset_ = offset;
        shadowColor_ = color;
        shadowSoftness_ = softness;
        shadowSpread_ = spread;
    }
    void SetLayerOrder(int layerOrder) { layerOrder_ = layerOrder; }
    void SetIsVisible(bool isVisible) { isVisible_ = isVisible; }
    /// 色と縁取りの色のアルファに掛ける
    void SetOpacity(float opacity) { opacity_ = opacity; }

    Vector2 MeasureSize() const;

    // PropertyBinderに渡すポインター
    Vector2* GetPositionPointer() { return &position_; }
    Vector2* GetScreenAnchorPointer() { return &screenAnchor_; }
    Vector2* GetPivotPointer() { return &pivot_; }
    int32_t* GetAlignPointer() { return reinterpret_cast<int32_t*>(&align_); }
    int32_t* GetDirectionPointer() { return reinterpret_cast<int32_t*>(&direction_); }
    float* GetCharacterSpacingPointer() { return &characterSpacing_; }
    float* GetWrapLengthPointer() { return &wrapLength_; }
    float* GetFontSizePointer() { return &fontSize_; }
    float* GetLineSpacingPointer() { return &lineSpacing_; }
    Vector4* GetColorPointer() { return &color_; }
    float* GetOutlineWidthPointer() { return &outlineWidth_; }
    Vector4* GetOutlineColorPointer() { return &outlineColor_; }
    Vector2* GetShadowOffsetPointer() { return &shadowOffset_; }
    Vector4* GetShadowColorPointer() { return &shadowColor_; }
    float* GetShadowSoftnessPointer() { return &shadowSoftness_; }
    float* GetShadowSpreadPointer() { return &shadowSpread_; }
    int* GetLayerOrderPointer() { return &layerOrder_; }
    bool* GetIsVisiblePointer() { return &isVisible_; }

private:
    /// 1文字の置き場所で、位置は文章の左上から
    struct GlyphPlacement
    {
        const Glyph* glyph = nullptr;
        Vector2 center;
        Vector2 size;
        float rotation = 0.0f;
    };

    struct TextLayout
    {
        std::vector<GlyphPlacement> glyphs;
        Vector2 blockSize;
    };

    TextLayout BuildLayout() const;
    float GetDisplayScale() const;
    /// 行の方向に進む量
    float GetAdvance(char32_t codepoint, const Glyph& glyph) const;
    /// 画面のピクセルをSDFの距離に直す
    float ToSdfDistance(float screenPixels) const;
    void SubmitGlyphs(const TextLayout& layout, const Vector2& blockTopLeft,
        const Vector4& color, float outlineThickness, float edgeSoftness = 0.0f) const;

    Engine* engine_ = nullptr;
    const Font* font_ = nullptr;
    std::string fontName_;

    std::string text_;
    std::u32string codepoints_;

    Vector2 position_ = { 0.0f, 0.0f };
    Vector2 screenAnchor_ = { 0.0f, 0.0f };
    Vector2 pivot_ = { 0.0f, 0.0f };
    TextAlign align_ = TextAlign::Left;
    TextDirection direction_ = TextDirection::Horizontal;

    float fontSize_ = 32.0f;
    float lineSpacing_ = 1.0f;
    float characterSpacing_ = 0.0f;
    float wrapLength_ = 0.0f;
    Vector4 color_ = { 1.0f, 1.0f, 1.0f, 1.0f };
    float outlineWidth_ = 0.0f;
    Vector4 outlineColor_ = { 0.0f, 0.0f, 0.0f, 1.0f };
    Vector2 shadowOffset_ = { 2.0f, 2.0f };
    Vector4 shadowColor_ = { 0.0f, 0.0f, 0.0f, 0.0f };
    float shadowSoftness_ = 0.0f;
    float shadowSpread_ = 0.0f;
    int layerOrder_ = 0;
    bool isVisible_ = true;
    float opacity_ = 1.0f;
};

}
