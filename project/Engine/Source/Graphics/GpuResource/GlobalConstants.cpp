#include "pch.h"
#include "GlobalConstants.h"
#include "BufferManager.h" 
#include "Frustum.h"
#include "TimeManager.h"
#include "Engine.h"

namespace FS
{

void GlobalConstants::Initialize(ID3D12Device* device)
{
    constantBuffer_ = BufferManager::CreateBufferResource(device, sizeof(FrameData));

    constantBuffer_->Map(0, nullptr, reinterpret_cast<void**>(&frameData_));

    memset(frameData_, 0, sizeof(FrameData));

    frameData_->nearClip = 0.1f;
    frameData_->farClip = 1000.0f;
    frameData_->viewProjectionMatrix = Matrix4x4::MakeIdentity();
}

void GlobalConstants::SetCullingView(const Matrix4x4& viewProjection, const Vector3& cameraPosition)
{
    frameData_->cullingCameraPosition = cameraPosition;

    Frustum frustum;
    frustum.ExtractFromMatrix(viewProjection);
    for (int i = 0; i < 6; ++i)
    {
        frameData_->frustumPlanes[i] = { frustum.planes[i].a, frustum.planes[i].b, frustum.planes[i].c, frustum.planes[i].d };
    }
}

void GlobalConstants::Update(
    const Matrix4x4& viewMatrix,
    const Matrix4x4& projectionMatrix,
    const Vector3& eyePos,
    float nearClip,
    float farClip,
    const DirectionalLight& mainLight
)
{
    // 上書きする前に、前フレームの値として残す
    frameData_->prevViewProj = frameData_->viewProjectionMatrix;
    frameData_->prevCameraWorldPosition = frameData_->cameraWorldPosition;

    Matrix4x4 matViewProjection = viewMatrix * projectionMatrix;
    Matrix4x4 invVP = Matrix4x4::Inverse(matViewProjection);
    Matrix4x4 invProj = Matrix4x4::Inverse(projectionMatrix);

    frameData_->lightViewProj = mainLight.viewProj;

    frameData_->cameraWorldPosition = eyePos;
    frameData_->cullingCameraPosition = eyePos;
    frameData_->viewProjectionMatrix = matViewProjection;
    frameData_->invViewProj = invVP;
    frameData_->invProjMatrix = invProj;

    Frustum frustum;
    frustum.ExtractFromMatrix(matViewProjection);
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

    Vector3 dir = mainLight.direction;
    float len = sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
    frameData_->mainLightDirection = { dir.x / len, dir.y / len, dir.z / len };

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