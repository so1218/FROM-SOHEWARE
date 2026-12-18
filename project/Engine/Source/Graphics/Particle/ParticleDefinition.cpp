#include "pch.h"
#include "ParticleDefinition.h"

namespace FS
{

Vector3 ShapeModule::GetInitialPositionOffset() const
{
    switch (type)
    {
    case Type::Point:
        return { 0.0f, 0.0f, 0.0f }; 

    case Type::Box:
        return {
            Math::RandomFloat(-boxSize.x / 2.0f, boxSize.x / 2.0f),
            Math::RandomFloat(-boxSize.y / 2.0f, boxSize.y / 2.0f),
            Math::RandomFloat(-boxSize.z / 2.0f, boxSize.z / 2.0f)
        };

    case Type::Sphere:
    {
        // 球の表面から一様に選ぶ
        float phi = Math::RandomFloat(0.0f, 2.0f * Math::PI);
        float cosTheta = Math::RandomFloat(-1.0f, 1.0f);
        float theta = acosf(cosTheta);

        Vector3 unitSpherePoint = {
            sinf(theta) * cosf(phi),
            sinf(theta) * sinf(phi),
            cosf(theta)
        };

        // 半径0の軸を消し、円や線の上に出す
        if (radius.x == 0.0f)
        {
            unitSpherePoint.x = 0.0f;
        }
        if (radius.y == 0.0f)
        {
            unitSpherePoint.y = 0.0f;
        }
        if (radius.z == 0.0f)
        {
            unitSpherePoint.z = 0.0f;
        }

        unitSpherePoint = unitSpherePoint.Normalize();

        Vector3 ellipsoidPoint = {
            unitSpherePoint.x * radius.x,
            unitSpherePoint.y * radius.y,
            unitSpherePoint.z * radius.z
        };

        // 立方根で縮めると、中まで均一に埋まる
        if (!emitFromEdge)
        {
            ellipsoidPoint = ellipsoidPoint * cbrtf(Math::RandomFloat(0.0f, 1.0f));
        }

        return ellipsoidPoint;
    }
    }

    return { 0.0f, 0.0f, 0.0f };
}

}