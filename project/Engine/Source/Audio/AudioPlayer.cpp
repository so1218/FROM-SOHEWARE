#include "pch.h"
#include "AudioPlayer.h"
#include "DevError.h"
#include "AudioDevice.h"
#include "MediaAudioDecoder.h"

namespace FS
{

void AudioPlayer::Load(const std::string& name, const std::wstring& filePath)
{
    if (audioDataMap_.contains(name))
    {
        return;
    }

    std::optional<AudioData> audioData = MediaAudioDecoder::DecodeAudioFile(filePath);
    if (!audioData)
    {
        DevError::Report(std::format("音 \"{}\" を読めなかった\nファイルが壊れていないか、mp3 か wav になっているか確認する", name));
        return;
    }
    audioDataMap_[name] = std::move(*audioData);
}

int AudioPlayer::Play(const std::string& name, float volume, std::source_location location)
{
    return StartInstance(CreateInstance(name, false, volume, location));
}

int AudioPlayer::PlayLoop(const std::string& name, float volume, std::source_location location)
{
    return StartInstance(CreateInstance(name, true, volume, location));
}

int AudioPlayer::PlayUI(const std::string& name, float volume, std::source_location location)
{
    return StartInstance(CreateInstance(name, false, volume, location, false));
}

int AudioPlayer::PlayUILoop(const std::string& name, float volume, std::source_location location)
{
    return StartInstance(CreateInstance(name, true, volume, location, false));
}

void AudioPlayer::SetWorldVolume(float volume)
{
    volume = std::clamp(volume, 0.0f, 1.0f);
    if (volume == worldVolume_)
    {
        return;
    }
    worldVolume_ = volume;
    if (IXAudio2SubmixVoice* submix = AudioDevice::GetInstance().GetWorldSubmix())
    {
        submix->SetVolume(worldVolume_);
    }
}

void AudioPlayer::SetWorldMuffle(float amount)
{
    amount = std::clamp(amount, 0.0f, 1.0f);
    if (amount == worldMuffle_)
    {
        return;
    }
    worldMuffle_ = amount;

    IXAudio2SubmixVoice* submix = AudioDevice::GetInstance().GetWorldSubmix();
    if (!submix)
    {
        return;
    }

    // 削り始める高さを、こもり具合に合わせて20000Hzから500Hzまで下げる
    constexpr float kOpenFrequency = 20000.0f;
    constexpr float kMuffledFrequency = 500.0f;
    const float cutoff = kOpenFrequency * std::pow(kMuffledFrequency / kOpenFrequency, worldMuffle_);
    const float sampleRate = static_cast<float>(AudioDevice::GetInstance().GetMasterSampleRate());

    XAUDIO2_FILTER_PARAMETERS filter = {};
    filter.Type = LowPassOnePoleFilter;
    // 1極のローパスの係数は、削り始める周波数から1 - exp(-2π × 周波数/サンプリング周波数)で求める
    filter.Frequency = (worldMuffle_ <= 0.0f)
        ? 1.0f
        : std::clamp(1.0f - std::exp(-2.0f * std::numbers::pi_v<float> * cutoff / sampleRate), 0.0f, 1.0f);
    filter.OneOverQ = 1.0f;
    submix->SetFilterParameters(&filter);
}

int AudioPlayer::CreateInstance(const std::string& name, bool isLoop, float volume, const std::source_location& location, bool isWorldSound)
{
    // 音を出す機器が無いときは、何も鳴らさない
    if (!AudioDevice::GetInstance().GetXAudio2()) return -1;

    auto it = audioDataMap_.find(name);
    if (it == audioDataMap_.end())
    {
        DevError::Report(std::format("音 \"{}\" が読み込まれていない\nAssets/Audio にその名前のファイルがあるか確認する", name), location);
        return -1;
    }

    const auto& audioData = it->second;

    // 世界の音とBGMは通り道へ送り、UIの音はそのまま最後の出力へ送る
    IXAudio2SourceVoice* sourceVoice = nullptr;
    IXAudio2SubmixVoice* worldSubmix = AudioDevice::GetInstance().GetWorldSubmix();
    XAUDIO2_SEND_DESCRIPTOR send = { 0, worldSubmix };
    XAUDIO2_VOICE_SENDS sendList = { 1, &send };
    const XAUDIO2_VOICE_SENDS* sends = (isWorldSound && worldSubmix) ? &sendList : nullptr;
    HRESULT hr = AudioDevice::GetInstance().GetXAudio2()->CreateSourceVoice(&sourceVoice, &audioData.waveFormat, 0, XAUDIO2_DEFAULT_FREQ_RATIO, nullptr, sends);
    if (FAILED(hr)) return -1;

    XAUDIO2_BUFFER buffer = { 0 };
    buffer.AudioBytes = static_cast<uint32_t>(audioData.buffer.size());
    buffer.pAudioData = audioData.buffer.data();
    buffer.Flags = XAUDIO2_END_OF_STREAM;
    buffer.LoopCount = isLoop ? XAUDIO2_LOOP_INFINITE : 0;

    hr = sourceVoice->SubmitSourceBuffer(&buffer);
    if (FAILED(hr))
    {
        sourceVoice->DestroyVoice();
        return -1;
    }

    sourceVoice->SetVolume(std::clamp(volume, 0.0f, 10.0f));

    int handleID = nextHandleID_;
    nextHandleID_++;

    activeVoices_[handleID] = {
        sourceVoice,
        name,
        audioData.waveFormat.nChannels,
        false,
        {0, 0, 0},
        100.0f,
        isLoop,
        isWorldSound
    };

    return handleID;
}

int AudioPlayer::StartInstance(int handleID)
{
    auto it = activeVoices_.find(handleID);
    if (it == activeVoices_.end()) return -1;

    if (FAILED(it->second.voice->Start(0)))
    {
        it->second.voice->DestroyVoice();
        activeVoices_.erase(it);
        return -1;
    }
    return handleID;
}

void AudioPlayer::Stop(int handleID)
{
    auto it = activeVoices_.find(handleID);
    if (it == activeVoices_.end())
    {
        return;
    }

    if (it->second.voice)
    {
        it->second.voice->Stop(0);
        it->second.voice->FlushSourceBuffers();
        it->second.voice->DestroyVoice();
    }

    activeVoices_.erase(it);
}

void AudioPlayer::StopAll()
{
    for (auto& pair : activeVoices_)
    {
        if (pair.second.voice)
        {
            pair.second.voice->Stop(0);
            pair.second.voice->FlushSourceBuffers();
            pair.second.voice->DestroyVoice();
        }
    }
    activeVoices_.clear();
    bgmHandles_.clear();
}

void AudioPlayer::StopWorldOneShotSounds()
{
    for (auto it = activeVoices_.begin(); it != activeVoices_.end();)
    {
        const AudioInstance& instance = it->second;
        if (!instance.isWorldSound || instance.isLoop)
        {
            ++it;
            continue;
        }
        if (instance.voice)
        {
            instance.voice->Stop(0);
            instance.voice->FlushSourceBuffers();
            instance.voice->DestroyVoice();
        }
        it = activeVoices_.erase(it);
    }
}

bool AudioPlayer::IsPlaying(int handleID)
{
    auto it = activeVoices_.find(handleID);
    if (it == activeVoices_.end()) return false;

    if (!it->second.voice) return false;

    XAUDIO2_VOICE_STATE state = {};
    it->second.voice->GetState(&state);

    return (state.BuffersQueued > 0);
}

int AudioPlayer::PlayBgm(const std::string& name, float volume, std::source_location location)
{
    if (bgmHandles_.count(name))
    {
        int existingHandle = bgmHandles_[name];

        if (IsPlaying(existingHandle))
        {
            return existingHandle;
        }
        else
        {
            bgmHandles_.erase(name);
        }
    }

    int newHandle = PlayLoop(name, volume, location);

    if (newHandle >= 0)
    {
        bgmHandles_[name] = newHandle;
    }

    return newHandle;
}

void AudioPlayer::StopBgm(const std::string& name)
{
    if (bgmHandles_.count(name))
    {
        int handle = bgmHandles_[name];
        Stop(handle);
        bgmHandles_.erase(name);
    }
}

void AudioPlayer::SetListener(const Vector3& position, const Vector3& front, const Vector3& up)
{
    listener_.Position = { position.x, position.y, position.z };
    listener_.OrientFront = { front.x, front.y, front.z };
    listener_.OrientTop = { up.x, up.y, up.z };
    hasListener_ = true;
}

int AudioPlayer::Play3D(const std::string& name, const Vector3& position, const Sound3DSettings& settings,
    std::source_location location)
{
    int handleID = CreateInstance(name, settings.isLoop, settings.volume, location);
    if (handleID < 0) return -1;

    // 鳴らし始める前に減衰を掛けておかないと、最初の1フレームは距離に関係なく最大音量で鳴る
    AudioInstance& instance = activeVoices_[handleID];
    instance.is3D = true;
    instance.position = position;
    instance.maxDistance = settings.maxDistance;
    Apply3D(instance);

    return StartInstance(handleID);
}

void AudioPlayer::SetEmitterPosition(int handleID, const Vector3& position)
{
    auto it = activeVoices_.find(handleID);
    if (it != activeVoices_.end())
    {
        it->second.position = position;
    }
}

void AudioPlayer::SetVolume(int handleID, float volume)
{
    auto it = activeVoices_.find(handleID);
    if (it != activeVoices_.end() && it->second.voice)
    {
        it->second.voice->SetVolume(std::clamp(volume, 0.0f, 10.0f));
    }
}

void AudioPlayer::Update()
{
    for (auto it = activeVoices_.begin(); it != activeVoices_.end(); )
    {
        if (!IsPlaying(it->first))
        {
            if (it->second.voice)
            {
                it->second.voice->DestroyVoice();
            }
            it = activeVoices_.erase(it);
            continue;
        }

        if (it->second.is3D && it->second.voice)
        {
            Apply3D(it->second);
        }

        ++it;
    }
}

void AudioPlayer::Apply3D(AudioInstance& instance)
{
    const X3DAUDIO_HANDLE& x3dInstance = AudioDevice::GetInstance().GetX3DInstance();
    uint32_t outputChannels = AudioDevice::GetInstance().GetMasterChannels();

    // 入力と出力がどちらも7.1chの8チャンネルでも足りる大きさ
    constexpr uint32_t kMaxMatrixSize = 64;
    if (instance.channels == 0 || instance.channels * outputChannels > kMaxMatrixSize)
    {
        return;
    }

    float offsetX = instance.position.x - listener_.Position.x;
    float offsetY = instance.position.y - listener_.Position.y;
    float offsetZ = instance.position.z - listener_.Position.z;
    float distance = std::sqrt(offsetX * offsetX + offsetY * offsetY + offsetZ * offsetZ);

    if (!hasListener_ || distance >= instance.maxDistance)
    {
        float zeroMatrix[kMaxMatrixSize] = { 0 };
        instance.voice->SetOutputMatrix(nullptr, instance.channels, outputChannels, zeroMatrix);
        return;
    }

    X3DAUDIO_EMITTER emitter = {};
    emitter.ChannelCount = instance.channels;
    emitter.CurveDistanceScaler = instance.maxDistance;
    emitter.Position = { instance.position.x, instance.position.y, instance.position.z };
    emitter.OrientFront = { 0, 0, 1 };
    emitter.OrientTop = { 0, 1, 0 };

    float channelAzimuths[XAUDIO2_MAX_AUDIO_CHANNELS] = { 0 };
    emitter.ChannelRadius = 0.0f;
    emitter.pChannelAzimuths = channelAzimuths;

    X3DAUDIO_DSP_SETTINGS dspSettings = {};
    float matrix[kMaxMatrixSize] = { 0 };
    dspSettings.SrcChannelCount = instance.channels;
    dspSettings.DstChannelCount = outputChannels;
    dspSettings.pMatrixCoefficients = matrix;

    X3DAudioCalculate(x3dInstance, &listener_, &emitter, X3DAUDIO_CALCULATE_MATRIX, &dspSettings);

    // 距離による減衰はX3DAudioに任せず、maxDistanceで0になるよう距離に比例して下げる
    float distanceFactor = std::clamp(1.0f - (distance / instance.maxDistance), 0.0f, 1.0f);
    for (uint32_t i = 0; i < instance.channels * outputChannels; ++i)
    {
        matrix[i] *= distanceFactor;
    }

    instance.voice->SetOutputMatrix(nullptr, dspSettings.SrcChannelCount, dspSettings.DstChannelCount, matrix);
}

}
