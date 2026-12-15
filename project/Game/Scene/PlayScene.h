#pragma once
#include "BaseScene.h"
#include "FollowCamera.h"
#include "TitleCamera.h"
#include "PropertyBinder.h"

class Player;
class Tutorial;
class TitleMenu;
class GameUI;
class EnemyManager;
class PauseMenu;
class GameOverScreen;
class CoinManager;
class ResultScreen;
class ObjectiveBanner;
class EnvironmentPropManager;

/// タイトルから本番、リザルトまでの流れを進めるゲームのシーン
class PlayScene : public FS::BaseScene
{
public:
    PlayScene(FS::Engine* engine);

protected:
    void OnInitialize() override;
    void OnUpdate() override;
    void OnDebugGui() override;
    void OnFinalize() override;

private:
    enum class Phase
    {
        Title,
        /// タイトルからプレイヤーの後ろへカメラが移る間
        CameraMove,
        /// 時計を止めて操作を覚える間で、ダメージは受けない
        Tutorial,
        /// 本番の前に目的を見せている間
        Intro,
        /// 時計が進む本番
        Playing,
        GameOver,
        Result,
    };

    void EnterTitle();
    void StartPlaying();
    void ChangePhase(Phase phase);
    /// UIと操作と音とカメラを、今のフェーズとポーズに合わせる
    void ApplyPhaseSettings();
    /// 最初の状態に戻してタイトルへ
    void ReturnToTitle();
    /// プレイヤーと敵とお金と置き物と燃えた草を、最初の状態に戻す
    void ResetWorld();
    /// 倒れたあと、初期位置から遊び直す
    void RestartFromSpawn();
    /// ポーズメニューを開いたらゲームを止め、閉じたら動かす
    void UpdatePauseMenu();
    /// 遊んでいる間だけ、カーソルを隠して閉じ込める
    void UpdateCursorLock();
    /// 時計を最初の時刻と晴れに戻して止める
    void ResetGameClock();
    /// 目的を見せてから本番を始め、暗転しないときはstartDelay秒待ってから無線を入れる
    void BeginObjective(bool shouldFade, float startDelay);
    /// チュートリアルを終えていれば目的を見せ、まだならそのまま遊ばせる
    /// objectiveDelayはほかの画面の暗転が明けきるまでの時間
    void BeginPlayingOrObjective(float objectiveDelay);
    /// 倒れたらゲームオーバーにする
    void EnterGameOver();
    /// 敵に襲わせないフェーズか
    static bool IsEnemyFreePhase(Phase phase) { return phase == Phase::Result || phase == Phase::Intro; }
    /// プレイヤーを動かせるフェーズか
    static bool IsPlayablePhase(Phase phase) { return phase == Phase::Tutorial || phase == Phase::Playing; }
    /// 時計を進め、途中で雷雨にする
    void UpdateGameClock();
    /// 経過時間から、いまの時刻を求める
    float CalculateHour(float elapsedTime) const;
    float GetTotalPlayTime() const { return calmDuration_ + stormDuration_; }

    std::unique_ptr<FollowCamera> followCamera_;
    std::unique_ptr<TitleCamera> titleCamera_;
    Player* player_ = nullptr;
    Tutorial* tutorial_ = nullptr;
    TitleMenu* titleMenu_ = nullptr;
    GameUI* gameUI_ = nullptr;
    EnemyManager* enemyManager_ = nullptr;
    PauseMenu* pauseMenu_ = nullptr;
    GameOverScreen* gameOverScreen_ = nullptr;
    CoinManager* coinManager_ = nullptr;
    ResultScreen* resultScreen_ = nullptr;
    ObjectiveBanner* objectiveBanner_ = nullptr;
    EnvironmentPropManager* environmentPropManager_ = nullptr;
    std::unique_ptr<FS::PropertyBinder> flowBinder_;

    Phase phase_ = Phase::Title;

    bool isPaused_ = false;
    /// エディターを出している間に、シーンのウィンドウを押してマウスで遊び始めたか
    bool isEditorMouseCaptured_ = false;
    bool wasGuiVisible_ = false;
    float timeScaleBeforePause_ = 1.0f;

    // ゲームの時計
    float playTimer_ = 0.0f;
    bool isStormRequested_ = false;
    bool wasIgnoredByEnemies_ = false;
    float tutorialEndTimer_ = 0.0f;

    /// チュートリアルを終えてから暗転し始めるまで
    float tutorialEndDelay_ = 2.0f;

    float startHour_ = 17.0f;
    float stormHour_ = 19.0f;
    float endHour_ = 20.0f;
    /// 晴れの間の長さ
    float calmDuration_ = 120.0f;
    /// 雷雨の間の長さ 
    float stormDuration_ = 60.0f;
    /// 雷雨の時刻ちょうどに降り終わっているよう、何秒前から天候を変え始めるか
    float stormLeadTime_ = 10.0f;

    /// 本番の間だけ、環境のBGMの上に戦闘のBGMを重ねる
    void UpdateCombatBgm();
    void StopCombatBgm();
    int combatBgmHandle_ = -1;
    std::string combatBgmSoundName_ = "combatBGM";
    float combatBgmVolume_ = 0.2f;

    /// 終わりの時刻が近づくと、救助のヘリの音が遠くから大きくなってくる
    void UpdateHelicopterSound();
    void StopHelicopterSound();
    int helicopterHandle_ = -1;
    std::string helicopterSoundName_ = "helicopter";
    float helicopterLeadTime_ = 10.0f;
    float helicopterVolume_ = 0.8f;
    bool isHelicopterLoop_ = true;
};
