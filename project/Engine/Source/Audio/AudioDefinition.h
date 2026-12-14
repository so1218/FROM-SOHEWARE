#pragma once
#include <vector>
#include <windows.h>
#include <mmsystem.h>

namespace FS
{

struct AudioData
{
    /// buffer の並び方 (チャンネル数・サンプリング周波数・ビット数)
    WAVEFORMATEX wfex;
    /// PCM の波形
    std::vector<BYTE> buffer;
};

}