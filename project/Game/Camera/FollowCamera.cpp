#include "pch.h"
#include "FollowCamera.h"
#include "EditorGui.h"
#include "Inspector.h"
#include "GameRandom.h"
#include "CollisionConfig.h"
#include "CollisionManager.h"
#include "GameInput.h"
#include "ImGuiManager.h"
#include "MathUtils.h"
#include "TimeManager.h"
#include "PostEffectManager.h"

using namespace FS;

FollowCamera::FollowCamera(Engine* engine, const WorldTransform* target, Terrain* terrain)
    : engine_(engine), target_(target), terrain_(terrain)
{
}

void FollowCamera::Initialize()
{
    binder_ = std::make_unique<PropertyBinder>(engine_, "FollowCamera");

    binder_->Bind("Normal Distance", &normalDistance_, 45.0f, 0.1f, 5.0f, 200.0f);
    binder_->Bind("Normal LookAt Offset", &normalLookAtOffset_, { 0.0f, 1.5f, 0.0f });
    binder_->Bind("Normal Shoulder Offset", &normalShoulderOffset_, { -2.0f, 0.0f, 0.0f });
    binder_->Bind("Normal FOV", &normalFov_, 0.45f, 0.01f, 0.1f, 1.5f);
    binder_->Bind("Normal Deadzone", &normalDeadzone_, 0.18f, 0.005f, 0.0f, 0.9f);

    binder_->Bind("Aim Distance", &aimDistance_, 18.0f, 0.1f, 1.0f, 100.0f);
    binder_->Bind("Aim LookAt Offset", &aimLookAtOffset_, { 0.0f, 1.4f, 0.0f });
    binder_->Bind("Aim Shoulder Offset", &aimShoulderOffset_, { 1.8f, 0.1f, 0.0f });
    binder_->Bind("Aim FOV", &aimFov_, 0.35f, 0.01f, 0.1f, 1.5f);
    binder_->Bind("Aim Transition Time", &aimTransitionSmoothTime_, 0.12f, 0.01f, 0.01f, 1.0f);
    binder_->Bind("Aim Deadzone", &aimDeadzone_, 0.08f, 0.005f, 0.0f, 0.9f);
    binder_->Bind("Aim Sens Multiplier", &aimRotateSpeedMultiplier_, 0.6f, 0.05f, 0.1f, 2.0f);
    binder_->Bind("Aim Assist Enable", &isAimAssistEnabled_, true);
    binder_->Bind("Aim Assist Slowdown", &aimAssistSlowdown_, 0.5f, 0.05f, 0.0f, 1.0f);
    binder_->Bind("Aim Assist Enter Time", &aimAssistEnterTime_, 0.06f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Aim Assist Exit Time", &aimAssistExitTime_, 0.15f, 0.01f, 0.0f, 1.0f);

    binder_->Bind("Death Distance", &deathDistance_, 30.0f, 0.1f, 1.0f, 200.0f);
    binder_->Bind("Death LookAt Offset", &deathLookAtOffset_, { 0.0f, 0.5f, 0.0f });
    binder_->Bind("Death Pitch", &deathPitch_, 0.6f, 0.01f, -1.5f, 1.5f);
    binder_->Bind("Death Transition Time", &deathTransitionTime_, 0.8f, 0.01f, 0.01f, 5.0f);

    binder_->Bind("Rotate Speed Yaw", &rotateSpeedYaw_, 2.0f, 0.01f, 0.0f, 10.0f);
    binder_->Bind("Rotate Speed Pitch", &rotateSpeedPitch_, 2.0f, 0.01f, 0.0f, 10.0f);
    binder_->Bind("Mouse Sensitivity", &mouseSensitivity_, 0.0025f, 0.0001f, 0.0001f, 0.02f);
    binder_->Bind("Mouse Aim Sens Multiplier", &mouseAimSensitivityMultiplier_, 0.6f, 0.05f, 0.1f, 2.0f);
    binder_->Bind("Mouse Invert Y", &isMouseYInverted_, false);
    binder_->Bind("Rotation Acceleration Time", &rotationAccelerationTime_, 0.1f, 0.005f, 0.0f, 1.0f);
    binder_->Bind("Rotation Deceleration Time", &rotationDecelerationTime_, 0.04f, 0.005f, 0.0f, 1.0f);
    binder_->Bind("Position Lerp Speed", &positionLerpSpeed_, 8.0f, 0.1f, 0.0f, 20.0f);
    binder_->Bind("Min Pitch", &minPitch_, -0.8f, 0.05f, -1.5f, 0.0f);
    binder_->Bind("Max Pitch", &maxPitch_, 1.4f, 0.05f, 0.0f, 1.5f);

    binder_->Bind("Recoil Recovery Speed", &recoilRecoverySpeed_, 12.0f, 0.5f, 1.0f, 50.0f);

    binder_->Bind("Min Ground Offset", &minGroundOffset_, 0.8f, 0.05f, 0.0f, 5.0f);
    binder_->Bind("Ground Check Radius", &groundCheckRadius_, 0.4f, 0.05f, 0.1f, 2.0f);

    binder_->Bind("Prop Collision Enable", &isPropCollisionEnabled_, true);
    binder_->Bind("Prop Collision Radius", &propCollisionRadius_, 0.5f, 0.05f, 0.0f, 5.0f);
    binder_->Bind("Prop Collision Min Distance", &propCollisionMinDistance_, 2.0f, 0.1f, 0.0f, 20.0f);
    binder_->Bind("Prop Collision Return Time", &propCollisionReturnTime_, 0.35f, 0.01f, 0.01f, 3.0f);

    distance_ = normalDistance_;
    currentFov_ = normalFov_;
    currentLookAtOffset_ = normalLookAtOffset_;
    currentShoulderOffset_ = normalShoulderOffset_;

    yawRate_ = pitchRate_ = distanceVelocity_ = fovVelocity_ = 0.0f;
    shoulderOffsetVelocity_ = { 0.0f, 0.0f, 0.0f };
    lookAtOffsetVelocity_ = { 0.0f, 0.0f, 0.0f };

    if (target_)
    {
        smoothedTargetPosition_ = target_->GetWorldPosition();
    }
}

void FollowCamera::UpdateCamera(Camera* camera)
{
    if (!target_ || !camera) return;

    float deltaTime = TimeManager::GetInstance().GetUnscaledDeltaTime();

    const bool isAimView = isAiming_ && !isDeathFocus_;
    float activeTargetDistance = isDeathFocus_ ? deathDistance_ : (isAimView ? aimDistance_ : normalDistance_);
    Vector3 activeTargetShoulder = isDeathFocus_ ? Vector3(0.0f, 0.0f, 0.0f) : (isAimView ? aimShoulderOffset_ : normalShoulderOffset_);
    Vector3 activeTargetLookAt = isDeathFocus_ ? deathLookAtOffset_ : (isAimView ? aimLookAtOffset_ : normalLookAtOffset_);
    float activeTargetFov = isAimView ? aimFov_ : normalFov_;
    const float transitionTime = isDeathFocus_ ? deathTransitionTime_ : aimTransitionSmoothTime_;

    const float targetDistance = std::clamp(activeTargetDistance, minDistance_, maxDistance_);
    distance_ = SmoothDamp(distance_, targetDistance, distanceVelocity_, transitionTime, deltaTime);

    currentShoulderOffset_.x = SmoothDamp(currentShoulderOffset_.x, activeTargetShoulder.x, shoulderOffsetVelocity_.x, transitionTime, deltaTime);
    currentShoulderOffset_.y = SmoothDamp(currentShoulderOffset_.y, activeTargetShoulder.y, shoulderOffsetVelocity_.y, transitionTime, deltaTime);
    currentShoulderOffset_.z = SmoothDamp(currentShoulderOffset_.z, activeTargetShoulder.z, shoulderOffsetVelocity_.z, transitionTime, deltaTime);

    currentLookAtOffset_.x = SmoothDamp(currentLookAtOffset_.x, activeTargetLookAt.x, lookAtOffsetVelocity_.x, transitionTime, deltaTime);
    currentLookAtOffset_.y = SmoothDamp(currentLookAtOffset_.y, activeTargetLookAt.y, lookAtOffsetVelocity_.y, transitionTime, deltaTime);
    currentLookAtOffset_.z = SmoothDamp(currentLookAtOffset_.z, activeTargetLookAt.z, lookAtOffsetVelocity_.z, transitionTime, deltaTime);

    currentFov_ = SmoothDamp(currentFov_, activeTargetFov, fovVelocity_, transitionTime, deltaTime);
    camera->SetFov(currentFov_);

    // エイム中は狙う先がぼけないように被写界深度を消す
    const float targetDofStrength = isAimView ? 0.0f : 1.0f;
    dofStrength_ = std::clamp(SmoothDamp(dofStrength_, targetDofStrength, dofStrengthVelocity_, transitionTime, deltaTime), 0.0f, 1.0f);
    engine_->GetPostEffectManager()->GetCompositeSettings()->dofStrength = dofStrength_;

    const float currentDeadzone = isAiming_ ? aimDeadzone_ : normalDeadzone_;
    // 倒れている間と、回せなくしている間は回せない
    const bool canLook = isLookInputEnabled_ && !isDeathFocus_;
    const Vector2 lookAxis = canLook ? GameInput::GetLookAxis(currentDeadzone) : Vector2(0.0f, 0.0f);
    const float rx = lookAxis.x;
    const float ry = lookAxis.y;

    float currentRotateSpeedYaw = isAiming_ ? rotateSpeedYaw_ * aimRotateSpeedMultiplier_ : rotateSpeedYaw_;
    float currentRotateSpeedPitch = isAiming_ ? rotateSpeedPitch_ * aimRotateSpeedMultiplier_ : rotateSpeedPitch_;

    // エイムアシスト
    const bool isAssisting = isAimAssistEnabled_ && isAiming_ && isEnemyAtCenter_;
    const float assistTime = isAssisting ? aimAssistEnterTime_ : aimAssistExitTime_;
    const float assistStep = assistTime > 0.0f ? deltaTime / assistTime : 1.0f;
    aimAssistRatio_ = isAssisting ? (std::min)(aimAssistRatio_ + assistStep, 1.0f) : (std::max)(aimAssistRatio_ - assistStep, 0.0f);
    const float assistMultiplier = 1.0f + (aimAssistSlowdown_ - 1.0f) * aimAssistRatio_;
    currentRotateSpeedYaw *= assistMultiplier;
    currentRotateSpeedPitch *= assistMultiplier;

    // 角度を追いかけると離したあとも遅れた分だけ回り続けるので、角度ではなく回す速さを滑らかにする
    yawRate_ = ApproachRotationRate(yawRate_, rx * currentRotateSpeedYaw, currentRotateSpeedYaw, deltaTime);
    pitchRate_ = ApproachRotationRate(pitchRate_, -ry * currentRotateSpeedPitch, currentRotateSpeedPitch, deltaTime);

    currentYaw_ = std::remainder(currentYaw_ + yawRate_ * deltaTime, Math::PI * 2.0f);
    currentPitch_ += pitchRate_ * deltaTime;

    // マウスは動かした量をそのまま角度にする
    if (canLook)
    {
        const Vector2 mouseDelta = GameInput::GetMouseLookDelta();
        const float mouseSensitivity = isAiming_ ? mouseSensitivity_ * mouseAimSensitivityMultiplier_ : mouseSensitivity_;
        const float pitchSign = isMouseYInverted_ ? -1.0f : 1.0f;
        currentYaw_ = std::remainder(currentYaw_ + mouseDelta.x * mouseSensitivity, Math::PI * 2.0f);
        currentPitch_ += mouseDelta.y * mouseSensitivity * pitchSign;
    }

    if (isDeathFocus_)
    {
        currentPitch_ = SmoothDamp(currentPitch_, deathPitch_, deathPitchVelocity_, deathTransitionTime_, deltaTime);
    }

    // 上下の端に当たったら、その向きの勢いは捨てる
    if (currentPitch_ <= minPitch_ || currentPitch_ >= maxPitch_)
    {
        currentPitch_ = std::clamp(currentPitch_, minPitch_, maxPitch_);
        pitchRate_ = 0.0f;
    }

    // 反動はフレームレートによらず同じ速さで戻し、重いフレームでも0を通り過ぎない
    const float recoilBlend = 1.0f - std::exp(-recoilRecoverySpeed_ * deltaTime);
    recoilPitch_ = Math::Lerp(recoilPitch_, 0.0f, recoilBlend);
    recoilYaw_ = Math::Lerp(recoilYaw_, 0.0f, recoilBlend);

    float finalYaw = currentYaw_ + recoilYaw_;
    float finalPitch = currentPitch_ + recoilPitch_;

    Vector3 actualPlayerPosition = target_->translation_;
    const float positionBlend = 1.0f - std::exp(-positionLerpSpeed_ * deltaTime);
    // フレームレートによらず同じ速さで追いつくよう、毎フレーム残りの距離の割合で寄せる
    smoothedTargetPosition_ = Math::Lerp(smoothedTargetPosition_, actualPlayerPosition, positionBlend);

    Quaternion yawRotation = Quaternion::FromEuler({ 0.0f, finalYaw, 0.0f });
    Vector3 rotatedShoulderOffset = yawRotation.RotateVector(currentShoulderOffset_);

    float horizontalDistance = std::cos(finalPitch) * distance_;
    Vector3 sphereOffset = {
        std::sin(finalYaw) * horizontalDistance,
        std::sin(finalPitch) * distance_,
        std::cos(finalYaw) * horizontalDistance
    };

    Vector3 centerPosition = smoothedTargetPosition_ + currentLookAtOffset_;

    // 岩や建物があれば、肩越しのずれと距離を縮めてプレイヤー側へ寄せる
    const float shoulderLength = rotatedShoulderOffset.Length();
    UpdateCollisionPull(shoulderPull_, shoulderPullVelocity_, shoulderLength - CastPropDistance(centerPosition, rotatedShoulderOffset), deltaTime);
    const float shoulderScale = (shoulderLength > 0.0001f) ? std::max(0.0f, shoulderLength - shoulderPull_) / shoulderLength : 1.0f;
    const Vector3 desiredCameraTarget = centerPosition + rotatedShoulderOffset * shoulderScale;

    // 近すぎるとプレイヤーに埋まるので、最低限の距離は残す
    const float minCameraDistance = std::min(propCollisionMinDistance_, distance_);
    const float allowedDistance = std::max(CastPropDistance(desiredCameraTarget, sphereOffset), minCameraDistance);
    UpdateCollisionPull(distancePull_, distancePullVelocity_, distance_ - allowedDistance, deltaTime);
    const float cameraDistance = std::max(distance_ - distancePull_, minCameraDistance);
    const float distanceScale = (distance_ > 0.0001f) ? cameraDistance / distance_ : 1.0f;
    Vector3 finalCameraPosition = desiredCameraTarget + sphereOffset * distanceScale;

    // 地面に埋まらないように持ち上げる
    if (terrain_)
    {
        float maxTerrainHeight = -FLT_MAX;
        float terrainHeight = 0.0f;

        Vector2 checkOffsets[] = {
            { 0.0f, 0.0f },
            { groundCheckRadius_, 0.0f },
            { -groundCheckRadius_, 0.0f },
            { 0.0f, groundCheckRadius_ },
            { 0.0f, -groundCheckRadius_ }
        };

        for (const auto& offset : checkOffsets)
        {
            if (terrain_->GetHeightAt(finalCameraPosition.x + offset.x, finalCameraPosition.z + offset.y, terrainHeight))
            {
                maxTerrainHeight = std::max(maxTerrainHeight, terrainHeight);
            }
        }

        if (maxTerrainHeight != -FLT_MAX)
        {
            float minCameraHeight = maxTerrainHeight + minGroundOffset_;
            if (finalCameraPosition.y < minCameraHeight)
            {
                finalCameraPosition.y = minCameraHeight;
            }
        }
    }

    Vector3 finalCameraForward = (desiredCameraTarget - finalCameraPosition).Normalize();

    camera->SetTranslation(finalCameraPosition);
    camera->SetRotation(Quaternion::LookRotation(finalCameraForward, { 0.0f, 1.0f, 0.0f }));
}

void FollowCamera::DrawInspector()
{
    if (!Inspector::Begin(InspectorCategory::kCamera, "追従カメラ", binder_.get()))
    {
        return;
    }

    if (EditorGui::Section("普段", ImGuiTreeNodeFlags_DefaultOpen))
    {
        binder_->Draw("Normal Distance", "プレイヤーからの距離");
        binder_->Draw("Normal LookAt Offset", "注視点オフセット");
        binder_->Draw("Normal Shoulder Offset", "肩越しオフセット (プレイヤーを横に寄せる)");
        binder_->Draw("Normal FOV", "FOV (ラジアン)");
        binder_->Draw("Normal Deadzone", "スティックのデッドゾーン");
    }

    if (EditorGui::Section("構えたとき", ImGuiTreeNodeFlags_DefaultOpen))
    {
        binder_->Draw("Aim Distance", "プレイヤーからの距離");
        binder_->Draw("Aim Shoulder Offset", "肩越しオフセット");
        binder_->Draw("Aim LookAt Offset", "注視点オフセット");
        binder_->Draw("Aim FOV", "FOV (ラジアン)");
        binder_->Draw("Aim Transition Time", "構えに切り替わる時間 (秒)");
        binder_->Draw("Aim Deadzone", "スティックのデッドゾーン");
        binder_->Draw("Aim Sens Multiplier", "スティックで回す速さの倍率");
        binder_->Draw("Aim Assist Enable", "エイムアシスト (スティックだけ)");
        binder_->Draw("Aim Assist Slowdown", "敵に乗っている間の回す速さの倍率");
        binder_->Draw("Aim Assist Enter Time", "減速を掛けきるまで (秒)");
        binder_->Draw("Aim Assist Exit Time", "減速を外しきるまで (秒)");
    }

    if (EditorGui::Section("倒れたとき"))
    {
        binder_->Draw("Death Distance", "プレイヤーからの距離");
        binder_->Draw("Death LookAt Offset", "見る位置 (プレイヤーの足元から)");
        binder_->Draw("Death Pitch", "見下ろす角度 (ラジアン)");
        binder_->Draw("Death Transition Time", "寄りきるまで (秒)");
    }

    if (EditorGui::Section("反動"))
    {
        binder_->Draw("Recoil Recovery Speed", "反動から戻る速さ");
    }

    if (EditorGui::Section("回し方"))
    {
        binder_->Draw("Rotate Speed Yaw", "スティックで左右に回す速さ");
        binder_->Draw("Rotate Speed Pitch", "スティックで上下に回す速さ");
        binder_->Draw("Mouse Sensitivity", "マウスの感度 (1 ピクセルで回す角度)");
        binder_->Draw("Mouse Aim Sens Multiplier", "構えたときのマウスの感度の倍率");
        binder_->Draw("Mouse Invert Y", "マウスの上下を逆にする");
        binder_->Draw("Rotation Acceleration Time", "回し始めの加速の時間 (秒)");
        binder_->Draw("Rotation Deceleration Time", "止めるときの減速の時間 (秒)");
        binder_->Draw("Position Lerp Speed", "プレイヤーを追う速さ");
        binder_->Draw("Min Pitch", "見下ろせる限界 (ラジアン)");
        binder_->Draw("Max Pitch", "見上げられる限界 (ラジアン)");
    }

    if (EditorGui::Section("地面との当たり"))
    {
        binder_->Draw("Min Ground Offset", "地面から離す高さ");
        binder_->Draw("Ground Check Radius", "地面を調べる半径");
    }

    if (EditorGui::Section("岩や建物との当たり"))
    {
        binder_->Draw("Prop Collision Enable", "当たったら手前に寄せる");
        binder_->Draw("Prop Collision Radius", "カメラの当たり判定の半径");
        binder_->Draw("Prop Collision Min Distance", "寄せるときの一番近い距離");
        binder_->Draw("Prop Collision Return Time", "離れたあと戻るまで (秒)");
    }

    Inspector::End();
}

void FollowCamera::Reset(Camera* camera)
{
    if (!target_ || !camera) return;

    distance_ = isAiming_ ? aimDistance_ : normalDistance_;
    currentFov_ = isAiming_ ? aimFov_ : normalFov_;
    currentShoulderOffset_ = isAiming_ ? aimShoulderOffset_ : normalShoulderOffset_;
    currentLookAtOffset_ = isAiming_ ? aimLookAtOffset_ : normalLookAtOffset_;
    dofStrength_ = isAiming_ ? 0.0f : 1.0f;
    dofStrengthVelocity_ = 0.0f;

    recoilPitch_ = 0.0f;
    recoilYaw_ = 0.0f;

    smoothedTargetPosition_ = target_->GetWorldPosition();

    yawRate_ = pitchRate_ = distanceVelocity_ = fovVelocity_ = 0.0f;
    shoulderOffsetVelocity_ = { 0.0f, 0.0f, 0.0f };
    lookAtOffsetVelocity_ = { 0.0f, 0.0f, 0.0f };
    shoulderPull_ = shoulderPullVelocity_ = distancePull_ = distancePullVelocity_ = 0.0f;

    UpdateCamera(camera);
}

void FollowCamera::SetDeathFocus(bool isDeathFocus)
{
    isDeathFocus_ = isDeathFocus;
    deathPitchVelocity_ = 0.0f;
}

void FollowCamera::PlaceBehindTarget()
{
    if (!target_) return;

    const Vector3 forward = target_->rotation_.RotateVector({ 0.0f, 0.0f, 1.0f });
    currentYaw_ = std::atan2(forward.x, forward.z) + Math::PI;
    yawRate_ = 0.0f;
    // 倒れたときに見下ろした角度などを残さない
    currentPitch_ = kDefaultPitch;
    pitchRate_ = 0.0f;
}

void FollowCamera::AddRecoil(float pitchAmount, float yawAmount)
{
    // ピッチは大きいほど見下ろすので、引いて照準を上げる
    recoilPitch_ -= pitchAmount;

    float randomYaw = GameRandom::Range(-yawAmount, yawAmount);
    recoilYaw_ += randomYaw;
}

float FollowCamera::SmoothDamp(float current, float target, float& currentVelocity,
    float smoothTime, float deltaTime, float maxSpeed)
{
    // エディターで一時停止している間はdeltaTimeが0なので、動かさない
    if (deltaTime <= 0.0f)
    {
        return current;
    }

    smoothTime = std::max(0.0001f, smoothTime);
    float omega = 2.0f / smoothTime;
    float scaledTime = omega * deltaTime;
    float decay = 1.0f / (1.0f + scaledTime + 0.48f * scaledTime * scaledTime + 0.235f * scaledTime * scaledTime * scaledTime);
    float change = current - target;
    float originalTo = target;

    float maxChange = maxSpeed * smoothTime;
    change = std::clamp(change, -maxChange, maxChange);
    target = current - change;

    float velocityTerm = (currentVelocity + omega * change) * deltaTime;
    currentVelocity = (currentVelocity - omega * velocityTerm) * decay;
    float output = target + (change + velocityTerm) * decay;

    // 行き過ぎて目標を越えないようにする
    if ((originalTo - current > 0.0f) == (output > originalTo))
    {
        output = originalTo;
        currentVelocity = 0.0f;
    }
    return output;
}

// 回転の速さを一定の加速度で目標へ近づけ、速めるときと緩めるときで最高速度までの時間を変える
float FollowCamera::ApproachRotationRate(float currentRate, float targetRate, float maxRate, float deltaTime) const
{
    // 逆向きに倒したときは、まず0まで減速する
    const bool isSpeedingUp = std::abs(targetRate) > std::abs(currentRate) && targetRate * currentRate >= 0.0f;
    const float time = isSpeedingUp ? rotationAccelerationTime_ : rotationDecelerationTime_;
    if (time <= 0.0f)
    {
        return targetRate;
    }

    const float maxChange = maxRate / time * deltaTime;
    return currentRate + std::clamp(targetRate - currentRate, -maxChange, maxChange);
}

float FollowCamera::CastPropDistance(const Vector3& origin, const Vector3& offset) const
{
    const float length = offset.Length();
    if (!collisionManager_ || !isPropCollisionEnabled_ || length <= 0.0001f)
    {
        return length;
    }

    RaycastHit hit;
    if (collisionManager_->SphereCast(origin, offset, propCollisionRadius_, length, &hit, CollisionLayer::Prop))
    {
        return hit.distance;
    }
    return length;
}

void FollowCamera::UpdateCollisionPull(float& pull, float& velocity, float targetPull, float deltaTime)
{
    targetPull = std::max(0.0f, targetPull);
    // 物に入り込まないよう、縮めるほうはすぐ合わせる
    if (targetPull >= pull)
    {
        pull = targetPull;
        velocity = 0.0f;
        return;
    }
    pull = SmoothDamp(pull, targetPull, velocity, propCollisionReturnTime_, deltaTime);
}
