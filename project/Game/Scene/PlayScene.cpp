#include "pch.h"
#include "PlayScene.h"
#include "EditorGui.h"
#include "GameDefine.h"
#include "Inspector.h"
#include "ImGuiManager.h"
#include "TimeManager.h"
#include "Input.h"
#include "GrassField.h"
#include "GrassFireEffects.h"
#include "FireflyField.h"
#include "DistantMountains.h"
#include "SceneManager.h"
#include "AudioPlayer.h"
#include "CoinManager.h"
#include "EnemyManager.h"
#include "EnvironmentPropManager.h"
#include "WeatherEffectManager.h"
#include "FoliageField.h"
#include "GameUI.h"
#include "Ground.h"
#include "Environment.h"
#include "TreeField.h"
#include "Player.h"
#include "Tutorial.h"
#include "TitleMenu.h"
#include "PauseMenuHint.h"
#include "PauseMenu.h"
#include "GameOverScreen.h"
#include "ResultScreen.h"
#include "ObjectiveBanner.h"
#include "EnvironmentManager.h"
#include "PostEffectManager.h"
#include "RendererManager.h"
#include "StageCatalog.h"
#include "GameRecords.h"
#include "GameInput.h"
#include "DebugCamera.h"

using namespace FS;

PlayScene::PlayScene(Engine* engine)
    : BaseScene(engine, SceneName::Play, StageCatalog::GetSelectedStage().GetGroupName("PlayScene"))
{
    // フィールドと時間と天気と空、ライトとポストエフェクトは、選んでいるステージの設定を使う
    const StageDefinition& stage = StageCatalog::GetSelectedStage();

    objectManager_.Create<Environment>(engine_, stage.GetGroupName("Environment"), stage.GetGroupName("Skydome"));
    auto ground = objectManager_.Create<Ground>(engine_, stage.GetGroupName("Ground"));
    Terrain* terrain = ground->GetTerrain();
    objectManager_.Create<DistantMountains>(engine_, terrain, stage.GetGroupName("DistantMountains"));
    auto grassField = objectManager_.Create<GrassField>(engine_, terrain, stage.GetGroupName("GrassField"));
    objectManager_.Create<GrassFireEffects>(engine_, terrain);
    auto treeField = objectManager_.Create<TreeField>(engine_, terrain, stage.GetGroupName("TreeField"));

    auto player = objectManager_.Create<Player>(engine_, camera_.get(), terrain, treeField);
    player_ = player;
    player->SetGrassField(grassField);
    objectManager_.Create<FireflyField>(engine_, terrain, &player->GetTransform(), stage.GetGroupName("FireflyField"));
    followCamera_ = std::make_unique<FollowCamera>(engine_, &player->GetTransform(), terrain);
    followCamera_->SetCollisionManager(objectManager_.GetCollisionManager());
    player->SetFollowCamera(followCamera_.get());
    titleCamera_ = std::make_unique<TitleCamera>(engine_, followCamera_.get(), stage.GetGroupName("TitleCamera"));

    WeatherEffectManager* weatherEffect = objectManager_.Create<WeatherEffectManager>(engine_, camera_.get(), cameraManager_.get(), player, terrain);
    coinManager_ = objectManager_.Create<CoinManager>(engine_, player, terrain);
    enemyManager_ = objectManager_.Create<EnemyManager>(engine_, "GameEnemy", terrain, treeField, coinManager_);
    environmentPropManager_ = objectManager_.Create<EnvironmentPropManager>(engine_, stage.GetGroupName("EnvironmentProps"));
    objectManager_.Create<FoliageField>(engine_, terrain, stage.GetGroupName("FoliageField"));
    gameUI_ = objectManager_.Create<GameUI>(engine_);
    gameUI_->SetWeatherEffect(weatherEffect);
    tutorial_ = objectManager_.Create<Tutorial>(engine_, player);
    tutorial_->SetEnemyManager(enemyManager_);
    titleMenu_ = objectManager_.Create<TitleMenu>(engine_);
    objectManager_.Create<PauseMenuHint>(engine_);
    pauseMenu_ = objectManager_.Create<PauseMenu>(engine_);
    gameOverScreen_ = objectManager_.Create<GameOverScreen>(engine_);
    resultScreen_ = objectManager_.Create<ResultScreen>(engine_);
    objectiveBanner_ = objectManager_.Create<ObjectiveBanner>(engine_);

    flowBinder_ = std::make_unique<PropertyBinder>(engine_, "GameFlow");
}

void PlayScene::OnInitialize()
{
    flowBinder_->Bind("StartHour", &startHour_, 17.0f, 0.1f, 0.0f, 24.0f);
    flowBinder_->Bind("StormHour", &stormHour_, 19.0f, 0.1f, 0.0f, 24.0f);
    flowBinder_->Bind("EndHour", &endHour_, 20.0f, 0.1f, 0.0f, 24.0f);
    flowBinder_->Bind("CalmDuration", &calmDuration_, 120.0f, 1.0f, 1.0f, 3600.0f);
    flowBinder_->Bind("StormDuration", &stormDuration_, 60.0f, 1.0f, 1.0f, 3600.0f);
    flowBinder_->Bind("StormLeadTime", &stormLeadTime_, 10.0f, 0.1f, 0.0f, 60.0f);
    flowBinder_->Bind("TutorialEndDelay", &tutorialEndDelay_, 2.0f, 0.1f, 0.0f, 10.0f);
    flowBinder_->BindString("CombatBgmSound", combatBgmSoundName_, [this](const std::string& name)
        {
            // 曲を変えたら鳴らし直す
            combatBgmSoundName_ = name;
            StopCombatBgm();
            UpdateCombatBgm();
        });
    flowBinder_->Bind("CombatBgmVolume", &combatBgmVolume_, 0.2f, 0.01f, 0.0f, 1.0f, [this]()
        {
            if (combatBgmHandle_ >= 0)
            {
                AudioPlayer::GetInstance().SetVolume(combatBgmHandle_, combatBgmVolume_);
            }
        });
    flowBinder_->BindString("HelicopterSound", helicopterSoundName_, [this](const std::string& name) { helicopterSoundName_ = name; });
    flowBinder_->Bind("HelicopterLeadTime", &helicopterLeadTime_, 10.0f, 0.1f, 0.0f, 120.0f);
    flowBinder_->Bind("HelicopterVolume", &helicopterVolume_, 0.8f, 0.01f, 0.0f, 2.0f);
    flowBinder_->Bind("HelicopterLoop", &isHelicopterLoop_, true);

    followCamera_->Initialize();
    titleCamera_->Initialize();
    EnterTitle();

    // タイトルでステージを切り替えて作り直したときは、タイトルの黒い画面を省く
    if (StageCatalog::TakeJustSwitched())
    {
        titleMenu_->SkipFadeIn();
    }
}

void PlayScene::OnUpdate()
{
    UpdatePauseMenu();
    UpdateCursorLock();

    switch (phase_)
    {
    case Phase::Title:
        // ステージを切り替えたら、そのステージの設定でシーンを作り直す
        if (titleMenu_->TakeStageChangeRequest())
        {
            sceneManager_->RequestSceneReload();
            break;
        }
        if (titleMenu_->HasStarted())
        {
            titleCamera_->StartTransition(camera_.get());
            ChangePhase(Phase::CameraMove);
        }
        break;

    case Phase::CameraMove:
        if (titleCamera_->IsTransitionFinished())
        {
            StartPlaying();
        }
        break;

    case Phase::Tutorial:
        if (player_->IsDefeated())
        {
            EnterGameOver();
            break;
        }

        // 終えたら少し待って本番の準備に移る
        if (tutorial_->IsCompleted())
        {
            // 長押しで飛ばしたときは、待たずにすぐ暗転する
            tutorialEndTimer_ += TimeManager::GetInstance().GetDeltaTime();
            if (tutorialEndTimer_ >= tutorialEndDelay_ || tutorial_->IsSkipped())
            {
                BeginObjective(true, 0.0f);
            }
        }
        break;

    case Phase::Playing:
        if (player_->IsDefeated())
        {
            EnterGameOver();
            break;
        }

        UpdateGameClock();
        if (playTimer_ >= GetTotalPlayTime())
        {
            // 生き延びたときだけ、ステージの最高記録を更新する
            GameRecords::SubmitMoney(StageCatalog::GetSelectedStage().settingsName, player_->GetMoney());
            resultScreen_->Begin(player_->GetMoney());
            ChangePhase(Phase::Result);
        }
        break;

    case Phase::GameOver:
        if (gameOverScreen_->TakeRestartRequest())
        {
            RestartFromSpawn();
            BeginPlayingOrObjective(gameOverScreen_->GetFadeRemainingTime());
        }
        break;

    case Phase::Intro:
        // 真っ暗な間に、敵とお金と燃えた草ごと最初の状態に戻す
        if (objectiveBanner_->TakeResetRequest())
        {
            RestartFromSpawn();
        }
        if (objectiveBanner_->TakeFinished())
        {
            ChangePhase(Phase::Playing);
            gameUI_->PlayMissionStart();
        }
        break;

    case Phase::Result:
        if (std::optional<ResultScreen::Choice> choice = resultScreen_->TakeRequest())
        {
            if (*choice == ResultScreen::Choice::Retry)
            {
                RestartFromSpawn();
                BeginPlayingOrObjective(resultScreen_->GetFadeRemainingTime());
            }
            else
            {
                ReturnToTitle();
            }
        }
        break;
    }

    // 暗転中に決めても作り直しで消えるので、切り替えが終わるまでタイトルの決定と選び直しを受け付けない
    titleMenu_->SetInputEnabled(!isPaused_ && !sceneManager_->IsTransitioning());
}

void PlayScene::EnterGameOver()
{
    StopHelicopterSound();
    gameOverScreen_->Begin();
    followCamera_->SetDeathFocus(true);
    ChangePhase(Phase::GameOver);
}

void PlayScene::ResetGameClock()
{
    playTimer_ = 0.0f;
    isStormRequested_ = false;
    tutorialEndTimer_ = 0.0f;
    StopHelicopterSound();
    // リザルトで消していた間に鳴った雷などを、戻ったときに聞かせない
    AudioPlayer::GetInstance().StopWorldOneShotSounds();

    EnvironmentManager* environment = &EnvironmentManager::GetInstance();
    environment->SetTimeFlowEnabled(false);
    environment->SetTimeOfDay(startHour_);
    environment->SetWeatherImmediately(WeatherState::Sunny);
}

void PlayScene::BeginObjective(bool shouldFade, float startDelay)
{
    objectiveBanner_->Begin(shouldFade, static_cast<int>(endHour_), GetTotalPlayTime(), startDelay);
    gameUI_->SetObjective(static_cast<int>(startHour_), static_cast<int>(stormHour_), static_cast<int>(endHour_));
    ChangePhase(Phase::Intro);
}

void PlayScene::BeginPlayingOrObjective(float objectiveDelay)
{
    if (tutorial_->IsCompleted())
    {
        BeginObjective(false, objectiveDelay);
    }
    else
    {
        ChangePhase(Phase::Tutorial);
    }
}

void PlayScene::UpdateGameClock()
{
    // ポーズ中は時間の速さが0なので、時計も止まる
    playTimer_ += TimeManager::GetInstance().GetDeltaTime();

    EnvironmentManager* environment = &EnvironmentManager::GetInstance();
    environment->SetTimeOfDay(CalculateHour(playTimer_));

    if (!isStormRequested_ && playTimer_ >= calmDuration_ - stormLeadTime_)
    {
        environment->RequestWeatherChange(WeatherState::Thunderstorm);
        isStormRequested_ = true;
    }

    UpdateHelicopterSound();
}

void PlayScene::UpdateHelicopterSound()
{
    const float remainingTime = GetTotalPlayTime() - playTimer_;
    if (remainingTime > helicopterLeadTime_)
    {
        return;
    }

    AudioPlayer& audio = AudioPlayer::GetInstance();
    if (helicopterHandle_ < 0)
    {
        if (!audio.HasSound(helicopterSoundName_))
        {
            return;
        }
        // リザルトで周りの音を消しても、迎えに来たヘリの音は残す
        helicopterHandle_ = isHelicopterLoop_
            ? audio.PlayUILoop(helicopterSoundName_, 0.0f)
            : audio.PlayUI(helicopterSoundName_, 0.0f);
    }

    // 終わりの時刻に向けて、遠くから近づくように大きくする
    const float approach = std::clamp(1.0f - remainingTime / std::max(helicopterLeadTime_, 0.001f), 0.0f, 1.0f);
    audio.SetVolume(helicopterHandle_, helicopterVolume_ * approach * approach * (3.0f - 2.0f * approach));
}

void PlayScene::UpdateCombatBgm()
{
    const bool shouldPlay = phase_ == Phase::Playing;
    if (!shouldPlay)
    {
        StopCombatBgm();
        return;
    }
    AudioPlayer& audio = AudioPlayer::GetInstance();
    // 曲のファイルがないうちは鳴らさない
    if (combatBgmHandle_ < 0 && audio.HasSound(combatBgmSoundName_))
    {
        combatBgmHandle_ = audio.PlayLoop(combatBgmSoundName_, combatBgmVolume_);
    }
}

void PlayScene::StopCombatBgm()
{
    if (combatBgmHandle_ >= 0)
    {
        AudioPlayer::GetInstance().Stop(combatBgmHandle_);
        combatBgmHandle_ = -1;
    }
}

void PlayScene::StopHelicopterSound()
{
    if (helicopterHandle_ >= 0)
    {
        AudioPlayer::GetInstance().Stop(helicopterHandle_);
        helicopterHandle_ = -1;
    }
}

float PlayScene::CalculateHour(float elapsedTime) const
{
    if (elapsedTime < calmDuration_)
    {
        return startHour_ + (stormHour_ - startHour_) * (elapsedTime / calmDuration_);
    }
    const float stormRatio = std::min((elapsedTime - calmDuration_) / stormDuration_, 1.0f);
    return stormHour_ + (endHour_ - stormHour_) * stormRatio;
}

void PlayScene::UpdatePauseMenu()
{
    // 倒れている間は時間の流れを演出で変えているので、ポーズさせない
    pauseMenu_->SetCanOpen((phase_ == Phase::Title || IsPlayablePhase(phase_)) && !sceneManager_->IsTransitioning());
    pauseMenu_->SetCanReturnToTitle(IsPlayablePhase(phase_));

    if (std::optional<PauseMenu::Item> item = pauseMenu_->TakeSelectedItem())
    {
        switch (*item)
        {
        case PauseMenu::Item::Resume:
            break;
        case PauseMenu::Item::ToggleEditor:
            ImGuiManager::ToggleGui();
            break;
        case PauseMenu::Item::ReturnToTitle:
            ReturnToTitle();
            break;
        case PauseMenu::Item::QuitGame:
            engine_->RequestQuit();
            break;
        }
    }

    const bool isMenuOpen = pauseMenu_->IsOpen();
    if (isMenuOpen == isPaused_)
    {
        return;
    }
    isPaused_ = isMenuOpen;

    TimeManager* timeManager = &TimeManager::GetInstance();
    if (isPaused_)
    {
        timeScaleBeforePause_ = timeManager->GetTimeScale();
        timeManager->SetTimeScale(0.0f);
    }
    else
    {
        timeManager->SetTimeScale(timeScaleBeforePause_);
    }
    ApplyPhaseSettings();
}

void PlayScene::UpdateCursorLock()
{
    // ポーズ中はメニューを押せるようにカーソルを返す
    const bool isInGame = (IsPlayablePhase(phase_) || phase_ == Phase::Intro) && !isPaused_;
    const bool isGuiVisible = ImGuiManager::IsGuiVisible();

    // デバッグカメラで見ている間はGizmoや選択にマウスを使うので、ゲームには渡さない
    const DebugCamera* debugCamera = engine_->GetDebugCamera();
    const bool isDebugCameraEnabled = debugCamera && debugCamera->IsEnabled();

    // エディターを出している間は、シーンのウィンドウを左クリックするとマウスで遊べる
    if (!isInGame || isGuiVisible != wasGuiVisible_ || isDebugCameraEnabled)
    {
        isEditorMouseCaptured_ = false;
    }
    else if (isGuiVisible && ImGuiManager::IsSceneHovered() && Input::GetInstance().IsMouseButtonTriggered(Input::MouseButton::Left))
    {
        isEditorMouseCaptured_ = true;
    }
    wasGuiVisible_ = isGuiVisible;

    GameInput::SetCursorLocked(isInGame && (!isGuiVisible || isEditorMouseCaptured_));
    // エディターを出している間は、ほかのウィンドウを押さないようシーンのウィンドウの中に閉じ込める
    if (isGuiVisible)
    {
        GameInput::SetCursorLockArea(ImGuiManager::GetSceneViewportMin(), ImGuiManager::GetSceneViewportSize());
    }
    else
    {
        GameInput::SetCursorLockArea({ 0.0f, 0.0f }, { 0.0f, 0.0f });
    }
}

void PlayScene::ChangePhase(Phase phase)
{
    // 目的を見せている間とリザルトの間は敵に襲わせない
    if (IsEnemyFreePhase(phase) && !IsEnemyFreePhase(phase_))
    {
        wasIgnoredByEnemies_ = player_->IsIgnoredByEnemies();
        player_->SetIgnoredByEnemies(true);
    }
    else if (!IsEnemyFreePhase(phase) && IsEnemyFreePhase(phase_))
    {
        player_->SetIgnoredByEnemies(wasIgnoredByEnemies_);
    }

    phase_ = phase;
    ApplyPhaseSettings();
}

void PlayScene::ApplyPhaseSettings()
{
    const bool isPlaying = IsPlayablePhase(phase_);

    gameUI_->SetGameplayVisible(isPlaying);
    player_->SetControllable(isPlaying && !isPaused_);
    // ポーズ中と倒れたあとは、周りの音を隠れているときと同じに小さくこもらせる
    player_->SetWorldSoundMuffled(isPaused_ || phase_ == Phase::GameOver);
    // リザルトでは周りの音を消して、クリアの音と隊長の無線とヘリの音だけを聞かせる
    player_->SetWorldSoundSilenced(phase_ == Phase::Result);
    player_->SetDamageEnabled(phase_ != Phase::Tutorial);
    // 本番の間だけ、左上に目的と制限時間を出す
    gameUI_->SetObjectiveVisible(phase_ == Phase::Playing);
    // 戦闘のBGMは本番の間だけ
    UpdateCombatBgm();
    // 目的の無線を聞いている間は、了解を押すまでカメラも回せない
    followCamera_->SetLookInputEnabled(phase_ != Phase::Intro);

    if (isPaused_)
    {
        // ポーズ中はカメラを止める
        cameraManager_->ChangeController(nullptr);
    }
    else if (isPlaying || phase_ == Phase::GameOver || phase_ == Phase::Result || phase_ == Phase::Intro)
    {
        cameraManager_->ChangeController(followCamera_.get());
    }
    else
    {
        // タイトル中と、タイトルからプレイヤーの後ろへ移る間
        cameraManager_->ChangeController(titleCamera_.get());
    }
}

void PlayScene::StartPlaying()
{
    tutorial_->Begin();
    BeginPlayingOrObjective(0.0f);
}

void PlayScene::EnterTitle()
{
    titleCamera_->CancelTransition();
    titleMenu_->Restart();
    // タイトルでは時刻を止めて、遊び始めの時刻と晴れにしておく
    ResetGameClock();
    ChangePhase(Phase::Title);
}

void PlayScene::ResetWorld()
{
    player_->ResetToSpawn();
    enemyManager_->ResetEnemies();
    coinManager_->Clear();
    environmentPropManager_->ResetProps();
    // 次に遊ぶときは、燃える前の草原から始める
    engine_->GetRendererManager()->ResetGrassFire();
}

void PlayScene::RestartFromSpawn()
{
    ResetWorld();
    // 倒れた場所からカメラが追いかけてこないよう、すぐ後ろに置き直す
    followCamera_->SetDeathFocus(false);
    followCamera_->PlaceBehindTarget();
    followCamera_->Reset(camera_.get());
    // 遊び直すときは時計も最初から
    ResetGameClock();
}

void PlayScene::ReturnToTitle()
{
    gameOverScreen_->Cancel();
    resultScreen_->Cancel();
    objectiveBanner_->Cancel();
    followCamera_->SetDeathFocus(false);
    ResetWorld();
    tutorial_->Stop();
    EnterTitle();
}

void PlayScene::OnDebugGui()
{
    followCamera_->DrawInspector();
    titleCamera_->DrawInspector();

    if (!Inspector::Begin(GameInspectorCategory::kGame, "ゲームの流れ", flowBinder_.get()))
    {
        return;
    }

    if (phase_ == Phase::Playing)
    {
        ImGui::Text("経過: %.1f / %.1f 秒 (%.2f 時)", playTimer_, GetTotalPlayTime(), CalculateHour(playTimer_));
    }
    else
    {
        ImGui::TextUnformatted("経過: 止まっている (本番の間だけ進む)");
    }

    if (EditorGui::Section("時間と天気", ImGuiTreeNodeFlags_DefaultOpen))
    {
        flowBinder_->Draw("StartHour", "始まりの時刻");
        flowBinder_->Draw("StormHour", "雷雨になる時刻");
        flowBinder_->Draw("EndHour", "終わりの時刻");
        flowBinder_->Draw("CalmDuration", "晴れの間の長さ (秒)");
        flowBinder_->Draw("StormDuration", "雷雨の間の長さ (秒)");
        flowBinder_->Draw("StormLeadTime", "雷雨に変え始める早さ (秒前)");
        flowBinder_->Draw("TutorialEndDelay", "チュートリアルを終えてから暗転するまで (秒)");
    }

    if (EditorGui::Section("音"))
    {
        flowBinder_->Draw("CombatBgmSound", "本番の BGM");
        flowBinder_->Draw("CombatBgmVolume", "本番の BGM の大きさ");
        flowBinder_->Draw("HelicopterSound", "救助のヘリの音");
        flowBinder_->Draw("HelicopterLeadTime", "ヘリの音を鳴らし始める時間 (終わりの何秒前か)");
        flowBinder_->Draw("HelicopterVolume", "ヘリの音の大きさ");
        flowBinder_->Draw("HelicopterLoop", "ヘリの音を繰り返す");
    }

    if (!Inspector::IsFiltering() && EditorGui::Section("確かめるための操作", ImGuiTreeNodeFlags_DefaultOpen))
    {
        if (!IsPlayablePhase(phase_) && ImGui::Button("タイトルを飛ばす"))
        {
            titleMenu_->Skip();
            StartPlaying();
        }
        if (IsPlayablePhase(phase_) && ImGui::Button("タイトルに戻る"))
        {
            ReturnToTitle();
        }
        if (phase_ == Phase::Playing)
        {
            ImGui::SameLine();
            if (ImGui::Button("雷雨の直前へ"))
            {
                playTimer_ = std::max(playTimer_, calmDuration_ - stormLeadTime_ - 1.0f);
            }
            ImGui::SameLine();
            if (ImGui::Button("終わりの直前へ"))
            {
                playTimer_ = std::max(playTimer_, GetTotalPlayTime() - 3.0f);
            }
        }
    }

    Inspector::End();
}

void PlayScene::OnFinalize()
{
    // ポーズ中にシーンを切り替えても時間が止まったままにならないように
    if (isPaused_)
    {
        TimeManager::GetInstance().SetTimeScale(timeScaleBeforePause_);
        isPaused_ = false;
    }

    // 倒れた直後のスローを次のシーンに残さない
    gameOverScreen_->Cancel();

    // 時刻の自動の進みを止めたままにしない
    EnvironmentManager::GetInstance().SetTimeFlowEnabled(true);

    // 隠れているときのビネットと周りの音は毎フレーム渡す値なので、次のシーンに残さない
    engine_->GetPostEffectManager()->SetOverlayVignette(0.0f, { 0.0f, 0.0f, 0.0f });
    AudioPlayer::GetInstance().SetWorldVolume(1.0f);
    AudioPlayer::GetInstance().SetWorldMuffle(0.0f);

    // 戦闘のBGMとヘリの音を次のシーンに残さない
    StopCombatBgm();
    StopHelicopterSound();

    // カーソルを隠したまま次のシーンへ行かない
    GameInput::SetCursorLocked(false);
}
