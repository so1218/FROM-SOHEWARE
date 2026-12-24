#pragma once
#include "Vector3.h"
#include "Vector4.h"
#include "Matrix4x4.h"

namespace FS
{

class RendererManager;
class Camera;

/// 開発用の構成でだけ線で形を描き、ほかの構成では何もしない
class DebugDraw
{
public:
#ifdef ENABLE_DEBUG_DRAW
    static void Initialize(RendererManager* rendererManager);

    static void DrawLine(const Vector3& start, const Vector3& end, const Vector4& color);
    static void DrawAABB(const Vector3& min, const Vector3& max, const Vector4& color);
    /// sizeは箱の辺の長さ
    static void DrawOBB(const Vector3& center, const Vector3& size, const Matrix4x4& rotation, const Vector4& color);
    static void DrawSphere(const Vector3& center, float radius, const Vector4& color);
    static void DrawFrustum(const Matrix4x4& viewProjectionMatrix, const Vector4& color);
#else
    // ENABLE_DEBUG_DRAWが無い構成では、呼んでも何もしない
    static inline void Initialize(RendererManager*) {}
    static inline void DrawLine(const Vector3&, const Vector3&, const Vector4&) {}
    static inline void DrawAABB(const Vector3&, const Vector3&, const Vector4&) {}
    static inline void DrawOBB(const Vector3&, const Vector3&, const Matrix4x4&, const Vector4&) {}
    static inline void DrawSphere(const Vector3&, float, const Vector4&) {}
    static inline void DrawFrustum(const Matrix4x4&, const Vector4&) {}
#endif

    static void SetEnabled(bool enabled) { enabled_ = enabled; }
    static bool IsEnabled() { return enabled_; }

private:
#ifdef ENABLE_DEBUG_DRAW
    static RendererManager* rendererManager_;
#endif
    static bool enabled_;
};

}
