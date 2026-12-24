#pragma once
#include <vector>
#include <windows.h>
#include <mmsystem.h>

namespace FS
{

/// 読み込んだ音の波形
struct AudioData
{
    /// bufferのチャンネル数やサンプリング周波数
    WAVEFORMATEX waveFormat;
    /// PCMの波形
    std::vector<BYTE> buffer;
};

}
