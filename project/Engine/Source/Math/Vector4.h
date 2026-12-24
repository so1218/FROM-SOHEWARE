#pragma once

namespace FS
{

class Matrix4x4;

class Vector4
{
public:
    float x, y, z, w;

    Vector4();
    Vector4(float x, float y, float z, float w);

    Vector4& operator+=(const Vector4& other);
    Vector4& operator-=(const Vector4& other);
    Vector4& operator*=(float scalar);
    Vector4& operator/=(float scalar);

    Vector4 operator+(const Vector4& other) const;
    Vector4 operator-(const Vector4& other) const;
    Vector4 operator*(float scalar) const;
    Vector4 operator/(float scalar) const;

    bool operator==(const Vector4& other) const;
    bool operator!=(const Vector4& other) const;

    float Length() const;
    Vector4 Normalize() const;
    float Dot(const Vector4& other) const;
};

struct Vector4Int
{
    int x, y, z, w;
};

Vector4 operator*(const Matrix4x4& matrix, const Vector4& vec);

}
