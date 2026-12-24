#pragma once
#include "Engine.h"
#include "GameObject.h"
#include "Sprite.h"
#include "Text.h"
#include "PropertyBinder.h"

class WeatherEffectManager;

/// 遊んでいる間の、左上の目的と画面の中央上の時間の帯を出す
class GameUI : public FS::GameObject
{
public:
    GameUI(FS::Engine* engine);

    void Initialize() override;
    void Update() override;
    void Draw() override;
    void DebugGui() override;

    void SetGameplayVisible(bool isVisible) { isGameplayVisible_ = isVisible; }
    /// 左上に出す目的と制限時間を決める
    void SetObjective(int startHour, int stormHour, int endHour);
    void SetObjectiveVisible(bool isVisible) { isObjectiveVisible_ = isVisible; }
    /// 本番の始まり
    void PlayMissionStart();
    /// 雷が落ちた瞬間に時間の帯を光らせるために使う
    void SetWeatherEffect(const WeatherEffectManager* weatherEffect) { weatherEffect_ = weatherEffect; }

private:
    FS::Engine* engine_;
    std::unique_ptr<FS::PropertyBinder> binder_;

    std::unique_ptr<FS::Text> messageText_;
    std::unique_ptr<FS::Text> objectiveTitleText_;
    std::unique_ptr<FS::Text> objectiveSubText_;
    /// 大事な目的とおまけの目的の左に置く四角の印
    std::unique_ptr<FS::Sprite> objectiveMainBullet_;
    std::unique_ptr<FS::Sprite> objectiveSubBullet_;

    // 目的と制限時間
    void DrawObjective();
    bool isObjectiveVisible_ = false;
    float objectiveVisibility_ = 0.0f;
    float objectiveFadeTime_ = 0.6f;
    /// 本番の始まりに目的を強調する
    float objectiveIntroTimer_ = 1000.0f;
    float objectiveIntroTime_ = 0.8f;
    float objectiveIntroSlide_ = 60.0f;
    FS::Vector4 objectiveIntroColor_ = { 1.0f, 0.35f, 0.25f, 1.0f };
    /// 四角の印を文字の左端からどれだけ左に置くか
    float objectiveBulletGap_ = 16.0f;
    float objectiveMainBulletSize_ = 10.0f;
    float objectiveSubBulletSize_ = 8.0f;
    FS::Vector4 objectiveMainBulletColor_ = { 1.0f, 1.0f, 1.0f, 0.95f };
    FS::Vector4 objectiveSubBulletColor_ = { 1.0f, 1.0f, 1.0f, 1.0f };
    std::string missionStartSoundName_ = "missionStart";
    float missionStartSoundVolume_ = 0.8f;
    float startHour_ = 17.0f;
    float stormHour_ = 19.0f;
    float endHour_ = 20.0f;

    // 画面の中央上に出す、始まりから終わりまでの時間の帯
    /// 時の切り替わりと雷の瞬間を見つけて知らせる
    void UpdateTimelineEvents(float timeOfDay);
    /// 時刻の目盛りと数字を、始まりから終わりまでの時の数だけ用意する
    void PrepareHourMarks();
    void DrawTimeline(float timeOfDay);
    /// 音のファイルがないうちは鳴らさない
    void PlayUISound(const std::string& soundName, float volume) const;
    /// 雷の光の強さで0~1
    float GetLightningFlashAmount() const;
    /// 毎時の跳ねの強さで0~1
    float GetHourPopAmount() const;
    /// 雷の光で白に寄せ、透明度を掛けた色を返す
    FS::Vector4 ApplyTimelineEffects(const FS::Vector4& color, float opacity) const;

    /// 昼と夜と雷雨の区間を、色と位置を変えながら描く
    std::unique_ptr<FS::Sprite> timelineSegment_;
    /// 昼と夜と雷雨の順の、区間の名前
    std::array<std::unique_ptr<FS::Text>, 3> segmentLabels_;
    std::unique_ptr<FS::Sprite> timelineMarker_;
    std::vector<std::unique_ptr<FS::Sprite>> hourTicks_;
    std::vector<std::unique_ptr<FS::Text>> hourLabels_;
    const WeatherEffectManager* weatherEffect_ = nullptr;
    /// 一番左の目盛りの時刻
    int firstMarkedHour_ = 17;

    /// 画面の中央上からのずれ
    FS::Vector2 timelinePosition_ = { 0.0f, 36.0f };
    FS::Vector2 timelineSize_ = { 360.0f, 3.0f };
    /// 昼から夜に変わる時刻
    float nightHour_ = 18.0f;
    FS::Vector4 dayColor_ = { 0.55f, 0.8f, 1.0f, 1.0f };
    FS::Vector4 nightColor_ = { 0.2f, 0.3f, 0.75f, 1.0f };
    FS::Vector4 stormSegmentColor_ = { 0.95f, 0.85f, 0.2f, 1.0f };
    /// これからの部分の濃さで0~1
    float futureAlpha_ = 0.35f;
    /// 過ぎた部分の濃さで0~1
    float passedAlpha_ = 0.9f;
    float segmentLabelFontSize_ = 20.0f;
    /// 区間の名前を帯からどれだけ上に出すか
    float segmentLabelOffsetY_ = -16.0f;
    FS::Vector4 segmentLabelColor_ = { 1.0f, 1.0f, 1.0f, 0.9f };
    FS::Vector2 hourTickSize_ = { 1.0f, 8.0f };
    FS::Vector4 hourTickColor_ = { 1.0f, 1.0f, 1.0f, 0.35f };
    float hourLabelFontSize_ = 24.0f;
    float hourLabelOffsetY_ = 20.0f;
    FS::Vector4 hourLabelColor_ = { 1.0f, 1.0f, 1.0f, 0.6f };
    /// 今の時刻を指す縦線の太さと高さ
    FS::Vector2 markerLineSize_ = { 2.0f, 14.0f };
    FS::Vector4 markerColor_ = { 1.0f, 1.0f, 1.0f, 0.95f };

    // 毎時ちょうどに、その時刻の目盛りを跳ねさせる
    float hourPopTimer_ = 1000.0f;
    float hourPopTime_ = 0.45f;
    /// 本番中でないときは-1
    int lastHour_ = -1;
    std::string hourTickSoundName_ = "clockTick";
    float hourTickSoundVolume_ = 0.5f;

    // 雷が落ちた瞬間に白く光らせる
    int lastThunderStrikeCount_ = 0;
    float lightningFlashTimer_ = 1000.0f;
    float lightningFlashTime_ = 0.35f;
    float lightningFlashStrength_ = 0.8f;

    /// falseの間は何も描かない
    bool isVisible_ = true;
    bool isGameplayVisible_ = true;
};
