#pragma once
#include "Vector2.h"

namespace FS
{

/// キーボードとマウスをDirectInputで、パッドをXInputで読む
class Input
{
public:
    static Input& GetInstance();

    Input(const Input&) = delete;
    Input& operator=(const Input&) = delete;

    enum class MouseButton
    {
        Left,
        Right,
        Middle,
    };

    /// Xboxコントローラーのボタン
    enum class PadButton : uint32_t
    {
        Up = XINPUT_GAMEPAD_DPAD_UP,
        Down = XINPUT_GAMEPAD_DPAD_DOWN,
        Left = XINPUT_GAMEPAD_DPAD_LEFT,
        Right = XINPUT_GAMEPAD_DPAD_RIGHT,
        Menu = XINPUT_GAMEPAD_START,
        View = XINPUT_GAMEPAD_BACK,
        L3 = XINPUT_GAMEPAD_LEFT_THUMB,
        R3 = XINPUT_GAMEPAD_RIGHT_THUMB,
        LB = XINPUT_GAMEPAD_LEFT_SHOULDER,
        RB = XINPUT_GAMEPAD_RIGHT_SHOULDER,
        A = XINPUT_GAMEPAD_A,
        B = XINPUT_GAMEPAD_B,
        X = XINPUT_GAMEPAD_X,
        Y = XINPUT_GAMEPAD_Y,
        // トリガーはXInputのボタンに無いので、ボタンが使っていないビットを当てる
        LT = 0x10000,
        RT = 0x20000,
    };

    enum class Stick
    {
        Left,
        Right,
    };

    /// 最後に操作された機器
    enum class Device
    {
        KeyboardMouse,
        Pad,
    };

    void Initialize(HINSTANCE hInstance, HWND hwnd);
    void Update();
    void Finalize();

    // キーボード
    // keyはVK_ではなく、DIK_SPACEなどのDirectInputの定数
    bool IsKeyPressed(BYTE key) const;
    bool IsKeyTriggered(BYTE key) const;
    bool IsKeyReleased(BYTE key) const;

    // マウス
    bool IsMouseButtonPressed(MouseButton button) const;
    bool IsMouseButtonTriggered(MouseButton button) const;
    bool IsMouseButtonReleased(MouseButton button) const;
    /// ウィンドウの左上からのカーソルの位置(ピクセル)
    Vector2 GetMousePosition() const;
    /// このフレームでマウスが動いた量で、単位はピクセルではない
    Vector2 GetMouseDelta() const;
    /// ホイールを回した量で、奥に回すと正、1目盛りで120
    float GetMouseWheel() const;
    /// trueの間は、カーソルを隠してウィンドウの中から出ないようにする
    void SetCursorLocked(bool isLocked) { isCursorLockRequested_ = isLocked; }
    /// 閉じ込める範囲をウィンドウの左上からのピクセルで決める
    void SetCursorLockArea(const Vector2& min, const Vector2& size) { cursorLockAreaMin_ = min; cursorLockAreaSize_ = size; }
    /// カーソルを隠して閉じ込めているか
    bool IsCursorLocked() const { return isCursorLocked_ && wasCursorLocked_; }
    /// このキーを押している間は閉じ込めをやめ、カーソルを見せる
    void SetCursorReleaseKey(BYTE key) { cursorReleaseKey_ = key; }

    // パッド
    bool IsPadConnected(int padIndex = 0) const;
    bool IsPadButtonPressed(PadButton button, int padIndex = 0) const;
    bool IsPadButtonTriggered(PadButton button, int padIndex = 0) const;
    bool IsPadButtonReleased(PadButton button, int padIndex = 0) const;
    /// 各軸-1~1で上が正、倒した量がdeadzone以下なら0
    Vector2 GetStick(Stick stick, float deadzone, int padIndex = 0) const;
    /// 強さは0~1で、durationSeconds秒たつと止まる
    void StartVibration(float leftMotorSpeed, float rightMotorSpeed, float durationSeconds, int padIndex = 0);

    Device GetLastUsedDevice() const { return lastUsedDevice_; }

private:
    static constexpr int kMaxPadCount = 4;

    Input() = default;
    ~Input();

    void UpdatePads();
    void UpdateLastUsedDevice();
    void UpdateCursorLock();
    void ApplyCursorLock(bool isLocked);
    void SetVibration(int padIndex, float leftMotorSpeed, float rightMotorSpeed);
    static bool IsPadButtonDown(const XINPUT_GAMEPAD& pad, PadButton button);
    static bool IsValidPad(int padIndex) { return padIndex >= 0 && padIndex < kMaxPadCount; }

    IDirectInput8* directInput_ = nullptr;
    HWND hwnd_ = nullptr;

    IDirectInputDevice8* keyboard_ = nullptr;
    BYTE keys_[256] = {};
    BYTE previousKeys_[256] = {};

    IDirectInputDevice8* mouse_ = nullptr;
    DIMOUSESTATE mouseState_ = {};
    DIMOUSESTATE previousMouseState_ = {};
    POINT mousePosition_ = {};

    XINPUT_STATE padStates_[kMaxPadCount] = {};
    XINPUT_STATE previousPadStates_[kMaxPadCount] = {};
    bool isPadConnected_[kMaxPadCount] = {};
    float vibrationTimers_[kMaxPadCount] = {};
    /// つながっていない番号を次に調べるまでの時間
    float disconnectedPadPollTimers_[kMaxPadCount] = {};

    Device lastUsedDevice_ = Device::KeyboardMouse;

    bool isCursorLockRequested_ = false;
    bool isCursorLocked_ = false;
    bool wasCursorLocked_ = false;
    Vector2 cursorLockAreaMin_ = { 0.0f, 0.0f };
    Vector2 cursorLockAreaSize_ = { 0.0f, 0.0f };
    BYTE cursorReleaseKey_ = DIK_LMENU;
};

}
