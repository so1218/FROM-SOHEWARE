#include "pch.h"
#include "SceneManager.h"
#include "Engine.h"
#include "BaseScene.h"
#include "Fade.h"
#include "DevError.h"
#include "ImGuiManager.h"
#include "AudioPlayer.h"
#include "Logger.h"

namespace FS
{

SceneManager::SceneManager() = default;

SceneManager::~SceneManager()
{
    Finalize();
}

void SceneManager::Initialize(Engine* engine)
{
    engine_ = engine;
    fade_ = std::make_unique<Fade>(engine_);
    fade_->Initialize();
}

void SceneManager::Finalize()
{
    if (currentScene_)
    {
        currentScene_->Finalize();
    }
    currentScene_.reset();
    retiredScene_.reset();
    sceneFactories_.clear();
    fade_.reset();
}

void SceneManager::Update()
{
    // 前のフレームの描画は GPU が終えているので、前のシーンをここで捨てる
    retiredScene_.reset();

    if (currentScene_)
    {
        currentScene_->Update();
    }

    switch (transition_)
    {
    case Transition::None:
        if (nextSceneName_)
        {
            fade_->Start(Fade::Status::FadeOut);
            transition_ = Transition::FadeOut;
        }
        break;

    case Transition::FadeOut:
        fade_->Update();
        if (fade_->IsFinished())
        {
            // 暗くなりきってから作り直すので、作り直す瞬間は見えない
            ChangeScene(*nextSceneName_);
            nextSceneName_.reset();
            fade_->Start(Fade::Status::FadeIn);
            transition_ = Transition::FadeIn;
        }
        break;

    case Transition::FadeIn:
        fade_->Update();
        if (fade_->IsFinished())
        {
            fade_->Stop();
            transition_ = Transition::None;
        }
        break;
    }
}

void SceneManager::Draw()
{
    if (currentScene_)
    {
        currentScene_->Draw();
    }
    if (transition_ != Transition::None)
    {
        fade_->Draw();
    }
}

void SceneManager::DebugGui()
{
    if (!ImGuiManager::IsGuiVisible()) return;

    if (currentScene_)
    {
        currentScene_->DebugGui();
    }
    fade_->DebugGui();
}

void SceneManager::RegisterScene(const std::string& sceneName, std::function<std::unique_ptr<BaseScene>()> factory)
{
    if (sceneFactories_.contains(sceneName))
    {
        DevError::Report(std::format("シーン \"{}\" が二重に登録されているので、2 つ目は登録しなかった\nRegisterScene を呼んでいる所を 1 つにする", sceneName));
        return;
    }
    sceneOrder_.push_back(sceneName);
    sceneFactories_[sceneName] = std::move(factory);
}

void SceneManager::SetInitialScene(const std::string& sceneName)
{
    if (!sceneFactories_.contains(sceneName))
    {
        DevError::Report(std::format("最初のシーン \"{}\" が登録されていない\nRegisterScene で登録しているか確認する", sceneName));
        return;
    }
    ChangeScene(sceneName);
    fade_->Start(Fade::Status::FadeIn);
    transition_ = Transition::FadeIn;
}

void SceneManager::RequestSceneChange(const std::string& sceneName)
{
    if (!sceneFactories_.contains(sceneName))
    {
        DevError::Report(std::format("シーン \"{}\" が登録されていないので、切り替えなかった\nRegisterScene で登録しているか確認する", sceneName));
        return;
    }
    nextSceneName_ = sceneName;
}

void SceneManager::RequestSceneReload()
{
    if (currentScene_)
    {
        nextSceneName_ = currentScene_->GetSceneName();
    }
}

void SceneManager::ChangeScene(const std::string& sceneName)
{
    auto factory = sceneFactories_.find(sceneName);
    if (factory == sceneFactories_.end())
    {
        return;
    }

    LOG_INFO("シーンを切り替える: {}", sceneName);
    [[maybe_unused]] const auto startTime = std::chrono::steady_clock::now();

    // 古いシーンの終わりの処理は、新しいシーンを作る前に済ませる
    if (currentScene_)
    {
        currentScene_->Finalize();
        retiredScene_ = std::move(currentScene_);
    }
    engine_->GetParticleSystem()->Clear();
    AudioPlayer::GetInstance().InvalidateListener();

    currentScene_ = factory->second();
    if (currentScene_->GetSceneName() != sceneName)
    {
        DevError::Report(std::format("\"{}\" で登録したシーンが、\"{}\" という名前で作られた\nRegisterScene の名前とシーンの名前をそろえる",
            sceneName, currentScene_->GetSceneName()));
    }
    currentScene_->SetSceneManager(this);
    currentScene_->Initialize();
    LOG_INFO("シーン \"{}\" を始めた: {:.2f} 秒", sceneName, SecondsSince(startTime));
}

}
