#include "pch.h"
#include "Window.h"

#ifdef ENABLE_IMGUI
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hwnd, uint32_t message, WPARAM wParam, LPARAM lParam);
#endif

namespace FS
{

LRESULT CALLBACK Window::WindowProc(HWND hwnd, uint32_t message, WPARAM wParam, LPARAM lParam)
{
#ifdef ENABLE_IMGUI
    if (ImGui_ImplWin32_WndProcHandler(hwnd, message, wParam, lParam))
    {
        return true;
    }
#endif

    switch (message)
    {

    case WM_DESTROY:

        // メッセージループがWM_QUITを受け取って終了処理に進む
        PostQuitMessage(0);
        return 0;

    case WM_SYSCOMMAND:
        // Altだけを押して離すとメニューの操作に入り、ゲームが止まるので無視する
        if ((wParam & 0xFFF0) == SC_KEYMENU)
        {
            return 0;
        }
        break;
    }

    return DefWindowProc(hwnd, message, wParam, lParam);
}

void Window::Create(const std::wstring& windowTitle, bool isFullscreen)
{
    WNDCLASS wc = {};
    wc.lpfnWndProc = Window::WindowProc;
    wc.lpszClassName = L"FromSoheWareWindow";
    hInstance_ = GetModuleHandle(nullptr);
    wc.hInstance = hInstance_;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    // 初期化中に背景を黒にする
    wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));

    RegisterClass(&wc);

    DWORD style = WS_OVERLAPPEDWINDOW;
    RECT windowRect = { 0, 0, clientWidth_, clientHeight_ };

    if (isFullscreen)
    {
        // 排他のフルスクリーンではなく、枠なしのウィンドウでモニターを覆う
        MONITORINFO monitorInfo = { sizeof(MONITORINFO) };
        GetMonitorInfo(MonitorFromPoint({ 0, 0 }, MONITOR_DEFAULTTOPRIMARY), &monitorInfo);
        style = WS_POPUP;
        windowRect = monitorInfo.rcMonitor;
    }
    else
    {
        // 枠とタイトルバーの分を足して、中の大きさをclientWidth_とclientHeight_にする
        AdjustWindowRect(&windowRect, style, false);
    }

    hwnd_ = CreateWindow(
        wc.lpszClassName,
        windowTitle.c_str(),
        style,
        isFullscreen ? windowRect.left : CW_USEDEFAULT,
        isFullscreen ? windowRect.top : CW_USEDEFAULT,
        windowRect.right - windowRect.left,
        windowRect.bottom - windowRect.top,
        nullptr,
        nullptr,
        hInstance_,
        nullptr
    );

    ShowWindow(hwnd_, SW_SHOW);

    // スワップチェーンはこの大きさで作る
    RECT clientRect{};
    GetClientRect(hwnd_, &clientRect);
    clientWidth_ = clientRect.right - clientRect.left;
    clientHeight_ = clientRect.bottom - clientRect.top;
}

}
