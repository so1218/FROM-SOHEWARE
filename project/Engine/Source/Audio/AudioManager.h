#pragma once

namespace FS
{

/// ゲームで使う音を、起動時にまとめて読み込む
class AudioManager
{
public:
    /// Engine/Assets/Audio と Assets/Audio の .mp3 と .wav を読む
    static void Initialize();

private:
    static bool initialized_;
};

}
