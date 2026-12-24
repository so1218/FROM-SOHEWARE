#include "pch.h"
#include "FrameConstants.h"
#include "DevError.h"
#include "GpuBufferFactory.h"
#include "Frustum.h"
#include "TimeManager.h"
#include "Engine.h"

namespace FS
{

void FrameConstants::Initialize(ID3D12Device* device)
{
    constantBuffer_ = GpuBufferFactory::CreateBufferResource(device, sizeof(FrameData));

    DevError::FatalIfFailed(constantBuffer_->Map(0, nullptr, reinterpret_cast<void**>(&frameData_)), "Map");

    memset(frameData_, 0, sizeof(FrameData));

    frameData_->nearClip = 0.1f;
    frameData_->farClip = 1000.0f;
    frameData_->viewProjectionMatrix = Matrix4x4::MakeIdentity();
}

void FrameConstants::SetCullingView(const Matrix4x4& viewProjection, const Vector3& cameraPosition)
{
    frameData_->cullingCameraPosition = cameraPosition;

    Frustum frustum;
    frustum.ExtractFromMatrix(viewProjection);
    for (int i = 0; i < 6; ++i)
    {
        frameData_->frustumPlanes[i] = { frustum.planes[i].a, frustum.planes[i].b, frustum.planes[i].c, frustum.planes[i].d };
    }
}

void FrameConstants::Update(
    const Matrix4x4& viewMatrix,
    const Matrix4x4& projectionMatrix,
    const Vector3& eyePosition,
    float nearClip,
    float farClip,
    const DirectionalLight& mainLight
)
{
    // 上書きする前に、前フレームの値として残す
    frameData_->prevViewProj = frameData_->viewProjectionMatrix;
    frameData_->prevCameraWorldPosition = frameData_->cameraWorldPosition;

    Matrix4x4 viewProjectionMatrix = viewMatrix * projectionMatrix;
    Matrix4x4 invVP = Matrix4x4::Inverse(viewProjectionMatrix);
    Matrix4x4 invProj = Matrix4x4::Inverse(projectionMatrix);

    frameData_->lightViewProj = mainLight.viewProj;

    frameData_->cameraWorldPosition = eyePosition;
    frameData_->cullingCameraPosition = eyePosition;
    frameData_->viewProjectionMatrix = viewProjectionMatrix;
    frameData_->invViewProj = invVP;
    frameData_->invProjMatrix = invProj;

    Frustum frustum;
    frustum.ExtractFromMatrix(viewProjectionMatrix);
    for (int i = 0; i < 6; ++i)
    {
        frameData_->frustumPlanes[i] = {
            frustum.planes[i].a,
            frustum.planes[i].b,
            frustum.planes[i].c,
            frustum.planes[i].d
        };
    }

    frameData_->viewMatrix = viewMatrix;
    frameData_->projectionMatrix = projectionMatrix;

    frameData_->cameraRight = { viewMatrix.m[0][0], viewMatrix.m[1][0], viewMatrix.m[2][0] };
    frameData_->cameraUp = { viewMatrix.m[0][1], viewMatrix.m[1][1], viewMatrix.m[2][1] };

    frameData_->nearClip = nearClip;
    frameData_->farClip = farClip;

    Vector3 direction = mainLight.direction;
    float length = sqrt(direction.x * direction.x + direction.y * direction.y + direction.z * direction.z);
    frameData_->mainLightDirection = { direction.x / length, direction.y / length, direction.z / length };

    // シェーダーで掛けなくていいように、色に強さを掛けて送る
    frameData_->mainLightColor =
    {
        mainLight.color.x * mainLight.intensity,
        mainLight.color.y * mainLight.intensity,
        mainLight.color.z * mainLight.intensity
    };

    frameData_->mainLightVolumetricScatteringIntensity = mainLight.volumetricScatteringIntensity;

    frameData_->prevTime = frameData_->time;
    frameData_->time = TimeManager::GetInstance().GetTotalTime();
    frameData_->deltaTime = TimeManager::GetInstance().GetDeltaTime();

    frameData_->iResolution = Vector2(1, 1);
    frameData_->screenResolution = Vector2(static_cast<float>(Engine::GetClientWidth()), static_cast<float>(Engine::GetClientHeight()));

    // 大きくなりすぎないよう、1000で0に戻す
    frameData_->frameIndex = (frameData_->frameIndex + 1) % 1000;
}

}
