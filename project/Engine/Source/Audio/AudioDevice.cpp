#include "pch.h"
#include "AudioDevice.h"
#include "AudioPlayer.h"
#include "Logger.h"

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mf.lib")
#pragma comment(lib, "shlwapi.lib")

namespace FS
{

void AudioDevice::Initialize()
{
    // 音を出す機器が無いPCでも、音を鳴らさないだけでゲームは動かす
    isMediaFoundationStarted_ = SUCCEEDED(MFStartup(MF_VERSION));
    if (!isMediaFoundationStarted_)
    {
        LOG_ERROR("Media Foundation を始められなかったので、音を鳴らさない");
        return;
    }

    HRESULT hr = XAudio2Create(&xAudio2_, 0, XAUDIO2_DEFAULT_PROCESSOR);
    if (FAILED(hr))
    {
        LOG_ERROR("XAudio2 を作れなかったので、音を鳴らさない");
        xAudio2_.Reset();
        return;
    }
    hr = xAudio2_->CreateMasteringVoice(&masterVoice_);
    if (FAILED(hr))
    {
        LOG_ERROR("音を出す機器が見つからないので、音を鳴らさない");
        masterVoice_ = nullptr;
        xAudio2_.Reset();
        return;
    }

    XAUDIO2_VOICE_DETAILS details;
    masterVoice_->GetVoiceDetails(&details);
    masterChannels_ = details.InputChannels;
    masterSampleRate_ = details.InputSampleRate;
    LOG_INFO("音の出力: {} チャンネル、{} Hz", masterChannels_, masterSampleRate_);

    // 世界の音の通り道で、こもらせるためにフィルターを使えるようにして作る
    hr = xAudio2_->CreateSubmixVoice(&worldSubmix_, masterChannels_, masterSampleRate_, XAUDIO2_VOICE_USEFILTER);
    if (FAILED(hr))
    {
        worldSubmix_ = nullptr;
    }
    else
    {
        // 作った直後は何も削らない状態にしておく
        XAUDIO2_FILTER_PARAMETERS filter = { LowPassOnePoleFilter, 1.0f, 1.0f };
        worldSubmix_->SetFilterParameters(&filter);
    }

    // 3Dの音の左右の振り分けは、スピーカーの並びに合わせて計算する
    DWORD channelMask;
    hr = masterVoice_->GetChannelMask(&channelMask);
    if (FAILED(hr))
    {
        channelMask = SPEAKER_STEREO;
    }

    X3DAudioInitialize(channelMask, X3DAUDIO_SPEED_OF_SOUND, x3dInstance_);
}

void AudioDevice::Finalize()
{
    // 送り先を先に消すとエラーになるので、鳴っている音、世界の音の通り道、最後の出力の順に消す
    AudioPlayer::GetInstance().StopAll();
    if (worldSubmix_)
    {
        worldSubmix_->DestroyVoice();
        worldSubmix_ = nullptr;
    }
    if (masterVoice_)
    {
        masterVoice_->DestroyVoice();
        masterVoice_ = nullptr;
    }
    xAudio2_.Reset();

    if (isMediaFoundationStarted_)
    {
        MFShutdown();
        isMediaFoundationStarted_ = false;
    }
}

}
