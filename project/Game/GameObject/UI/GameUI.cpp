#include "pch.h"
#include "GameUI.h"
#include "EditorGui.h"
#include "Inspector.h"
#include "GameDefine.h"
#include "EnvironmentManager.h"
#include "TimeManager.h"
#include "AudioPlayer.h"
#include "UIEase.h"
#include "WeatherEffectManager.h"

using namespace FS;

namespace
{

// 印の画像で、三角の下の縦線が帯と重なる高さ
constexpr float kMarkerAnchorY = 34.0f / 48.0f;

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

    // 左上に、下に線を引いて目的を出す
    objectiveTitleText_ = std::make_unique<Text>(engine_, "Maru");
    objectiveSubText_ = std::make_unique<Text>(engine_, "Maru");
    objectiveSubText_->SetText("敵を倒して金を拾え（スコアになる）");
    objectiveMainUnderline_ = std::make_unique<Sprite>(engine_);
    objectiveSubUnderline_ = std::make_unique<Sprite>(engine_);
    for (Sprite* sprite : { objectiveMainUnderline_.get(), objectiveSubUnderline_.get() })
    {
        // 画像の細い線の高さを、指定した位置に合わせる
        sprite->SetAnchorPoint({ 0.0f, 10.5f / 16.0f });
    }

    // 画面の中央上に、始まりから終わりまでの時間の帯を出す
    timelineLine_ = std::make_unique<Sprite>(engine_);
    timelineLine_->SetScreenAnchor({ 0.5f, 0.0f });
    timelineLine_->SetAnchorPoint({ 0.5f, 0.5f });
    for (std::unique_ptr<Sprite>& icon : segmentIcons_)
    {
        icon = std::make_unique<Sprite>(engine_);
        icon->SetScreenAnchor({ 0.5f, 0.0f });
        icon->SetAnchorPoint({ 0.5f, 0.5f });
    }
    timelineMarker_ = std::make_unique<Sprite>(engine_);
    timelineMarker_->SetScreenAnchor({ 0.5f, 0.0f });
    timelineMarker_->SetAnchorPoint({ 0.5f, kMarkerAnchorY });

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
    objectiveMainUnderline_->SetTexture("objective_underline");
    objectiveSubUnderline_->SetTexture("objective_underline");
    segmentIcons_[0]->SetTexture("timeline_icon_day");
    segmentIcons_[1]->SetTexture("timeline_icon_night");
    segmentIcons_[2]->SetTexture("timeline_icon_storm");
    timelineMarker_->SetTexture("timeline_marker");
    binder_->Bind("IsVisible", &isVisible_, true);

    // 中身は遊ぶ時刻から決めるので、保存しない
    binder_->BindTextElement("ObjectiveTitleText", objectiveTitleText_.get(), false);
    binder_->BindTextElement("ObjectiveSubText", objectiveSubText_.get(), false);
    binder_->Bind("ObjectiveFadeTime", &objectiveFadeTime_, 0.6f, 0.01f, 0.01f, 5.0f);
    binder_->Bind("ObjectiveIntroTime", &objectiveIntroTime_, 0.8f, 0.01f, 0.01f, 5.0f);
    binder_->Bind("ObjectiveIntroSlide", &objectiveIntroSlide_, 60.0f, 1.0f, 0.0f, 500.0f);
    binder_->BindColor("ObjectiveIntroColor", &objectiveIntroColor_, { 1.0f, 0.35f, 0.25f, 1.0f });
    binder_->Bind("Objective_UnderlineLeftMargin", &objectiveUnderlineLeftMargin_, 8.0f, 0.5f, -200.0f, 200.0f);
    binder_->Bind("Objective_UnderlineExtension", &objectiveUnderlineExtension_, 160.0f, 1.0f, 0.0f, 1000.0f);
    binder_->Bind("Objective_UnderlineOffsetY", &objectiveUnderlineOffsetY_, 2.0f, 0.5f, -100.0f, 100.0f);
    binder_->Bind("Objective_UnderlineHeight", &objectiveUnderlineHeight_, 16.0f, 0.5f, 1.0f, 100.0f);
    binder_->BindColor("Objective_MainUnderlineColor", &objectiveMainUnderlineColor_, { 1.0f, 1.0f, 1.0f, 0.95f });
    binder_->BindColor("Objective_SubUnderlineColor", &objectiveSubUnderlineColor_, { 1.0f, 1.0f, 1.0f, 0.7f });
    binder_->BindString("MissionStartSound", missionStartSoundName_, [this](const std::string& name) { missionStartSoundName_ = name; });
    binder_->Bind("MissionStartSoundVolume", &missionStartSoundVolume_, 0.8f, 0.01f, 0.0f, 1.0f);

    binder_->Bind("Timeline_Position", &timelinePosition_, { 0.0f, 36.0f }, 1.0f);
    binder_->Bind("Timeline_Size", &timelineSize_, { 360.0f, 4.0f }, 1.0f, 0.0f, 1920.0f);
    binder_->Bind("Timeline_SegmentGap", &segmentGap_, 4.0f, 0.5f, 0.0f, 100.0f);
    binder_->Bind("Timeline_NightHour", &nightHour_, 18.0f, 0.1f, 0.0f, 24.0f);
    binder_->BindColor("Timeline_DayColor", &dayColor_, { 1.0f, 1.0f, 1.0f, 1.0f });
    binder_->BindColor("Timeline_NightColor", &nightColor_, { 1.0f, 1.0f, 1.0f, 1.0f });
    binder_->BindColor("Timeline_StormSegmentColor", &stormSegmentColor_, { 1.0f, 1.0f, 1.0f, 1.0f });
    binder_->BindColor("Timeline_TrackColor", &trackColor_, { 0.0f, 0.0f, 0.0f, 0.35f });
    binder_->Bind("Timeline_PassedAlpha", &passedAlpha_, 1.0f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Timeline_IconSize", &iconSize_, 22.0f, 0.5f, 1.0f, 200.0f);
    binder_->Bind("Timeline_IconOffsetY", &iconOffsetY_, -27.0f, 0.5f, -200.0f, 200.0f);
    binder_->BindColor("Timeline_DayIconColor", &dayIconColor_, { 1.0f, 0.72f, 0.3f, 1.0f });
    binder_->BindColor("Timeline_NightIconColor", &nightIconColor_, { 0.6f, 0.75f, 1.0f, 1.0f });
    binder_->BindColor("Timeline_StormIconColor", &stormIconColor_, { 1.0f, 0.92f, 0.35f, 1.0f });
    binder_->Bind("Timeline_InactiveIconAlpha", &inactiveIconAlpha_, 0.45f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Timeline_TickSize", &hourTickSize_, { 2.0f, 14.0f }, 0.1f, 0.0f, 100.0f);
    binder_->BindColor("Timeline_TickColor", &hourTickColor_, { 1.0f, 1.0f, 1.0f, 0.9f });
    binder_->Bind("Timeline_HourLabelFontSize", &hourLabelFontSize_, 24.0f, 0.5f, 1.0f, 200.0f);
    binder_->Bind("Timeline_HourLabelOffsetY", &hourLabelOffsetY_, 20.0f, 0.5f, -200.0f, 200.0f);
    binder_->BindColor("Timeline_HourLabelColor", &hourLabelColor_, { 1.0f, 1.0f, 1.0f, 0.6f });
    binder_->Bind("Timeline_MarkerSize", &markerSize_, { 14.0f, 20.0f }, 0.5f, 0.0f, 200.0f);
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

    // 線は文字の幅に合わせて下に引き、本番の始まりは左から伸ばす
    // 縮めると右端の消え方が変わるので、大きさとUVの範囲を同じ割合で広げる
    const float revealRatio = 1.0f - inverse * inverse;
    auto drawUnderline = [&](Sprite& underline, Text& text, const Vector4& color)
        {
            const Vector2 textPosition = *text.GetPositionPointer();
            const Vector2 textPivot = *text.GetPivotPointer();
            const Vector2 textSize = text.MeasureSize();
            const float leftX = textPosition.x - textPivot.x * textSize.x - objectiveUnderlineLeftMargin_;
            const float bottomY = textPosition.y + (1.0f - textPivot.y) * textSize.y;
            const float fullWidth = textSize.x + objectiveUnderlineLeftMargin_ + objectiveUnderlineExtension_;
            Vector4 drawColor = color;
            drawColor.w *= objectiveVisibility_;
            underline.SetScreenAnchor(*text.GetScreenAnchorPointer());
            underline.SetPosition({ leftX + slideX, bottomY + objectiveUnderlineOffsetY_ });
            underline.SetSize({ fullWidth * revealRatio, objectiveUnderlineHeight_ });
            underline.SetUVRect({ 0.0f, 0.0f, revealRatio, 1.0f });
            underline.SetColor(drawColor);
            underline.Draw();
        };
    drawUnderline(*objectiveMainUnderline_, *objectiveTitleText_, objectiveMainUnderlineColor_);
    drawUnderline(*objectiveSubUnderline_, *objectiveSubText_, objectiveSubUnderlineColor_);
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
        binder_->DrawTextElement("ObjectiveTitleText", "目的の見出し");
        binder_->DrawTextElement("ObjectiveSubText", "目的");
    }

    if (EditorGui::Section("目的と制限時間"))
    {
        binder_->Draw("ObjectiveFadeTime", "出るまで (秒)");
        binder_->Draw("ObjectiveIntroTime", "本番の始まりに強調する時間 (秒)");
        binder_->Draw("ObjectiveIntroSlide", "左から滑り込む距離");
        binder_->Draw("ObjectiveIntroColor", "強調の色");
        binder_->Draw("Objective_UnderlineLeftMargin", "線を文字の左から出す長さ");
        binder_->Draw("Objective_UnderlineExtension", "線を文字の右へ伸ばす長さ");
        binder_->Draw("Objective_UnderlineOffsetY", "線を文字の下へずらす量");
        binder_->Draw("Objective_UnderlineHeight", "線の画像の高さ");
        binder_->Draw("Objective_MainUnderlineColor", "大事な目的の線の色");
        binder_->Draw("Objective_SubUnderlineColor", "おまけの目的の線の色");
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
        binder_->Draw("Timeline_SegmentGap", "区間の境目の隙間");
        binder_->Draw("Timeline_DayColor", "昼の区間の色");
        binder_->Draw("Timeline_NightColor", "夜の区間の色");
        binder_->Draw("Timeline_StormSegmentColor", "雷雨の区間の色");
        binder_->Draw("Timeline_TrackColor", "これからの部分の色");
        binder_->Draw("Timeline_PassedAlpha", "過ぎた部分の濃さ");
        binder_->Draw("Timeline_IconSize", "区間のアイコンの大きさ");
        binder_->Draw("Timeline_IconOffsetY", "区間のアイコンを帯から上下にずらす量");
        binder_->Draw("Timeline_DayIconColor", "昼のアイコンの色");
        binder_->Draw("Timeline_NightIconColor", "夜のアイコンの色");
        binder_->Draw("Timeline_StormIconColor", "雷雨のアイコンの色");
        binder_->Draw("Timeline_InactiveIconAlpha", "今いない区間のアイコンの濃さ");
        binder_->Draw("Timeline_TickSize", "目盛りの太さと高さ");
        binder_->Draw("Timeline_TickColor", "目盛りの色");
        binder_->Draw("Timeline_HourLabelFontSize", "時刻の数字の大きさ");
        binder_->Draw("Timeline_HourLabelOffsetY", "時刻の数字を帯から下にずらす量");
        binder_->Draw("Timeline_HourLabelColor", "時刻の数字の色");
        binder_->Draw("Timeline_MarkerSize", "今の時刻の印の幅と高さ");
        binder_->Draw("Timeline_MarkerColor", "今の時刻の印の色");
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

    auto drawSegment = [&](float segmentLeftX, float segmentRightX, const Vector4& color, float alpha)
        {
            if (segmentRightX <= segmentLeftX)
            {
                return;
            }
            Vector4 drawColor = color;
            drawColor.w *= alpha;
            DrawTimelineLine(*timelineLine_, { (segmentLeftX + segmentRightX) * 0.5f, centerY },
                segmentRightX - segmentLeftX, timelineSize_.y, false, drawColor);
        };

    // 昼と夜と雷雨の区間を、これからの部分は暗く、過ぎた部分は明るく塗る
    const float nightHour = std::clamp(nightHour_, startHour_, stormHour_);
    const std::array<float, 4> boundaryHours = { startHour_, nightHour, stormHour_, endHour_ };
    const std::array<Vector4, 3> segmentColors = { dayColor_, nightColor_, stormSegmentColor_ };
    const std::array<Vector4, 3> iconColors = { dayIconColor_, nightIconColor_, stormIconColor_ };
    const float elapsedX = leftX + timelineSize_.x * elapsedRatio;
    const float halfGap = segmentGap_ * 0.5f;
    for (size_t i = 0; i < segmentIcons_.size(); ++i)
    {
        const float startRatio = toRatio(boundaryHours[i]);
        const float endRatio = toRatio(boundaryHours[i + 1]);
        if (endRatio <= startRatio)
        {
            continue;
        }
        const bool isFirstSegment = i == 0;
        const bool isLastSegment = i + 1 == segmentIcons_.size();
        const float segmentLeftX = leftX + timelineSize_.x * startRatio + (isFirstSegment ? 0.0f : halfGap);
        const float segmentRightX = leftX + timelineSize_.x * endRatio - (isLastSegment ? 0.0f : halfGap);
        drawSegment(segmentLeftX, segmentRightX, trackColor_, 1.0f);
        drawSegment(segmentLeftX, std::min(segmentRightX, elapsedX), segmentColors[i], passedAlpha_);

        // 今いる区間のアイコンだけ濃くする
        const bool isCurrent = timeOfDay >= boundaryHours[i] && (timeOfDay < boundaryHours[i + 1] || isLastSegment);
        Vector4 iconColor = iconColors[i];
        iconColor.w *= isCurrent ? 1.0f : inactiveIconAlpha_;
        Sprite& icon = *segmentIcons_[i];
        icon.SetPosition({ leftX + timelineSize_.x * (startRatio + endRatio) * 0.5f, centerY + iconOffsetY_ });
        icon.SetSize({ iconSize_, iconSize_ });
        icon.SetColor(ApplyTimelineEffects(iconColor, opacity));
        icon.Draw();
    }

    // 過ぎた時刻は数字だけ明るくし、今過ぎたばかりの時刻は少しの間さらに明るくする
    const float hourPop = GetHourPopAmount();
    for (size_t i = 0; i < hourTicks_.size(); ++i)
    {
        const int markedHour = firstMarkedHour_ + static_cast<int>(i);
        const float tickX = leftX + timelineSize_.x * toRatio(static_cast<float>(markedHour));
        const bool isPassed = timeOfDay >= static_cast<float>(markedHour);
        const float popAmount = (markedHour == lastHour_) ? hourPop : 0.0f;

        Vector4 tickColor = hourTickColor_;
        tickColor.w = std::min(tickColor.w + 0.4f * popAmount, 1.0f);
        DrawTimelineLine(*hourTicks_[i], { tickX, centerY }, hourTickSize_.y, hourTickSize_.x, true, ApplyTimelineEffects(tickColor, opacity));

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

    timelineMarker_->SetPosition({ elapsedX, centerY });
    timelineMarker_->SetSize(markerSize_);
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

void GameUI::DrawTimelineLine(Sprite& sprite, const Vector2& center, float length, float thickness, bool isVertical, const Vector4& color)
{
    // 影の付いた画像を使うと、細い線がにじんで太く見えるので、白い四角のまま描く
    sprite.SetPosition(center);
    sprite.SetSize({ length, thickness });
    sprite.SetRotation(isVertical ? Math::PI * 0.5f : 0.0f);
    sprite.SetColor(color);
    sprite.Draw();
}

Vector4 GameUI::ApplyTimelineEffects(const Vector4& color, float opacity) const
{
    Vector4 result = color + (Vector4(1.0f, 1.0f, 1.0f, color.w) - color) * GetLightningFlashAmount();
    result.w *= opacity;
    return result;
}
