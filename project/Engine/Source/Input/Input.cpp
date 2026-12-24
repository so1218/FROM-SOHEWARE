#include "pch.h"
#include "Input.h"
#include "DevError.h"
#include "TimeManager.h"

#pragma comment(lib, "dinput8.lib")
#pragma comment(lib, "Xinput.lib")

namespace FS
{

namespace
{

constexpr float kMaxStickValue = 32767.0f;
// 最後に触った機器を決めるときに、スティックを触ったとみなす傾き
constexpr SHORT kStickTouchThreshold = 0x4000;

bool IsDown(BYTE state) { return (state & 0x80) != 0; }

}

Input& Input::GetInstance()
{
    static Input instance;
    return instance;
}

Input::~Input()
{
    if (keyboard_)
    {
        keyboard_->Unacquire();
        keyboard_->Release();
    }
    if (mouse_)
    {
        mouse_->Unacquire();
        mouse_->Release();
    }
    if (directInput_)
    {
        directInput_->Release();
    }
}

void Input::Initialize(HINSTANCE hInstance, HWND hwnd)
{
    hwnd_ = hwnd;

    HRESULT hr = DirectInput8Create(hInstance, DIRECTINPUT_VERSION, IID_IDirectInput8, (void**)&directInput_, nullptr);
    DevError::FatalIfFailed(hr, "DirectInput8Create");

    hr = directInput_->CreateDevice(GUID_SysKeyboard, &keyboard_, nullptr);
    DevError::FatalIfFailed(hr, "CreateDevice");
    hr = keyboard_->SetDataFormat(&c_dfDIKeyboard);
    DevError::FatalIfFailed(hr, "SetDataFormat");
    hr = keyboard_->SetCooperativeLevel(hwnd_, DISCL_FOREGROUND | DISCL_NONEXCLUSIVE | DISCL_NOWINKEY);
    DevError::FatalIfFailed(hr, "SetCooperativeLevel");

    hr = directInput_->CreateDevice(GUID_SysMouse, &mouse_, nullptr);
    DevError::FatalIfFailed(hr, "CreateDevice");
    hr = mouse_->SetDataFormat(&c_dfDIMouse);
    DevError::FatalIfFailed(hr, "SetDataFormat");
    // ほかのアプリを操作しているときのクリックを、ゲームの入力として数えない
    hr = mouse_->SetCooperativeLevel(hwnd_, DISCL_NONEXCLUSIVE | DISCL_FOREGROUND);
    DevError::FatalIfFailed(hr, "SetCooperativeLevel");

    // 起動時にパッドがつながっていれば、パッドで遊ぶものとして始める
    UpdatePads();
    if (isPadConnected_[0])
    {
        lastUsedDevice_ = Device::Pad;
    }
}

void Input::Update()
{
    memcpy(previousKeys_, keys_, sizeof(keys_));
    previousMouseState_ = mouseState_;

    // ウィンドウが裏にあると読めない
    if (keyboard_)
    {
        keyboard_->Acquire();
        if (FAILED(keyboard_->GetDeviceState(sizeof(keys_), keys_)))
        {
            memset(keys_, 0, sizeof(keys_));
        }
    }
    if (mouse_)
    {
        mouse_->Acquire();
        if (FAILED(mouse_->GetDeviceState(sizeof(DIMOUSESTATE), &mouseState_)))
        {
            mouseState_ = {};
        }
    }

    GetCursorPos(&mousePosition_);
    ScreenToClient(hwnd_, &mousePosition_);

    UpdatePads();
    UpdateLastUsedDevice();
    UpdateCursorLock();
}

void Input::Finalize()
{
    ApplyCursorLock(false);

    for (int i = 0; i < kMaxPadCount; ++i)
    {
        SetVibration(i, 0.0f, 0.0f);
    }
}

void Input::UpdatePads()
{
    const float deltaTime = TimeManager::GetInstance().GetUnscaledDeltaTime();

    // つながっていない番号への問い合わせは遅いので、1秒に1回だけ調べる
    constexpr float kDisconnectedPadPollInterval = 1.0f;

    for (int i = 0; i < kMaxPadCount; ++i)
    {
        previousPadStates_[i] = padStates_[i];

        bool shouldPoll = isPadConnected_[i];
        if (!shouldPoll)
        {
            disconnectedPadPollTimers_[i] -= deltaTime;
            if (disconnectedPadPollTimers_[i] <= 0.0f)
            {
                disconnectedPadPollTimers_[i] = kDisconnectedPadPollInterval;
                shouldPoll = true;
            }
        }

        if (shouldPoll)
        {
            const bool wasConnected = isPadConnected_[i];
            isPadConnected_[i] = (XInputGetState(i, &padStates_[i]) == ERROR_SUCCESS);
            if (!isPadConnected_[i])
            {
                padStates_[i] = {};
            }
            else if (!wasConnected)
            {
                // つないだ瞬間に押していたボタンを押した瞬間と数えない
                previousPadStates_[i] = padStates_[i];
            }
        }

        if (vibrationTimers_[i] > 0.0f)
        {
            vibrationTimers_[i] -= deltaTime;
            if (vibrationTimers_[i] <= 0.0f)
            {
                vibrationTimers_[i] = 0.0f;
                SetVibration(i, 0.0f, 0.0f);
            }
        }
    }
}

void Input::UpdateCursorLock()
{
    wasCursorLocked_ = isCursorLocked_;

    // 別のウィンドウに切り替えたときと、カーソルを放すキーを押している間は、カーソルを返す
    const bool isReleaseKeyHeld = cursorReleaseKey_ != 0 && IsKeyPressed(cursorReleaseKey_);
    const bool shouldLock = isCursorLockRequested_ && !isReleaseKeyHeld && GetForegroundWindow() == hwnd_;
    if (shouldLock != isCursorLocked_)
    {
        ApplyCursorLock(shouldLock);
    }
    if (!isCursorLocked_)
    {
        return;
    }

    // ウィンドウを動かしたり大きさを変えたりしても外に出ないよう、毎フレーム範囲を合わせる
    RECT clientRect = {};
    GetClientRect(hwnd_, &clientRect);
    if (cursorLockAreaSize_.x > 0.0f && cursorLockAreaSize_.y > 0.0f)
    {
        clientRect.left = static_cast<LONG>(cursorLockAreaMin_.x);
        clientRect.top = static_cast<LONG>(cursorLockAreaMin_.y);
        clientRect.right = static_cast<LONG>(cursorLockAreaMin_.x + cursorLockAreaSize_.x);
        clientRect.bottom = static_cast<LONG>(cursorLockAreaMin_.y + cursorLockAreaSize_.y);
    }
    POINT topLeft = { clientRect.left, clientRect.top };
    POINT bottomRight = { clientRect.right, clientRect.bottom };
    ClientToScreen(hwnd_, &topLeft);
    ClientToScreen(hwnd_, &bottomRight);
    const RECT clipRect = { topLeft.x, topLeft.y, bottomRight.x, bottomRight.y };
    ClipCursor(&clipRect);
}

void Input::ApplyCursorLock(bool isLocked)
{
    isCursorLocked_ = isLocked;
    // ShowCursorは呼んだ回数を数えているので、表示の境目をまたぐまで呼ぶ
    if (isLocked)
    {
        while (ShowCursor(FALSE) >= 0) {}
    }
    else
    {
        ClipCursor(nullptr);
        while (ShowCursor(TRUE) < 0) {}
    }
}

void Input::UpdateLastUsedDevice()
{
    // 遊ぶのは0番のパッドだけ
    const XINPUT_GAMEPAD& pad = padStates_[0].Gamepad;
    const bool isPadTouched = isPadConnected_[0] && (
        pad.wButtons != 0 ||
        pad.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD || pad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD ||
        std::abs(pad.sThumbLX) > kStickTouchThreshold || std::abs(pad.sThumbLY) > kStickTouchThreshold ||
        std::abs(pad.sThumbRX) > kStickTouchThreshold || std::abs(pad.sThumbRY) > kStickTouchThreshold);
    if (isPadTouched)
    {
        lastUsedDevice_ = Device::Pad;
        return;
    }

    // マウスの移動は机に当たっただけでも起きるので、キーとボタンだけで判定する
    bool isKeyboardMouseTriggered = false;
    for (size_t keyIndex = 0; keyIndex < std::size(keys_); ++keyIndex)
    {
        isKeyboardMouseTriggered |= IsDown(keys_[keyIndex]) && !IsDown(previousKeys_[keyIndex]);
    }
    for (size_t buttonIndex = 0; buttonIndex < std::size(mouseState_.rgbButtons); ++buttonIndex)
    {
        isKeyboardMouseTriggered |= IsDown(mouseState_.rgbButtons[buttonIndex]) && !IsDown(previousMouseState_.rgbButtons[buttonIndex]);
    }
    if (isKeyboardMouseTriggered)
    {
        lastUsedDevice_ = Device::KeyboardMouse;
    }
}

bool Input::IsKeyPressed(BYTE key) const { return IsDown(keys_[key]); }
bool Input::IsKeyTriggered(BYTE key) const { return IsDown(keys_[key]) && !IsDown(previousKeys_[key]); }
bool Input::IsKeyReleased(BYTE key) const { return !IsDown(keys_[key]) && IsDown(previousKeys_[key]); }

bool Input::IsMouseButtonPressed(MouseButton button) const
{
    return IsDown(mouseState_.rgbButtons[static_cast<int>(button)]);
}

bool Input::IsMouseButtonTriggered(MouseButton button) const
{
    const int index = static_cast<int>(button);
    return IsDown(mouseState_.rgbButtons[index]) && !IsDown(previousMouseState_.rgbButtons[index]);
}

bool Input::IsMouseButtonReleased(MouseButton button) const
{
    const int index = static_cast<int>(button);
    return !IsDown(mouseState_.rgbButtons[index]) && IsDown(previousMouseState_.rgbButtons[index]);
}

Vector2 Input::GetMousePosition() const
{
    return { static_cast<float>(mousePosition_.x), static_cast<float>(mousePosition_.y) };
}

Vector2 Input::GetMouseDelta() const
{
    return { static_cast<float>(mouseState_.lX), static_cast<float>(mouseState_.lY) };
}

float Input::GetMouseWheel() const
{
    return static_cast<float>(mouseState_.lZ);
}

bool Input::IsPadConnected(int padIndex) const
{
    return IsValidPad(padIndex) && isPadConnected_[padIndex];
}

bool Input::IsPadButtonDown(const XINPUT_GAMEPAD& pad, PadButton button)
{
    switch (button)
    {
    case PadButton::LT: return pad.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD;
    case PadButton::RT: return pad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD;
    default:
    {
        const WORD mask = static_cast<WORD>(button);
        return (pad.wButtons & mask) == mask;
    }
    }
}

bool Input::IsPadButtonPressed(PadButton button, int padIndex) const
{
    return IsPadConnected(padIndex) && IsPadButtonDown(padStates_[padIndex].Gamepad, button);
}

bool Input::IsPadButtonTriggered(PadButton button, int padIndex) const
{
    return IsPadConnected(padIndex) &&
        IsPadButtonDown(padStates_[padIndex].Gamepad, button) && !IsPadButtonDown(previousPadStates_[padIndex].Gamepad, button);
}

bool Input::IsPadButtonReleased(PadButton button, int padIndex) const
{
    return IsPadConnected(padIndex) &&
        !IsPadButtonDown(padStates_[padIndex].Gamepad, button) && IsPadButtonDown(previousPadStates_[padIndex].Gamepad, button);
}

Vector2 Input::GetStick(Stick stick, float deadzone, int padIndex) const
{
    if (!IsPadConnected(padIndex)) return { 0.0f, 0.0f };

    // 端まで倒しても1に届かないパッドがあるので、少し手前で1にする
    constexpr float kOuterEdge = 0.95f;

    const XINPUT_GAMEPAD& pad = padStates_[padIndex].Gamepad;
    const bool isLeft = (stick == Stick::Left);
    const float x = std::clamp((isLeft ? pad.sThumbLX : pad.sThumbRX) / kMaxStickValue, -1.0f, 1.0f);
    const float y = std::clamp((isLeft ? pad.sThumbLY : pad.sThumbRY) / kMaxStickValue, -1.0f, 1.0f);

    const float length = std::sqrt(x * x + y * y);
    if (length <= deadzone) return { 0.0f, 0.0f };

    // 向きは保ったまま、デッドゾーンの外側を0~1に広げ直す
    const float strength = std::clamp((length - deadzone) / (kOuterEdge - deadzone), 0.0f, 1.0f);
    return { x / length * strength, y / length * strength };
}

void Input::StartVibration(float leftMotorSpeed, float rightMotorSpeed, float durationSeconds, int padIndex)
{
    if (!IsValidPad(padIndex)) return;

    SetVibration(padIndex, leftMotorSpeed, rightMotorSpeed);
    vibrationTimers_[padIndex] = durationSeconds;
}

void Input::SetVibration(int padIndex, float leftMotorSpeed, float rightMotorSpeed)
{
    XINPUT_VIBRATION vibration = {};
    vibration.wLeftMotorSpeed = static_cast<WORD>(std::clamp(leftMotorSpeed, 0.0f, 1.0f) * 65535.0f);
    vibration.wRightMotorSpeed = static_cast<WORD>(std::clamp(rightMotorSpeed, 0.0f, 1.0f) * 65535.0f);
    XInputSetState(padIndex, &vibration);
}

}
