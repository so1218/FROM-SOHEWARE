#pragma once

namespace FS
{

class Vector3
{
public:
    float x, y, z;

    Vector3() : x(0), y(0), z(0) {}
    Vector3(float x, float y, float z) : x(x), y(y), z(z) {}

    Vector3& operator+=(const Vector3& other);
    Vector3& operator-=(const Vector3& other);
    Vector3& operator*=(float scalar);
    Vector3& operator/=(float scalar);

    Vector3 operator+(const Vector3& other) const;
    Vector3 operator-(const Vector3& other) const;
    Vector3 operator*(float scalar) const;
    Vector3 operator/(float scalar) const;
    friend Vector3 operator*(float scalar, const Vector3& vec);

    Vector3 operator-() const;

    /// 誤差を許さずに比べる
    bool operator==(const Vector3& other) const;
    bool operator!=(const Vector3& other) const;

    float Length() const;
    float LengthSq() const;
    /// 長さが0なら0ベクトルを返す
    Vector3 Normalize() const;
    float Dot(const Vector3& other) const;
    Vector3 Cross(const Vector3& other) const;

    static float DistanceSquared(const Vector3& v1, const Vector3& v2);
    static Vector3 Slerp(const Vector3& start, const Vector3& end, float t);
    /// currentからtargetへ、最大maxDeltaだけ近づける
    static Vector3 MoveTowards(const Vector3& current, const Vector3& target, float maxDelta);
    static Vector3 CatmullRomInterpolation(const std::vector<Vector3>& controlPoints, float globalProgress);
    /// a.x * b.xのように、成分ごとに掛ける
    static Vector3 Scale(const Vector3& a, const Vector3& b);

    // Yが上、Zが前の左手系の向き
    static Vector3 Up() { return Vector3(0.0f, 1.0f, 0.0f); }
    static Vector3 Down() { return Vector3(0.0f, -1.0f, 0.0f); }
    static Vector3 Right() { return Vector3(1.0f, 0.0f, 0.0f); }
    static Vector3 Left() { return Vector3(-1.0f, 0.0f, 0.0f); }
    static Vector3 Forward() { return Vector3(0.0f, 0.0f, 1.0f); }
    static Vector3 Back() { return Vector3(0.0f, 0.0f, -1.0f); }
    static Vector3 Zero() { return Vector3(0.0f, 0.0f, 0.0f); }

};

Vector3 operator*(float scalar, const Vector3& vec);

struct Vector3Int
{
    int x, y, z;
};

}
