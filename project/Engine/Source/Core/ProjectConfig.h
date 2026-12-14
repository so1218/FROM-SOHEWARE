#pragma once

namespace FS
{

/// ゲーム側で決める、ウィンドウと FPS の設定
struct ProjectConfig
{
    std::wstring windowTitle = L"FromSoheWare";
    /// 窓で起動するときの大きさで、Windows の拡大率が 125% なら 1.25 倍になる
    int32_t width = 1280;
    int32_t height = 720;
    /// true なら枠なしのフルスクリーンにし、大きさはモニターの解像度に合わせる
    bool isFullscreen = false;
    /// 0 以下ならモニターのリフレッシュレートで回す
    int32_t targetFPS = 60;
};

}