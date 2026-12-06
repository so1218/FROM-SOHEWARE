#include "pch.h"
#include "Game.h"
#include "GameDefine.h"
#include "PlayScene.h"
#include "ProjectConfig.h"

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

    // 配布用のビルドだけ全画面にする
#ifndef ENABLE_DEV_TOOLS
    config.isFullscreen = true;
#endif

    return config;
}

}

Game::Game()
    : Application(MakeConfig())
{
    GetSceneManager().RegisterScene<PlayScene>(SceneName::Play);
    GetSceneManager().SetInitialScene(SceneName::Play);
}
