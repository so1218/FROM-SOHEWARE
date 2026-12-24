#pragma once

namespace FS
{

class Vector2
{
public:
    float x, y;

    Vector2();
    Vector2(float x, float y);

    Vector2& operator+=(const Vector2& other);
    Vector2& operator-=(const Vector2& other);
    Vector2& operator*=(float scalar);
    Vector2& operator/=(float scalar);

    Vector2 operator+(const Vector2& other) const;
    Vector2 operator-(const Vector2& other) const;
    Vector2 operator*(float scalar) const;
    Vector2 operator/(float scalar) const;

    bool operator==(const Vector2& other) const;
    bool operator!=(const Vector2& other) const;

    float Length() const;
    float LengthSq() const;
    Vector2 Normalize() const;
    float Dot(const Vector2& other) const;

    static float DistanceSquared(const Vector2& v1, const Vector2& v2);
    static float Distance(const Vector2& v1, const Vector2& v2);
};

struct Vector2Int
{
    int x, y;

    Vector2Int operator+(const Vector2Int& other) const;
};

}
