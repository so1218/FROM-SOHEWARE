#include "pch.h"
#include "UISound.h"
#include "AudioPlayer.h"

using namespace FS;

namespace
{
float gVolume = 0.5f;

void Play(const char* name)
{
    AudioPlayer::GetInstance().PlayUI(name, gVolume);
}
}

namespace UISound
{

void BindProperties(PropertyBinder& binder)
{
    binder.Bind("UISoundVolume", &gVolume, 0.5f, 0.01f, 0.0f, 2.0f);
}

void DrawProperties(PropertyBinder& binder)
{
    binder.Draw("UISoundVolume", "操作音の大きさ (タイトル・ポーズ・ゲームオーバー共通)");
}

void PlayConfirm() { Play("ui_confirm"); }
void PlayCancel() { Play("ui_cancel"); }
void PlayCursor() { Play("ui_cursor"); }
void PlayPauseOpen() { Play("ui_pause_open"); }
void PlayPauseClose() { Play("ui_pause_close"); }

void PlayIfLoaded(const std::string& name, float volume)
{
    AudioPlayer& audioPlayer = AudioPlayer::GetInstance();
    if (audioPlayer.HasSound(name))
    {
        // 隠れているときもこもらせない
        audioPlayer.PlayUI(name, volume);
    }
}

}
