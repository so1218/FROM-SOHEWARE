#include "pch.h"
#include "GameUI.h"
#include "EditorGui.h"
#include "Inspector.h"
#include "GameDefine.h"
#include "ImGuiManager.h"
#include "EnvironmentManager.h"
#include "TimeManager.h"
#include "AudioPlayer.h"
#include "UIEase.h"
#include "WeatherEffectManager.h"

using namespace FS;

namespace
{

// 時間の帯に添える小さな文字の見た目をそろえる
void StyleTimelineLabel(Text& text)
{
    text.SetScreenAnchor({ 0.5f, 0.0f });
    text.SetPivot({ 0.5f, 0.5f });
    text.SetShadow({ 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.86f }, 11.7f, 1.8f);
}

}

GameUI::GameUI(Engine* engine) : engine_(engine)
{
    binder_ = std::make_unique<FS::PropertyBinder>(engine_, "GameUI");

    // 文字の配置と見た目は、Initializeで登録して保存している値を使う
    messageText_ = std::make_unique<Text>(engine_, "Maru");

    // 左上に、四角の印をつけて目的を出す
    objectiveTitleText_ = std::make_unique<Text>(engine_, "Maru");
    objectiveSubText_ = std::make_unique<Text>(engine_, "Maru");
    objectiveSubText_->SetText("敵を倒して金を拾え（スコアになる）");
    objectiveMainBullet_ = std::make_unique<Sprite>(engine_);
    objectiveSubBullet_ = std::make_unique<Sprite>(engine_);
    for (Sprite* sprite : { objectiveMainBullet_.get(), objectiveSubBullet_.get() })
    {
        sprite->SetAnchorPoint({ 0.5f, 0.5f });
    }

    // 画面の中央上に、始まりから終わりまでの時間の帯を出す
    timelineSegment_ = std::make_unique<Sprite>(engine_);
    timelineSegment_->SetScreenAnchor({ 0.5f, 0.0f });
    timelineSegment_->SetAnchorPoint({ 0.0f, 0.5f });
    const std::array<const char*, 3> segmentNames = { "昼", "夜", "雷雨" };
    for (size_t i = 0; i < segmentLabels_.size(); ++i)
    {
        segmentLabels_[i] = std::make_unique<Text>(engine_, "Maru");
        segmentLabels_[i]->SetText(segmentNames[i]);
        StyleTimelineLabel(*segmentLabels_[i]);
    }
    timelineMarker_ = std::make_unique<Sprite>(engine_);
    timelineMarker_->SetScreenAnchor({ 0.5f, 0.0f });
    timelineMarker_->SetAnchorPoint({ 0.5f, 0.5f });

    SetObjective(17, 19, 20);
}

void GameUI::SetObjective(int startHour, int stormHour, int endHour)
{
    startHour_ = static_cast<float>(startHour);
    stormHour_ = static_cast<float>(stormHour);
    endHour_ = static_cast<float>(endHour);
    objectiveTitleText_->SetText("救助ヘリが来る" + std::to_string(endHour) + "時まで生き残れ");
    PrepareHourMarks();
}

void GameUI::PlayMissionStart()
{
    objectiveIntroTimer_ = 0.0f;
    // 音のファイルがないうちは鳴らさない
    AudioPlayer& audio = AudioPlayer::GetInstance();
    if (audio.HasSound(missionStartSoundName_))
    {
        audio.PlayUI(missionStartSoundName_, missionStartSoundVolume_);
    }
}

void GameUI::Initialize()
{
    binder_->Bind("IsVisible", &isVisible_, true);

    binder_->BindTextElement("MessageText", messageText_.get());
    // 中身は遊ぶ時刻から決めるので、保存しない
    binder_->BindTextElement("ObjectiveTitleText", objectiveTitleText_.get(), false);
    binder_->BindTextElement("ObjectiveSubText", objectiveSubText_.get(), false);
    binder_->Bind("ObjectiveFadeTime", &objectiveFadeTime_, 0.6f, 0.01f, 0.01f, 5.0f);
    binder_->Bind("ObjectiveIntroTime", &objectiveIntroTime_, 0.8f, 0.01f, 0.01f, 5.0f);
    binder_->Bind("ObjectiveIntroSlide", &objectiveIntroSlide_, 60.0f, 1.0f, 0.0f, 500.0f);
    binder_->BindColor("ObjectiveIntroColor", &objectiveIntroColor_, { 1.0f, 0.35f, 0.25f, 1.0f });
    binder_->Bind("Objective_BulletGap", &objectiveBulletGap_, 16.0f, 0.5f, -200.0f, 200.0f);
    binder_->Bind("Objective_MainBulletSize", &objectiveMainBulletSize_, 10.0f, 0.1f, 0.0f, 100.0f);
    binder_->Bind("Objective_SubBulletSize", &objectiveSubBulletSize_, 8.0f, 0.1f, 0.0f, 100.0f);
    binder_->BindColor("Objective_MainBulletColor", &objectiveMainBulletColor_, { 1.0f, 1.0f, 1.0f, 0.95f });
    binder_->BindColor("Objective_SubBulletColor", &objectiveSubBulletColor_, { 1.0f, 1.0f, 1.0f, 1.0f });
    binder_->BindString("MissionStartSound", missionStartSoundName_, [this](const std::string& name) { missionStartSoundName_ = name; });
    binder_->Bind("MissionStartSoundVolume", &missionStartSoundVolume_, 0.8f, 0.01f, 0.0f, 1.0f);

    binder_->Bind("Timeline_Position", &timelinePosition_, { 0.0f, 36.0f }, 1.0f);
    binder_->Bind("Timeline_Size", &timelineSize_, { 360.0f, 3.0f }, 1.0f, 0.0f, 1920.0f);
    binder_->Bind("Timeline_NightHour", &nightHour_, 18.0f, 0.1f, 0.0f, 24.0f);
    binder_->BindColor("Timeline_DayColor", &dayColor_, { 0.55f, 0.8f, 1.0f, 1.0f });
    binder_->BindColor("Timeline_NightColor", &nightColor_, { 0.2f, 0.3f, 0.75f, 1.0f });
    binder_->BindColor("Timeline_StormSegmentColor", &stormSegmentColor_, { 0.95f, 0.85f, 0.2f, 1.0f });
    binder_->Bind("Timeline_FutureAlpha", &futureAlpha_, 0.35f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Timeline_PassedAlpha", &passedAlpha_, 0.9f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Timeline_SegmentLabelFontSize", &segmentLabelFontSize_, 20.0f, 0.5f, 1.0f, 200.0f);
    binder_->Bind("Timeline_SegmentLabelOffsetY", &segmentLabelOffsetY_, -16.0f, 0.5f, -200.0f, 200.0f);
    binder_->BindColor("Timeline_SegmentLabelColor", &segmentLabelColor_, { 1.0f, 1.0f, 1.0f, 0.9f });
    binder_->Bind("Timeline_TickSize", &hourTickSize_, { 1.0f, 8.0f }, 0.1f, 0.0f, 100.0f);
    binder_->BindColor("Timeline_TickColor", &hourTickColor_, { 1.0f, 1.0f, 1.0f, 0.35f });
    binder_->Bind("Timeline_HourLabelFontSize", &hourLabelFontSize_, 24.0f, 0.5f, 1.0f, 200.0f);
    binder_->Bind("Timeline_HourLabelOffsetY", &hourLabelOffsetY_, 20.0f, 0.5f, -200.0f, 200.0f);
    binder_->BindColor("Timeline_HourLabelColor", &hourLabelColor_, { 1.0f, 1.0f, 1.0f, 0.6f });
    binder_->Bind("Timeline_MarkerLineSize", &markerLineSize_, { 2.0f, 14.0f }, 0.1f, 0.0f, 100.0f);
    binder_->BindColor("Timeline_MarkerColor", &markerColor_, { 1.0f, 1.0f, 1.0f, 0.95f });

    binder_->Bind("Clock_HourPopTime", &hourPopTime_, 0.45f, 0.01f, 0.01f, 5.0f);
    binder_->BindString("Clock_HourTickSound", hourTickSoundName_, [this](const std::string& name) { hourTickSoundName_ = name; });
    binder_->Bind("Clock_HourTickSoundVolume", &hourTickSoundVolume_, 0.5f, 0.01f, 0.0f, 1.0f);

    binder_->Bind("Lightning_FlashTime", &lightningFlashTime_, 0.35f, 0.01f, 0.01f, 3.0f);
    binder_->Bind("Lightning_FlashStrength", &lightningFlashStrength_, 0.8f, 0.01f, 0.0f, 1.0f);
}

void GameUI::Update()
{
    const float unscaledDeltaTime = TimeManager::GetInstance().GetUnscaledDeltaTime();
    objectiveIntroTimer_ += unscaledDeltaTime;
    hourPopTimer_ += unscaledDeltaTime;
    lightningFlashTimer_ += unscaledDeltaTime;

    const float fadeStep = unscaledDeltaTime / std::max(objectiveFadeTime_, 0.001f);
    objectiveVisibility_ = isObjectiveVisible_
        ? std::min(objectiveVisibility_ + fadeStep, 1.0f)
        : std::max(objectiveVisibility_ - fadeStep, 0.0f);

    // ゲームの中の時刻で、0~24時
    const float timeOfDay = EnvironmentManager::GetInstance().GetTimeOfDay();
    UpdateTimelineEvents(timeOfDay);
}

void GameUI::Draw()
{
    if (!isVisible_) return;

    // カメラの操作説明なので、エディター表示のときだけ出す
    if (ImGuiManager::IsGuiVisible())
    {
        messageText_->Draw();
    }

    if (!isGameplayVisible_) return;

    const float timeOfDay = EnvironmentManager::GetInstance().GetTimeOfDay();
    DrawTimeline(timeOfDay);
    DrawObjective();
}

void GameUI::DrawObjective()
{
    if (objectiveVisibility_ <= 0.0f)
    {
        return;
    }

    // 本番の始まりは、左から滑り込みながら強調の色から元の色へ戻す
    const float introRatio = std::clamp(objectiveIntroTimer_ / std::max(objectiveIntroTime_, 0.001f), 0.0f, 1.0f);
    const float inverse = 1.0f - introRatio;
    const float slideX = -objectiveIntroSlide_ * inverse * inverse * inverse;
    const float flash = inverse * inverse;

    // 描くときだけ位置と色を変え、描いたら保存している値に戻す
    for (Text* text : { objectiveTitleText_.get(), objectiveSubText_.get() })
    {
        const Vector2 basePosition = *text->GetPositionPointer();
        const Vector4 baseColor = *text->GetColorPointer();
        text->SetPosition({ basePosition.x + slideX, basePosition.y });
        text->SetColor(baseColor + (objectiveIntroColor_ - baseColor) * flash);
        text->SetOpacity(objectiveVisibility_);
        text->Draw();
        text->SetPosition(basePosition);
        text->SetColor(baseColor);
    }

    // 四角の印は、それぞれの文字の左に置く
    auto drawBullet = [&](Sprite& bullet, Text& text, float size, const Vector4& color)
        {
            const Vector2 textPosition = *text.GetPositionPointer();
            Vector4 drawColor = color;
            drawColor.w *= objectiveVisibility_;
            bullet.SetScreenAnchor(*text.GetScreenAnchorPointer());
            bullet.SetPosition({ textPosition.x + slideX - objectiveBulletGap_, textPosition.y });
            bullet.SetSize({ size, size });
            bullet.SetColor(drawColor);
            bullet.Draw();
        };
    drawBullet(*objectiveMainBullet_, *objectiveTitleText_, objectiveMainBulletSize_, objectiveMainBulletColor_);
    drawBullet(*objectiveSubBullet_, *objectiveSubText_, objectiveSubBulletSize_, objectiveSubBulletColor_);
}

void GameUI::DebugGui()
{
    if (!Inspector::Begin(GameInspectorCategory::kUI, "ゲーム中の表示", binder_.get()))
    {
        return;
    }
    binder_->Draw("IsVisible", "表示する");

    if (EditorGui::Section("文字", ImGuiTreeNodeFlags_DefaultOpen))
    {
        binder_->DrawTextElement("MessageText", "メッセージ");
        binder_->DrawTextElement("ObjectiveTitleText", "目的の見出し");
        binder_->DrawTextElement("ObjectiveSubText", "目的");
    }

    if (EditorGui::Section("目的と制限時間"))
    {
        binder_->Draw("ObjectiveFadeTime", "出るまで (秒)");
        binder_->Draw("ObjectiveIntroTime", "本番の始まりに強調する時間 (秒)");
        binder_->Draw("ObjectiveIntroSlide", "左から滑り込む距離");
        binder_->Draw("ObjectiveIntroColor", "強調の色");
        binder_->Draw("Objective_BulletGap", "四角の印を文字から左にずらす量");
        binder_->Draw("Objective_MainBulletSize", "大事な目的の印の大きさ");
        binder_->Draw("Objective_SubBulletSize", "おまけの目的の印の大きさ");
        binder_->Draw("Objective_MainBulletColor", "大事な目的の印の色");
        binder_->Draw("Objective_SubBulletColor", "おまけの目的の印の色");
        binder_->Draw("MissionStartSound", "始まりの音");
        binder_->Draw("MissionStartSoundVolume", "始まりの音の大きさ");
        if (ImGui::Button("本番の始まりを試す"))
        {
            PlayMissionStart();
        }
    }

    if (EditorGui::Section("画面の上の時間の帯"))
    {
        binder_->Draw("Timeline_Position", "帯の位置 (画面の中央上から)");
        binder_->Draw("Timeline_Size", "帯の長さと太さ");
        binder_->Draw("Timeline_NightHour", "夜になる時刻");
        binder_->Draw("Timeline_DayColor", "昼の区間の色");
        binder_->Draw("Timeline_NightColor", "夜の区間の色");
        binder_->Draw("Timeline_StormSegmentColor", "雷雨の区間の色");
        binder_->Draw("Timeline_FutureAlpha", "これからの部分の濃さ");
        binder_->Draw("Timeline_PassedAlpha", "過ぎた部分の濃さ");
        binder_->Draw("Timeline_SegmentLabelFontSize", "区間の名前の大きさ");
        binder_->Draw("Timeline_SegmentLabelOffsetY", "区間の名前を帯から上下にずらす量");
        binder_->Draw("Timeline_SegmentLabelColor", "区間の名前の色");
        binder_->Draw("Timeline_TickSize", "目盛りの太さと高さ");
        binder_->Draw("Timeline_TickColor", "まだ来ていない目盛りの色");
        binder_->Draw("Timeline_HourLabelFontSize", "時刻の数字の大きさ");
        binder_->Draw("Timeline_HourLabelOffsetY", "時刻の数字を帯から下にずらす量");
        binder_->Draw("Timeline_HourLabelColor", "時刻の数字の色");
        binder_->Draw("Timeline_MarkerLineSize", "今の時刻の縦線の太さと高さ");
        binder_->Draw("Timeline_MarkerColor", "今の時刻の縦線の色");
    }

    if (EditorGui::Section("毎時の目盛りの跳ね"))
    {
        binder_->Draw("Clock_HourPopTime", "毎時ちょうどに跳ねる時間 (秒)");
        binder_->Draw("Clock_HourTickSound", "毎時の音");
        binder_->Draw("Clock_HourTickSoundVolume", "毎時の音の大きさ");
        if (ImGui::Button("毎時の跳ねを試す"))
        {
            hourPopTimer_ = 0.0f;
        }
    }

    if (EditorGui::Section("雷の光"))
    {
        binder_->Draw("Lightning_FlashTime", "光っている時間 (秒)");
        binder_->Draw("Lightning_FlashStrength", "光の強さ");
        if (ImGui::Button("雷の光を試す"))
        {
            lightningFlashTimer_ = 0.0f;
        }
    }

    Inspector::End();
}

void GameUI::PrepareHourMarks()
{
    firstMarkedHour_ = static_cast<int>(std::ceil(startHour_));
    const int lastMarkedHour = static_cast<int>(std::floor(endHour_));
    const size_t markCount = static_cast<size_t>(std::max(lastMarkedHour - firstMarkedHour_ + 1, 0));

    while (hourTicks_.size() < markCount)
    {
        auto tick = std::make_unique<Sprite>(engine_);
        tick->SetScreenAnchor({ 0.5f, 0.0f });
        tick->SetAnchorPoint({ 0.5f, 0.5f });
        hourTicks_.push_back(std::move(tick));
    }
    while (hourLabels_.size() < markCount)
    {
        auto label = std::make_unique<Text>(engine_, "Maru");
        StyleTimelineLabel(*label);
        hourLabels_.push_back(std::move(label));
    }
    hourTicks_.resize(markCount);
    hourLabels_.resize(markCount);

    for (size_t i = 0; i < markCount; ++i)
    {
        hourLabels_[i]->SetText(std::to_string(firstMarkedHour_ + static_cast<int>(i)));
    }
}

void GameUI::UpdateTimelineEvents(float timeOfDay)
{
    const bool isMissionRunning = isGameplayVisible_ && isObjectiveVisible_;
    if (isMissionRunning)
    {
        const int currentHour = static_cast<int>(std::floor(timeOfDay));
        if (lastHour_ >= 0 && currentHour != lastHour_)
        {
            hourPopTimer_ = 0.0f;
            PlayUISound(hourTickSoundName_, hourTickSoundVolume_);
        }
        lastHour_ = currentHour;
    }
    else
    {
        lastHour_ = -1;
    }

    // 雷の数が増えた瞬間だけ光らせる
    if (weatherEffect_)
    {
        const int strikeCount = weatherEffect_->GetThunderStrikeCount();
        if (strikeCount != lastThunderStrikeCount_ && isMissionRunning)
        {
            lightningFlashTimer_ = 0.0f;
        }
        lastThunderStrikeCount_ = strikeCount;
    }
}

void GameUI::DrawTimeline(float timeOfDay)
{
    if (objectiveVisibility_ <= 0.0f)
    {
        return;
    }

    const float opacity = objectiveVisibility_;
    const float totalHours = std::max(endHour_ - startHour_, 0.001f);
    const float elapsedRatio = std::clamp((timeOfDay - startHour_) / totalHours, 0.0f, 1.0f);
    const float leftX = timelinePosition_.x - timelineSize_.x * 0.5f;
    const float centerY = timelinePosition_.y;
    auto toRatio = [&](float hour) { return std::clamp((hour - startHour_) / totalHours, 0.0f, 1.0f); };

    auto drawSegment = [&](float startRatio, float endRatio, const Vector4& color, float alpha)
        {
            if (endRatio <= startRatio)
            {
                return;
            }
            Vector4 drawColor = color;
            drawColor.w *= alpha;
            timelineSegment_->SetPosition({ leftX + timelineSize_.x * startRatio, centerY });
            timelineSegment_->SetSize({ timelineSize_.x * (endRatio - startRatio), timelineSize_.y });
            timelineSegment_->SetColor(ApplyTimelineEffects(drawColor, opacity));
            timelineSegment_->Draw();
        };

    // 昼と夜と雷雨の区間を、これからの部分は薄く、過ぎた部分は濃く塗る
    const float nightHour = std::clamp(nightHour_, startHour_, stormHour_);
    const std::array<float, 4> boundaryHours = { startHour_, nightHour, stormHour_, endHour_ };
    const std::array<Vector4, 3> segmentColors = { dayColor_, nightColor_, stormSegmentColor_ };
    for (size_t i = 0; i < segmentLabels_.size(); ++i)
    {
        const float startRatio = toRatio(boundaryHours[i]);
        const float endRatio = toRatio(boundaryHours[i + 1]);
        drawSegment(startRatio, endRatio, segmentColors[i], futureAlpha_);
        drawSegment(startRatio, std::min(endRatio, elapsedRatio), segmentColors[i], passedAlpha_);

        if (endRatio <= startRatio)
        {
            continue;
        }
        // 今いる区間の名前だけ明るくする
        const bool isLastSegment = i + 1 == segmentLabels_.size();
        const bool isCurrent = timeOfDay >= boundaryHours[i] && (timeOfDay < boundaryHours[i + 1] || isLastSegment);
        Vector4 labelColor = segmentLabelColor_;
        labelColor.w *= isCurrent ? 1.0f : 0.55f;
        Text& label = *segmentLabels_[i];
        label.SetPosition({ leftX + timelineSize_.x * (startRatio + endRatio) * 0.5f, centerY + segmentLabelOffsetY_ });
        label.SetFontSize(segmentLabelFontSize_);
        label.SetColor(ApplyTimelineEffects(labelColor, 1.0f));
        label.SetOpacity(opacity);
        label.Draw();
    }

    // 過ぎた時刻は明るくし、今過ぎたばかりの時刻だけ少しの間さらに明るくする
    const float hourPop = GetHourPopAmount();
    for (size_t i = 0; i < hourTicks_.size(); ++i)
    {
        const int markedHour = firstMarkedHour_ + static_cast<int>(i);
        const float tickX = leftX + timelineSize_.x * toRatio(static_cast<float>(markedHour));
        const bool isPassed = timeOfDay >= static_cast<float>(markedHour);
        const float popAmount = (markedHour == lastHour_) ? hourPop : 0.0f;

        Vector4 tickColor = isPassed ? Vector4(1.0f, 1.0f, 1.0f, 0.9f) : hourTickColor_;
        tickColor.w = std::min(tickColor.w + 0.4f * popAmount, 1.0f);
        Sprite& tick = *hourTicks_[i];
        tick.SetPosition({ tickX, centerY });
        tick.SetSize(hourTickSize_);
        tick.SetColor(ApplyTimelineEffects(tickColor, opacity));
        tick.Draw();

        Vector4 labelColor = hourLabelColor_;
        labelColor.w *= isPassed ? 1.0f : 0.6f;
        labelColor.w = std::min(labelColor.w + 0.4f * popAmount, 1.0f);
        Text& label = *hourLabels_[i];
        label.SetPosition({ tickX, centerY + hourLabelOffsetY_ });
        label.SetFontSize(hourLabelFontSize_);
        label.SetColor(labelColor);
        label.SetOpacity(opacity);
        label.Draw();
    }

    timelineMarker_->SetPosition({ leftX + timelineSize_.x * elapsedRatio, centerY });
    timelineMarker_->SetSize(markerLineSize_);
    timelineMarker_->SetColor(ApplyTimelineEffects(markerColor_, opacity));
    timelineMarker_->Draw();
}

void GameUI::PlayUISound(const std::string& soundName, float volume) const
{
    AudioPlayer& audio = AudioPlayer::GetInstance();
    if (!soundName.empty() && audio.HasSound(soundName))
    {
        audio.PlayUI(soundName, volume);
    }
}

float GameUI::GetLightningFlashAmount() const
{
    const float remaining = 1.0f - UIEase::Ratio(lightningFlashTimer_, lightningFlashTime_);
    return remaining * remaining * lightningFlashStrength_;
}

float GameUI::GetHourPopAmount() const
{
    const float remaining = 1.0f - UIEase::Ratio(hourPopTimer_, hourPopTime_);
    return remaining * remaining;
}

Vector4 GameUI::ApplyTimelineEffects(const Vector4& color, float opacity) const
{
    Vector4 result = color + (Vector4(1.0f, 1.0f, 1.0f, color.w) - color) * GetLightningFlashAmount();
    result.w *= opacity;
    return result;
}
