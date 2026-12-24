#pragma once
#include "Vector.h"
#include "Matrix.h"

namespace FS
{

class Quaternion
{
public:
    float x, y, z, w;

    Quaternion() : x(0), y(0), z(0), w(1) {}
    Quaternion(float x, float y, float z, float w) : x(x), y(y), z(z), w(w) {}

    /// a * bは、bで回してからaで回す
    Quaternion operator*(const Quaternion& rhs) const;

    static Quaternion Identity();
    static Quaternion FromAxisAngle(const Vector3& axis, float angle);
    static Quaternion Slerp(const Quaternion& q0, const Quaternion& q1, float t);
    static float Dot(const Quaternion& q1, const Quaternion& q2);
    /// eulerはラジアンで、X、Y、Zの順に回す
    static Quaternion FromEuler(const Vector3& euler);
    /// forwardをZ軸に向ける
    static Quaternion LookRotation(const Vector3& forward, const Vector3& up);
    static Quaternion MakeFromTwoVectors(const Vector3& from, const Vector3& to);
    static Quaternion FromMatrix(const Matrix4x4& m);
    /// FromEulerと同じ順のオイラー角を、ラジアンで返す
    static Vector3 ToEuler(const Quaternion& q);

    float Norm() const;
    Quaternion Normalize() const;
    Quaternion Conjugate() const;
    Quaternion Inverse() const;
    Vector3 RotateVector(const Vector3& v) const;
    Matrix4x4 ToMatrix() const;
};

}
