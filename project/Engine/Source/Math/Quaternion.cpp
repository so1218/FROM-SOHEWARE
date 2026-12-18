#include "pch.h"
#include "Quaternion.h"
#include "MathUtils.h"

namespace FS
{

// これより小さい長さは0とみなす
static const float kEpsilon = 1e-6f;

Quaternion Quaternion::operator*(const Quaternion& rhs) const
{
    return {
        y * rhs.z - z * rhs.y + x * rhs.w + w * rhs.x,
        z * rhs.x - x * rhs.z + y * rhs.w + w * rhs.y,
        x * rhs.y - y * rhs.x + z * rhs.w + w * rhs.z,
        w * rhs.w - x * rhs.x - y * rhs.y - z * rhs.z
    };
}

Quaternion Quaternion::Identity()
{
    return Quaternion(0.0f, 0.0f, 0.0f, 1.0f);
}

Quaternion Quaternion::MakeFromTwoVectors(const Vector3& from, const Vector3& to)
{
    float fromLengthSquared = from.LengthSq();
    float toLengthSquared = to.LengthSq();

    // どちらかが0ベクトルなら、向きが決まらないので回さない
    if (fromLengthSquared < kEpsilon || toLengthSquared < kEpsilon)
    {
        return Quaternion::Identity();
    }

    Vector3 v0 = from.Normalize();
    Vector3 v1 = to.Normalize();

    float dot = v0.Dot(v1);

    // 同じ向きなら回さない
    if (dot >= 1.0f - kEpsilon)
    {
        return Quaternion::Identity();
    }

    // 逆向きは外積で軸が決まらないので、v0に垂直な軸で180度回す
    if (dot <= -1.0f + kEpsilon)
    {
        Vector3 axis = Vector3(1.0f, 0.0f, 0.0f).Cross(v0);

        // v0がX軸と平行なら、Y軸との外積を使う
        if (axis.LengthSq() < kEpsilon)
        {
            axis = Vector3(0.0f, 1.0f, 0.0f).Cross(v0);
        }

        axis = axis.Normalize();
        return Quaternion::FromAxisAngle(axis, Math::PI);
    }

    Vector3 cross = v0.Cross(v1);
    float crossLength = cross.Length();

    // 平行に近くて軸が決まらないときは回さない
    if (crossLength < kEpsilon)
    {
        return Quaternion::Identity();
    }

    Vector3 axis = cross / crossLength;
    float angle = std::acos(std::clamp(dot, -1.0f, 1.0f)); // 誤差で1を少し超えるとacosがNaNを返す

    return Quaternion::FromAxisAngle(axis, angle);
}

Quaternion Quaternion::FromMatrix(const Matrix4x4& m)
{
    Quaternion q;
    float trace = m.m[0][0] + m.m[1][1] + m.m[2][2];

    if (trace > 0.0f)
    {
        float s = std::sqrt(trace + 1.0f) * 2.0f;
        if (s < kEpsilon)
        {
            s = 1.0f;
        }
        float invS = 1.0f / s;

        q.w = 0.25f * s;
        q.x = (m.m[1][2] - m.m[2][1]) * invS;
        q.y = (m.m[2][0] - m.m[0][2]) * invS;
        q.z = (m.m[0][1] - m.m[1][0]) * invS;
    }
    else if ((m.m[0][0] > m.m[1][1]) && (m.m[0][0] > m.m[2][2]))
    {
        float s = std::sqrt(1.0f + m.m[0][0] - m.m[1][1] - m.m[2][2]) * 2.0f;
        if (s < kEpsilon)
        {
            s = 1.0f;
        }
        float invS = 1.0f / s;

        q.w = (m.m[1][2] - m.m[2][1]) * invS;
        q.x = 0.25f * s;
        q.y = (m.m[0][1] + m.m[1][0]) * invS;
        q.z = (m.m[0][2] + m.m[2][0]) * invS;
    }
    else if (m.m[1][1] > m.m[2][2])
    {
        float s = std::sqrt(1.0f + m.m[1][1] - m.m[0][0] - m.m[2][2]) * 2.0f;
        if (s < kEpsilon)
        {
            s = 1.0f;
        }
        float invS = 1.0f / s;

        q.w = (m.m[2][0] - m.m[0][2]) * invS;
        q.x = (m.m[0][1] + m.m[1][0]) * invS;
        q.y = 0.25f * s;
        q.z = (m.m[1][2] + m.m[2][1]) * invS;
    }
    else
    {
        float s = std::sqrt(1.0f + m.m[2][2] - m.m[0][0] - m.m[1][1]) * 2.0f;
        if (s < kEpsilon)
        {
            s = 1.0f;
        }
        float invS = 1.0f / s;

        q.w = (m.m[0][1] - m.m[1][0]) * invS;
        q.x = (m.m[0][2] + m.m[2][0]) * invS;
        q.y = (m.m[1][2] + m.m[2][1]) * invS;
        q.z = 0.25f * s;
    }

    return q;
}

Vector3 Quaternion::ToEuler(const Quaternion& q)
{
    // 長さが1でないと式が合わないので、正規化してから使う
    Quaternion nq = q.Normalize();
    Vector3 euler;

    // Y軸まわり
    float sinp = 2.0f * (nq.w * nq.y - nq.z * nq.x);
    if (std::abs(sinp) >= 1.0f)
    {
        euler.y = std::copysign(Math::PI / 2.0f, sinp); // 真上と真下ではasinが使えないので ±90度にする
    }
    else
    {
        euler.y = std::asin(sinp);
    }

    // X軸まわり
    float sinr = 2.0f * (nq.w * nq.x + nq.y * nq.z);
    float cosr = 1.0f - 2.0f * (nq.x * nq.x + nq.y * nq.y);
    euler.x = std::atan2(sinr, cosr);

    // Z軸まわり
    float siny = 2.0f * (nq.w * nq.z + nq.x * nq.y);
    float cosy = 1.0f - 2.0f * (nq.y * nq.y + nq.z * nq.z);
    euler.z = std::atan2(siny, cosy);

    return euler;
}

float Quaternion::Norm() const
{
    return std::sqrt(x * x + y * y + z * z + w * w);
}

Quaternion Quaternion::Normalize() const
{
    float n = Norm();
    if (n < kEpsilon) return Identity();

    float invN = 1.0f / n;
    return Quaternion(x * invN, y * invN, z * invN, w * invN);
}

Quaternion Quaternion::Conjugate() const
{
    return Quaternion(-x, -y, -z, w);
}

Quaternion Quaternion::Inverse() const
{
    float nSq = x * x + y * y + z * z + w * w;
    if (nSq < kEpsilon) return Identity();

    float invSq = 1.0f / nSq;
    return Quaternion(-x * invSq, -y * invSq, -z * invSq, w * invSq);
}

Vector3 Quaternion::RotateVector(const Vector3& v) const
{
    Quaternion p(v.x, v.y, v.z, 0.0f);

    Quaternion inv = this->Conjugate();
    Quaternion result = (*this) * p * inv;

    return { result.x, result.y, result.z };
}

Quaternion Quaternion::FromAxisAngle(const Vector3& axis, float angle)
{
    float axisLengthSquared = axis.LengthSq();
    if (axisLengthSquared < kEpsilon)
    {
        // 軸の長さが0なら回さない
        return Identity();
    }

    Vector3 nAxis = axis.Normalize(); 
    float half = angle * 0.5f;
    float s = sinf(half);
    return Quaternion(nAxis.x * s, nAxis.y * s, nAxis.z * s, cosf(half));
}

Quaternion Quaternion::Slerp(const Quaternion& q0, const Quaternion& q1, float t)
{
    float cosTheta = Dot(q0, q1);
    Quaternion q1mod = q1;

    if (cosTheta < 0.0f)
    {
        q1mod = Quaternion(-q1.x, -q1.y, -q1.z, -q1.w);
        cosTheta = -cosTheta;
    }

    // ほとんど同じ向きなら、q0をそのまま返す
    if (cosTheta >= 1.0f - kEpsilon)
    {
        return q0;
    }

    float theta = std::acos(std::clamp(cosTheta, -1.0f, 1.0f));
    float sinTheta = std::sin(theta);

    if (std::abs(sinTheta) < kEpsilon)
    {
        Quaternion result(
            q0.x * (1.0f - t) + q1mod.x * t,
            q0.y * (1.0f - t) + q1mod.y * t,
            q0.z * (1.0f - t) + q1mod.z * t,
            q0.w * (1.0f - t) + q1mod.w * t
        );
        return result.Normalize();
    }

    float w0 = std::sin((1.0f - t) * theta) / sinTheta;
    float w1 = std::sin(t * theta) / sinTheta;

    return Quaternion(
        q0.x * w0 + q1mod.x * w1,
        q0.y * w0 + q1mod.y * w1,
        q0.z * w0 + q1mod.z * w1,
        q0.w * w0 + q1mod.w * w1
    );
}

float Quaternion::Dot(const Quaternion& q1, const Quaternion& q2)
{
    return q1.x * q2.x + q1.y * q2.y + q1.z * q2.z + q1.w * q2.w;
}

Quaternion Quaternion::FromEuler(const Vector3& euler)
{
    Quaternion qx = Quaternion::FromAxisAngle({ 1,0,0 }, euler.x);
    Quaternion qy = Quaternion::FromAxisAngle({ 0,1,0 }, euler.y);
    Quaternion qz = Quaternion::FromAxisAngle({ 0,0,1 }, euler.z);

    // X、Y、Zの順に回す
    return qz * qy * qx;
}

Quaternion Quaternion::LookRotation(const Vector3& forward, const Vector3& up)
{
    float forwardLengthSquared = forward.LengthSq();
    if (forwardLengthSquared < kEpsilon)
    {
        return Quaternion::Identity();
    }

    Vector3 forwardAxis = forward.Normalize();

    Vector3 upAxis = up;
    if (upAxis.LengthSq() < kEpsilon)
    {
        upAxis = Vector3(0.0f, 1.0f, 0.0f);
    }
    else
    {
        upAxis = upAxis.Normalize();
    }

    Vector3 rightAxis = upAxis.Cross(forwardAxis);
    float rightLengthSquared = rightAxis.LengthSq();

    // upとforwardが平行だと右が決まらないので、別の上を使う
    if (rightLengthSquared < kEpsilon)
    {
        if (std::abs(upAxis.y) > 0.99f) 
        {
            upAxis = Vector3(0.0f, 0.0f, 1.0f);
        }
        else 
        {
            upAxis = Vector3(0.0f, 1.0f, 0.0f);
        }

        rightAxis = upAxis.Cross(forwardAxis);
        if (rightAxis.LengthSq() < kEpsilon) return Quaternion::Identity();
    }

    rightAxis = rightAxis.Normalize();

    Vector3 newUp = forwardAxis.Cross(rightAxis);

    // FromMatrixに合わせて、上の3行に右と上と前の軸を入れる
    Matrix4x4 matrix;
    matrix.m[0][0] = rightAxis.x;     matrix.m[0][1] = rightAxis.y;     matrix.m[0][2] = rightAxis.z;     matrix.m[0][3] = 0.0f;
    matrix.m[1][0] = newUp.x; matrix.m[1][1] = newUp.y; matrix.m[1][2] = newUp.z; matrix.m[1][3] = 0.0f;
    matrix.m[2][0] = forwardAxis.x;     matrix.m[2][1] = forwardAxis.y;     matrix.m[2][2] = forwardAxis.z;     matrix.m[2][3] = 0.0f;
    matrix.m[3][0] = 0.0f;    matrix.m[3][1] = 0.0f;    matrix.m[3][2] = 0.0f;    matrix.m[3][3] = 1.0f;

    return Quaternion::FromMatrix(matrix);
}

Matrix4x4 Quaternion::ToMatrix() const 
{
    Matrix4x4 result;

    float xx = x * x;
    float yy = y * y;
    float zz = z * z;
    float xy = x * y;
    float xz = x * z;
    float yz = y * z;
    float wx = w * x;
    float wy = w * y;
    float wz = w * z;

    result.m[0][0] = 1.0f - 2.0f * (yy + zz);
    result.m[0][1] = 2.0f * (xy + wz);
    result.m[0][2] = 2.0f * (xz - wy);
    result.m[0][3] = 0.0f;

    result.m[1][0] = 2.0f * (xy - wz);
    result.m[1][1] = 1.0f - 2.0f * (xx + zz);
    result.m[1][2] = 2.0f * (yz + wx);
    result.m[1][3] = 0.0f;

    result.m[2][0] = 2.0f * (xz + wy);
    result.m[2][1] = 2.0f * (yz - wx);
    result.m[2][2] = 1.0f - 2.0f * (xx + yy);
    result.m[2][3] = 0.0f;

    result.m[3][0] = 0.0f;
    result.m[3][1] = 0.0f;
    result.m[3][2] = 0.0f;
    result.m[3][3] = 1.0f;

    return result;
}

}