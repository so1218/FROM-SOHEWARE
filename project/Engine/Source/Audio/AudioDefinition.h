#pragma once
#include <vector>
#include <windows.h>
#include <mmsystem.h>

namespace FS
{

struct AudioData
{
    // buffer の並び方 (チャンネル数・サンプリング周波数・ビット数)
    WAVEFORMATEX wfex;
    // PCM の波形 (mp3 も読み込むときに PCM に変える)
    std::vector<BYTE> buffer;
};

}