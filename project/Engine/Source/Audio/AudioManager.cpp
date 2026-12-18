#include "pch.h"
#include "AudioManager.h"
#include "AudioPlayer.h"
#include "AudioDevice.h"
#include "AssetFiles.h"
#include "StringUtils.h"
#include "DevError.h"
#include "Logger.h"

namespace FS
{

bool AudioManager::isInitialized_ = false;

void AudioManager::Initialize()
{
    if (isInitialized_) return;

    // 音を出す機器が無いときは、鳴らせないので読まない
    if (!AudioDevice::GetInstance().GetXAudio2()) return;

    [[maybe_unused]] const auto startTime = std::chrono::steady_clock::now();
    std::unordered_set<std::string> loadedNames;
    size_t loadedCount = 0;
    for (const std::filesystem::path& path : CollectAssetFiles("Audio", { ".mp3", ".wav" }))
    {
        const std::string name = GetAssetName(path);
        if (!loadedNames.insert(name).second)
        {
            DevError::Report(std::format("音の名前 \"{}\" が重なっているので、{} は読まなかった\nファイルの名前を変える", name, path.generic_string()));
            continue;
        }

        LOG_INFO("音を読む: {}", path.generic_string());
        AudioPlayer::GetInstance().Load(name, StringUtils::ConvertString(path.generic_string()));
        if (AudioPlayer::GetInstance().HasSound(name))
        {
            ++loadedCount;
        }
    }

    LOG_INFO("音を {} 個読んだ: {:.2f} 秒", loadedCount, SecondsSince(startTime));

    isInitialized_ = true;
}

}
