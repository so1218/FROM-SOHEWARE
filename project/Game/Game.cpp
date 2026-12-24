#include "pch.h"
#include "Game.h"
#include "GameDefine.h"
#include "PlayScene.h"
#include "ProjectConfig.h"
#include "Inspector.h"

using namespace FS;

namespace
{

ProjectConfig MakeConfig()
{
    ProjectConfig config;
    config.windowTitle = L"LAST BLOOD: A War Alone";
    config.width = 1280;
    config.height = 720;
    config.targetFPS = 60;

    // 配布用のビルドだけ全画面
#ifndef ENABLE_DEV_TOOLS
    config.isFullscreen = true;
#endif

    return config;
}

}

Game::Game()
    : Application(MakeConfig())
{
    // エディターのアウトライナーに並べる種類の順番
    Inspector::DefineCategory(InspectorCategory::kEnvironment);
    Inspector::DefineCategory(InspectorCategory::kTimeAndWeather);
    Inspector::DefineCategory(InspectorCategory::kRendering);
    Inspector::DefineCategory(InspectorCategory::kCamera);
    Inspector::DefineCategory(GameInspectorCategory::kCharacter);
    Inspector::DefineCategory(GameInspectorCategory::kUI);
    Inspector::DefineCategory(GameInspectorCategory::kGame);

    GetSceneManager().RegisterScene<PlayScene>(SceneName::Play);
    GetSceneManager().SetInitialScene(SceneName::Play);
}
