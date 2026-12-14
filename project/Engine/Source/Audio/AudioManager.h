#pragma once

namespace FS
{

class AudioManager
{
public:
    /// Engine/Assets/Audio と Assets/Audio の音 (.mp3・.wav) をすべて AudioPlayer に読み込む
    static void Initialize();

private:
    static bool initialized_;
};

}
