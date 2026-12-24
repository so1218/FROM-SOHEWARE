#include "pch.h"
#include "Application.h"
#include "DebugGuiManager.h"
#include "Engine.h"
#include "BaseScene.h"
#include "TimeManager.h"
#include "ProjectConfig.h"
#include "Window.h"

namespace FS
{

Application::Application(const ProjectConfig& config)
    : engine_(std::make_unique<Engine>())
{
    engine_->Initialize(config);
    sceneManager_.Initialize(engine_.get());
}

Application::~Application()
{
    // シーンはエンジンを使うので、先に片付ける
    sceneManager_.Finalize();
    engine_->Finalize();
}

void Application::Run()
{
    MSG message{};
    // ウィンドウが閉じられるか、終了を要求されるまでのループ
    while (message.message != WM_QUIT && !engine_->IsQuitRequested())
    {
        // ウィンドウにメッセージが来ていたら最優先で処理する
        if (PeekMessage(&message, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&message);
            DispatchMessage(&message);
            continue;
        }

        // 最小化しているあいだは何も見えないので、描かずに待つ
        if (IsIconic(engine_->GetWindow()->GetHwnd()))
        {
            Sleep(16);
            continue;
        }

        engine_->BeginFrame();

        Update();

        // 調整用の画面はここでだけ切り替える
#ifdef ENABLE_IMGUI
        DebugGui();
#endif

        Draw();

        engine_->EndFrame();
    }
}

void Application::Update()
{
    if (!TimeManager::GetInstance().IsPaused())
    {
        sceneManager_.Update();
    }

    BaseScene* scene = sceneManager_.GetCurrentScene();
    if (!scene) return;

    engine_->SetSceneCamera(scene->GetActiveCamera());
}

void Application::DebugGui()
{
    // シーンの切り替えはメニューバーの「シーン」から行う
    DebugGuiManager* debugGuiManager = engine_->GetDebugGuiManager();
    const BaseScene* currentScene = sceneManager_.GetCurrentScene();
    debugGuiManager->SetSceneList(sceneManager_.GetSceneNames(), currentScene ? currentScene->GetSceneName() : "");
    if (std::optional<std::string> requestedSceneName = debugGuiManager->TakeSceneChangeRequest())
    {
        sceneManager_.RequestSceneChange(*requestedSceneName);
    }

    sceneManager_.DebugGui();
}

void Application::Draw()
{
    sceneManager_.Draw();
}

}
