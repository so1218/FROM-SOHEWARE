#pragma once
#include "Matrix.h"
#include "Vector.h"

namespace FS
{
class WorldTransform;

/// ax + by + cz + d = 0の平面で、法線の向きが視界の内側
struct Plane
{
    float a, b, c, d;
};

/// カメラから見える範囲を囲む6枚の平面
struct Frustum
{
    Plane planes[6] = {};

    /// GribbとHartmannの方法で、ビュープロジェクション行列から6枚の平面を取り出す
    void ExtractFromMatrix(const Matrix4x4& vp)
    {
        // 左
        planes[0] = { vp.m[0][3] + vp.m[0][0], vp.m[1][3] + vp.m[1][0], vp.m[2][3] + vp.m[2][0], vp.m[3][3] + vp.m[3][0] };
        // 右
        planes[1] = { vp.m[0][3] - vp.m[0][0], vp.m[1][3] - vp.m[1][0], vp.m[2][3] - vp.m[2][0], vp.m[3][3] - vp.m[3][0] };
        // 下
        planes[2] = { vp.m[0][3] + vp.m[0][1], vp.m[1][3] + vp.m[1][1], vp.m[2][3] + vp.m[2][1], vp.m[3][3] + vp.m[3][1] };
        // 上
        planes[3] = { vp.m[0][3] - vp.m[0][1], vp.m[1][3] - vp.m[1][1], vp.m[2][3] - vp.m[2][1], vp.m[3][3] - vp.m[3][1] };
        // 近
        planes[4] = { vp.m[0][3] + vp.m[0][2], vp.m[1][3] + vp.m[1][2], vp.m[2][3] + vp.m[2][2], vp.m[3][3] + vp.m[3][2] };
        // 遠
        planes[5] = { vp.m[0][3] - vp.m[0][2], vp.m[1][3] - vp.m[1][2], vp.m[2][3] - vp.m[2][2], vp.m[3][3] - vp.m[3][2] };

        // 距離として比べられるよう、法線の長さを1にする
        for (int i = 0; i < 6; ++i)
        {
            float length = std::sqrt(planes[i].a * planes[i].a + planes[i].b * planes[i].b + planes[i].c * planes[i].c);
            planes[i].a /= length;
            planes[i].b /= length;
            planes[i].c /= length;
            planes[i].d /= length;
        }
    }

    /// 少しでも視界に入っていればtrueを返すが、視界の外でも角の近くではtrueになることがある
    bool IntersectsAABB(const Vector3& min, const Vector3& max) const
    {
        for (int i = 0; i < 6; ++i)
        {
            // 法線の向きにいちばん出ている角を選ぶ
            Vector3 p = min;
            if (planes[i].a >= 0)
            {
                p.x = max.x;
            }
            if (planes[i].b >= 0)
            {
                p.y = max.y;
            }
            if (planes[i].c >= 0)
            {
                p.z = max.z;
            }

            // その角でも外側なら、箱全体が外側にある
            if (planes[i].a * p.x + planes[i].b * p.y + planes[i].c * p.z + planes[i].d < 0)
            {
                return false;
            }
        }
        return true;
    }
};

}
