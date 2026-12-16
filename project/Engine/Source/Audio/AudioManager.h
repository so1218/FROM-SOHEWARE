#pragma once

namespace FS
{

/// ゲームで使う音を、起動時にまとめて読み込む
class AudioManager
{
public:
    /// Engine/Assets/AudioとAssets/Audioの.mp3と.wavを読む
    static void Initialize();

private:
    static bool isInitialized_;
};

}
