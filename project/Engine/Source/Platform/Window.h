#pragma once

namespace FS
{

class Window
{
public:
    Window(int width, int height)
        : clientWidth_(width), clientHeight_(height) {}

	// ウィンドウプロシージャ
	static LRESULT CALLBACK WindowProc(HWND hwnd, uint32_t msg, WPARAM wParam, LPARAM lParam);

    // isFullscreen なら、メインモニター全体を覆う枠なしのウィンドウにする
    void Create(const std::wstring& windowTitle, bool isFullscreen);

    // ゲッター
    HINSTANCE GetHInstance() const { return hInstance_; }
    HWND GetHwnd() const { return hwnd_; }
    // 実際のクライアント領域の大きさ (フルスクリーンならモニターの大きさ)
    int GetClientWidth() const { return clientWidth_; }
    int GetClientHeight() const { return clientHeight_; }

private:
    HWND hwnd_ = nullptr;
    HINSTANCE hInstance_ = nullptr;

    int clientWidth_ = 0;
    int clientHeight_ = 0;
};

}

