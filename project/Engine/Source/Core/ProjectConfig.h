#pragma once

namespace FS
{

/// ゲーム側で決める、ウィンドウとFPSの設定
struct ProjectConfig
{
    std::wstring windowTitle = L"FromSoheWare";
    /// 窓で起動するときの大きさで、Windowsの拡大率が125%なら1.25倍になる
    int32_t width = 1280;
    int32_t height = 720;
    /// trueなら枠なしのフルスクリーンにし、大きさはモニターの解像度に合わせる
    bool isFullscreen = false;
    /// 0以下ならモニターのリフレッシュレートで回す
    int32_t targetFPS = 60;
};

}
