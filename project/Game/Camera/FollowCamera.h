#pragma once
#include "Engine.h"
#include "ICameraController.h"
#include "PropertyBinder.h"
#include "Terrain.h"

namespace FS { class CollisionManager; }

/// プレイヤーを肩越しに追いかけ、エイムで寄り、物や地面に埋まらないようにする
class FollowCamera : public FS::ICameraController
{
public:
    FollowCamera(FS::Engine* engine, const FS::WorldTransform* target, FS::Terrain* terrain);
    void Initialize();
    void UpdateCamera(FS::Camera* camera) override;
    /// インスペクターに「追従カメラ」を出す
    /// 使っていない間とポーズ中も調整できるよう、CameraManagerではなくシーンから毎フレーム呼ぶ
    void DrawInspector();
    void Reset(FS::Camera* camera) override;
    /// プレイヤーのすぐ後ろへ置き直す
    void PlaceBehindTarget();

    /// 撃った反動で照準を上へ跳ね上げ、左右にもぶらし、時間で戻す
    void AddRecoil(float pitchAmount, float yawAmount);

    void SetAiming(bool isAiming) { isAiming_ = isAiming; }
    bool IsAiming() const { return isAiming_; }

    /// 倒れている間は操作を受け付けず、倒れた体を見下ろす位置へ寄る
    void SetDeathFocus(bool isDeathFocus);
    /// falseの間は、視点の入力でカメラを回せない
    void SetLookInputEnabled(bool isEnabled) { isLookInputEnabled_ = isEnabled; }
    /// レティクルの真ん中が敵に乗っているか
    void SetEnemyAtCenter(bool isEnemyAtCenter) { isEnemyAtCenter_ = isEnemyAtCenter; }
    /// 岩や建物に当たったときに、カメラをプレイヤー側へ寄せるのに使う
    void SetCollisionManager(FS::CollisionManager* collisionManager) { collisionManager_ = collisionManager; }

private:
    float SmoothDamp(float current, float target, float& currentVelocity,
        float smoothTime, float deltaTime, float maxSpeed = 1000.0f);
    float ApproachRotationRate(float currentRate, float targetRate, float maxRate, float deltaTime) const;
    /// originからoffsetの向きへ球を飛ばし、物に当たらずに進める長さを返す
    float CastPropDistance(const FS::Vector3& origin, const FS::Vector3& offset) const;
    /// 寄せるときはすぐ、戻すときはゆっくり
    void UpdateCollisionPull(float& pull, float& velocity, float targetPull, float deltaTime);

private:
    FS::Engine* engine_ = nullptr;
    const FS::WorldTransform* target_ = nullptr;
    std::unique_ptr<FS::PropertyBinder> binder_;

    bool isAiming_ = false;

    // 普段のカメラ
    float normalDistance_ = 45.0f;
    FS::Vector3 normalLookAtOffset_ = { 0.0f, 1.5f, 0.0f };
    FS::Vector3 normalShoulderOffset_ = { -2.0f, 0.0f, 0.0f };
    float normalFov_ = 0.45f;
    float normalDeadzone_ = 0.18f;

    // エイム中のカメラ
    float aimDistance_ = 18.0f;
    FS::Vector3 aimLookAtOffset_ = { 0.0f, 1.4f, 0.0f };
    FS::Vector3 aimShoulderOffset_ = { 1.8f, 0.1f, 0.0f };
    float aimFov_ = 0.35f;
    float aimTransitionSmoothTime_ = 0.12f;
    float aimDeadzone_ = 0.08f;
    float aimRotateSpeedMultiplier_ = 0.6f;

    // エイムアシスト
    bool isAimAssistEnabled_ = true;
    bool isEnemyAtCenter_ = false;
    /// 敵に乗っている間の回す速さの倍率
    float aimAssistSlowdown_ = 0.5f;
    /// 掛けきるまでと外しきるまでの秒数
    float aimAssistEnterTime_ = 0.06f;
    float aimAssistExitTime_ = 0.15f;
    float aimAssistRatio_ = 0.0f;

    // 倒れたときのカメラ
    bool isDeathFocus_ = false;
    bool isLookInputEnabled_ = true;
    float deathDistance_ = 30.0f;
    FS::Vector3 deathLookAtOffset_ = { 0.0f, 0.5f, 0.0f };
    float deathPitch_ = 0.6f;
    float deathTransitionTime_ = 0.8f;
    float deathPitchVelocity_ = 0.0f;

    FS::Vector3 currentShoulderOffset_ = { 0.0f, 0.0f, 0.0f };
    FS::Vector3 shoulderOffsetVelocity_ = { 0.0f, 0.0f, 0.0f };

    FS::Vector3 currentLookAtOffset_ = { 0.0f, 1.5f, 0.0f };
    FS::Vector3 lookAtOffsetVelocity_ = { 0.0f, 0.0f, 0.0f };

    float currentFov_ = 0.45f;
    float fovVelocity_ = 0.0f;

    /// エイム中に被写界深度を消すための強さで、1で普段、0で無し
    float dofStrength_ = 1.0f;
    float dofStrengthVelocity_ = 0.0f;

    float currentYaw_ = 0.0f;
    /// 遊び始めとリスタートで使う、見下ろす角度
    static constexpr float kDefaultPitch = 0.3f;
    float currentPitch_ = kDefaultPitch;
    float distance_ = 45.0f;

    // 今の回転の速さと、距離を変える速さ
    float yawRate_ = 0.0f;
    float pitchRate_ = 0.0f;
    float distanceVelocity_ = 0.0f;

    float rotationAccelerationTime_ = 0.1f;
    float rotationDecelerationTime_ = 0.04f;
    float positionLerpSpeed_ = 8.0f;

    FS::Vector3 smoothedTargetPosition_;

    float minPitch_ = -0.8f;
    float maxPitch_ = 1.4f;
    float minDistance_ = 5.0f;
    float maxDistance_ = 100.0f;

    float rotateSpeedYaw_ = 2.0f;
    float rotateSpeedPitch_ = 2.0f;

    /// マウスを1ピクセル動かしたときに回す角度
    float mouseSensitivity_ = 0.0025f;
    float mouseAimSensitivityMultiplier_ = 0.6f;
    bool isMouseYInverted_ = false;

    FS::Terrain* terrain_ = nullptr;
    float minGroundOffset_ = 0.8f;
    float groundCheckRadius_ = 0.4f;

    // 岩や建物との当たり
    FS::CollisionManager* collisionManager_ = nullptr;
    bool isPropCollisionEnabled_ = true;
    float propCollisionRadius_ = 0.5f;
    float propCollisionMinDistance_ = 2.0f;
    float propCollisionReturnTime_ = 0.35f;
    /// 物に当たって縮めている長さ
    float shoulderPull_ = 0.0f;
    float shoulderPullVelocity_ = 0.0f;
    float distancePull_ = 0.0f;
    float distancePullVelocity_ = 0.0f;

    // 撃った反動で足している角度
    float recoilPitch_ = 0.0f;
    float recoilYaw_ = 0.0f;
    float recoilRecoverySpeed_ = 12.0f;
};
