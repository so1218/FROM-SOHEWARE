#pragma once
#include "Vector3.h"

namespace FS
{

class Matrix3x3
{
public:
    float m[3][3];

    /// すべて0にする
    Matrix3x3();

    Matrix3x3(float values[3][3]);

    Matrix3x3 operator+(const Matrix3x3& other) const;

    Matrix3x3 operator*(const Matrix3x3& other) const;

    Matrix3x3 Transpose() const;

    Vector3 TransformVector(const Vector3& v) const;

    static Matrix3x3 FromBasis(const Vector3& right, const Vector3& up, const Vector3& forward);

};

}
