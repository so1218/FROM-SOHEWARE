#pragma once

namespace FS
{

/// ゲームを出すWin32のウィンドウを作る
class Window
{
public:
    Window(int width, int height)
        : clientWidth_(width), clientHeight_(height) {}

    static LRESULT CALLBACK WindowProc(HWND hwnd, uint32_t message, WPARAM wParam, LPARAM lParam);

    /// isFullscreenなら、メインモニター全体を覆う枠なしのウィンドウにする
    void Create(const std::wstring& windowTitle, bool isFullscreen);

    HINSTANCE GetHInstance() const { return hInstance_; }
    HWND GetHwnd() const { return hwnd_; }
    /// Createのあとの実際のクライアント領域の大きさで、フルスクリーンならモニターの大きさ
    int GetClientWidth() const { return clientWidth_; }
    int GetClientHeight() const { return clientHeight_; }

private:
    HWND hwnd_ = nullptr;
    HINSTANCE hInstance_ = nullptr;

    int clientWidth_ = 0;
    int clientHeight_ = 0;
};

}
