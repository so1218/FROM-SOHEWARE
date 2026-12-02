#include "pch.h"
#include "MediaAudioDecoder.h"

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mf.lib")
#pragma comment(lib, "mfuuid.lib")

namespace FS
{

std::optional<AudioData> MediaAudioDecoder::DecodeAudioFile(const std::wstring& filePath)
{
    using Microsoft::WRL::ComPtr;
    constexpr DWORD kAudioStream = static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM);

    ComPtr<IMFSourceReader> sourceReader;
    if (FAILED(MFCreateSourceReaderFromURL(filePath.c_str(), nullptr, &sourceReader)))
    {
        return std::nullopt;
    }

    // mp3 なども PCM に変えて取り出す
    ComPtr<IMFMediaType> pcmType;
    if (FAILED(MFCreateMediaType(&pcmType)))
    {
        return std::nullopt;
    }
    pcmType->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    pcmType->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
    if (FAILED(sourceReader->SetCurrentMediaType(kAudioStream, nullptr, pcmType.Get())))
    {
        return std::nullopt;
    }

    ComPtr<IMFMediaType> outputType;
    if (FAILED(sourceReader->GetCurrentMediaType(kAudioStream, &outputType)))
    {
        return std::nullopt;
    }

    WAVEFORMATEX* waveFormat = nullptr;
    UINT32 waveFormatSize = 0;
    if (FAILED(MFCreateWaveFormatExFromMFMediaType(outputType.Get(), &waveFormat, &waveFormatSize)) || !waveFormat)
    {
        return std::nullopt;
    }

    AudioData audioData{};
    audioData.wfex = *waveFormat;
    CoTaskMemFree(waveFormat);

    while (true)
    {
        DWORD streamIndex = 0;
        DWORD flags = 0;
        LONGLONG timestamp = 0;
        ComPtr<IMFSample> sample;
        if (FAILED(sourceReader->ReadSample(kAudioStream, 0, &streamIndex, &flags, &timestamp, &sample)))
        {
            return std::nullopt;
        }
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM)
        {
            break;
        }
        if (!sample)
        {
            continue;
        }

        ComPtr<IMFMediaBuffer> buffer;
        if (FAILED(sample->ConvertToContiguousBuffer(&buffer)))
        {
            return std::nullopt;
        }

        BYTE* data = nullptr;
        DWORD length = 0;
        if (FAILED(buffer->Lock(&data, nullptr, &length)))
        {
            return std::nullopt;
        }
        audioData.buffer.insert(audioData.buffer.end(), data, data + length);
        buffer->Unlock();
    }

    return audioData;
}

}
