#pragma once
#include <vector>
#include <windows.h>
#include <mmsystem.h>

namespace FS
{

/// 読み込んだ音の波形
struct AudioData
{
    /// buffer のチャンネル数やサンプリング周波数
    WAVEFORMATEX wfex;
    /// PCM の波形
    std::vector<BYTE> buffer;
};

}