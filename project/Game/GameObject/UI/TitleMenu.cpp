#include "pch.h"
#include "TitleMenu.h"
#include "EditorGui.h"
#include "Inspector.h"
#include "GameDefine.h"
#include "TimeManager.h"
#include "AudioPlayer.h"
#include "GameInput.h"
#include "StageCatalog.h"
#include "GameRecords.h"
#include "UISound.h"

using namespace FS;

TitleMenu::TitleMenu(Engine* engine)
    : engine_(engine)
{
    binder_ = std::make_unique<PropertyBinder>(engine_, "TitleMenu");

    // 文字の中身と配置と見た目は、Initializeで登録して保存している値を使う
    titleText_ = std::make_unique<Text>(engine_, "Title");
    subtitleText_ = std::make_unique<Text>(engine_, "Title");
    startText_ = std::make_unique<Text>(engine_, "Maru");
    stageText_ = std::make_unique<Text>(engine_, "Maru");
    stageLabelText_ = std::make_unique<Text>(engine_, "Maru");

    // 最高記録は、お金の絵と金額をまとめて中央にそろえる
    bestText_ = std::make_unique<Text>(engine_, "Title");
    bestIcon_ = std::make_unique<Sprite>(engine_);
    bestIcon_->SetTexture("money_coin");
    bestIcon_->SetScreenAnchor({ 0.5f, 0.5f });
    bestIcon_->SetAnchorPoint({ 0.5f, 0.5f });
    bestIcon_->SetLayerOrder(31);

    startIcon_ = std::make_unique<Sprite>(engine_);
    startIcon_->SetAnchorPoint({ 0.5f, 0.5f });
    startIcon_->SetLayerOrder(31);

    for (std::unique_ptr<Sprite>* icon : { &stageLeftIcon_, &stageRightIcon_ })
    {
        *icon = std::make_unique<Sprite>(engine_);
        (*icon)->SetScreenAnchor({ 0.5f, 0.5f });
        (*icon)->SetAnchorPoint({ 0.5f, 0.5f });
        (*icon)->SetLayerOrder(31);
    }

    padHintIcon_ = std::make_unique<Sprite>(engine_);
    padHintIcon_->SetTexture("controller_xboxseries");
    padHintIcon_->SetScreenAnchor({ 1.0f, 0.0f });
    padHintIcon_->SetAnchorPoint({ 1.0f, 0.5f });
    padHintIcon_->SetLayerOrder(31);

    padHintText_ = std::make_unique<Text>(engine_, "Maru");

    blackScreen_ = std::make_unique<Sprite>(engine_);
    blackScreen_->SetScreenAnchor({ 0.0f, 0.0f });
    blackScreen_->SetAnchorPoint({ 0.0f, 0.0f });
    blackScreen_->SetLayerOrder(30);
}

void TitleMenu::Initialize()
{
    binder_->BindTextElement("TitleText", titleText_.get());
    binder_->BindTextElement("SubtitleText", subtitleText_.get());
    binder_->BindTextElement("StartText", startText_.get());
    binder_->BindString("StartPrefix", "PRESS", [this](const std::string& text) { startPrefix_ = text; });
    binder_->BindString("StartSuffix", "TO START", [this](const std::string& text) { startSuffix_ = text; });
    binder_->Bind("StartIconSize", &startIconSize_, 40.0f, 0.5f, 4.0f, 200.0f);
    binder_->Bind("StartIconGap", &startIconGap_, 14.0f, 0.5f, -50.0f, 100.0f);
    binder_->Bind("StartIconOffsetY", &startIconOffsetY_, 0.0f, 0.5f, -100.0f, 100.0f);
    binder_->BindTextElement("StageText", stageText_.get(), false);
    binder_->BindTextElement("BestText", bestText_.get(), false);
    binder_->BindString("BestFormat", "{}", [this](const std::string& format) { bestFormat_ = format; });
    binder_->Bind("BestIconSize", &bestIconSize_, 28.0f, 0.5f, 4.0f, 200.0f);
    binder_->Bind("BestIconGap", &bestIconGap_, 8.0f, 0.5f, -50.0f, 100.0f);
    binder_->Bind("BestIconOffsetY", &bestIconOffsetY_, 0.0f, 0.5f, -100.0f, 100.0f);
    binder_->BindTextElement("StageLabelText", stageLabelText_.get());
    binder_->Bind("StageLabelOpacity", &stageLabelOpacity_, 0.6f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("StageArrowSize", &stageArrowSize_, 36.0f, 0.5f, 1.0f, 300.0f);
    binder_->Bind("StageArrowGap", &stageArrowGap_, 28.0f, 0.5f, -100.0f, 300.0f);
    binder_->Bind("StageArrowBobDistance", &stageArrowBobDistance_, 5.0f, 0.1f, 0.0f, 100.0f);
    binder_->Bind("StageArrowBobSpeed", &stageArrowBobSpeed_, 3.0f, 0.05f, 0.0f, 20.0f);

    // ステージごとの名前と色はImGuiで決める
    const std::vector<StageDefinition>& stages = StageCatalog::GetStages();
    for (int stageIndex = 0; stageIndex < static_cast<int>(stages.size()); ++stageIndex)
    {
        const std::string& settingsName = stages[stageIndex].settingsName;
        StageAppearance& appearance = StageCatalog::GetAppearance(stageIndex);
        binder_->BindString("StageName_" + settingsName, stages[stageIndex].displayName,
            [&appearance](const std::string& name) { appearance.name = name; });
        binder_->BindColor("StageColor_" + settingsName, &appearance.color, { 1.0f, 1.0f, 1.0f, 1.0f });
    }
    binder_->BindTextElement("PadHintText", padHintText_.get());
    binder_->Bind("PadHintIconPos", &padHintIcon_->GetPosition(), { -40.0f, 50.0f }, 1.0f);
    binder_->Bind("PadHintIconSize", &padHintIcon_->GetSize(), { 52.0f, 52.0f }, 1.0f);

    binder_->Bind("FadeInTime", &fadeInTime_, 2.0f, 0.05f, 0.0f, 10.0f);
    binder_->Bind("TextFadeInDelay", &textFadeInDelay_, 1.0f, 0.05f, 0.0f, 10.0f);
    binder_->Bind("TextFadeTime", &textFadeTime_, 1.0f, 0.05f, 0.01f, 10.0f);
    binder_->Bind("FadeOutTime", &fadeOutTime_, 0.6f, 0.05f, 0.01f, 10.0f);
    binder_->Bind("BlinkSpeed", &blinkSpeed_, 2.5f, 0.05f, 0.0f, 20.0f);
    binder_->Bind("BlinkMinOpacity", &blinkMinOpacity_, 0.35f, 0.01f, 0.0f, 1.0f);
}

void TitleMenu::Update()
{
    phaseTimer_ += TimeManager::GetInstance().GetDeltaTime();
    arrowTimer_ += TimeManager::GetInstance().GetDeltaTime();

    switch (phase_)
    {
    case Phase::FadeIn:
        if (phaseTimer_ >= textFadeInDelay_ + textFadeTime_ || IsConfirmTriggered())
        {
            phase_ = Phase::Waiting;
            phaseTimer_ = 0.0f;
        }
        break;

    case Phase::Waiting:
        if (IsConfirmTriggered())
        {
            UISound::PlayConfirm();
            phase_ = Phase::Started;
            phaseTimer_ = 0.0f;
            break;
        }
        UpdateStageSelect(TimeManager::GetInstance().GetDeltaTime());
        break;

    case Phase::Started:
        break;
    }
}

bool TitleMenu::IsConfirmTriggered() const
{
    if (!isInputEnabled_)
    {
        return false;
    }

    return GameInput::IsTriggered(GameAction::Confirm);
}

void TitleMenu::UpdateStageSelect(float deltaTime)
{
    // 一度選び直したら、シーンを作り直すまで受け付けない
    if (!isInputEnabled_ || isStageChangeRequested_ || StageCatalog::GetStages().size() < 2)
    {
        return;
    }

    const float horizontal = GameInput::GetMenuHorizontal();
    const bool isLeft = leftRepeat_.Update((std::max)(-horizontal, 0.0f), deltaTime);
    const bool isRight = rightRepeat_.Update((std::max)(horizontal, 0.0f), deltaTime);
    const int move = (isRight ? 1 : 0) - (isLeft ? 1 : 0);
    if (move == 0)
    {
        return;
    }

    UISound::PlayCursor();
    StageCatalog::Select(StageCatalog::GetSelectedIndex() + move);
    isStageChangeRequested_ = true;
}

bool TitleMenu::TakeStageChangeRequest()
{
    const bool isRequested = isStageChangeRequested_;
    isStageChangeRequested_ = false;
    return isRequested;
}

void TitleMenu::SkipFadeIn()
{
    phase_ = Phase::Waiting;
    phaseTimer_ = 0.0f;
}

void TitleMenu::Skip()
{
    phase_ = Phase::Started;
    phaseTimer_ = fadeOutTime_;
}

void TitleMenu::Restart()
{
    phase_ = Phase::FadeIn;
    phaseTimer_ = 0.0f;
}

void TitleMenu::Draw()
{
    float blackOpacity = 0.0f;
    float textOpacity = 1.0f;
    float startOpacity = 1.0f;

    switch (phase_)
    {
    case Phase::FadeIn:
        blackOpacity = fadeInTime_ > 0.0f ? 1.0f - std::min(phaseTimer_ / fadeInTime_, 1.0f) : 0.0f;
        textOpacity = std::clamp((phaseTimer_ - textFadeInDelay_) / textFadeTime_, 0.0f, 1.0f);
        startOpacity = textOpacity;
        break;

    case Phase::Waiting:
    {
        const float blink = std::cos(phaseTimer_ * blinkSpeed_) * 0.5f + 0.5f;
        startOpacity = blinkMinOpacity_ + (1.0f - blinkMinOpacity_) * blink;
        break;
    }

    case Phase::Started:
        textOpacity = 1.0f - std::min(phaseTimer_ / fadeOutTime_, 1.0f);
        startOpacity = textOpacity;
        break;
    }

    if (blackOpacity > 0.0f)
    {
        blackScreen_->SetSize({ Engine::GetUIWidth(), Engine::GetUIHeight() });
        blackScreen_->SetColor(Vector4(0.0f, 0.0f, 0.0f, blackOpacity));
        blackScreen_->Draw();
    }

    titleText_->SetOpacity(textOpacity);
    titleText_->Draw();
    subtitleText_->SetOpacity(textOpacity);
    subtitleText_->Draw();
    DrawStartPrompt(startOpacity);

    // ステージが2つ以上あるときだけ、左右で選べることを見せる
    if (StageCatalog::GetStages().size() >= 2)
    {
        DrawStageSelect(textOpacity);
    }

    DrawBestRecord(textOpacity);

    padHintIcon_->SetColor(Vector4(1.0f, 1.0f, 1.0f, textOpacity));
    padHintIcon_->Draw();
    padHintText_->SetOpacity(textOpacity);
    padHintText_->Draw();
}

void TitleMenu::DrawStartPrompt(float opacity)
{
    // 最後に触った方の決定のボタンを出す
    startIcon_->SetTexture(GameInput::IsUsingController() ? "xbox_button_a" : "keyboard_space");

    // 同じ見た目の文字で前と後ろを描くので、保存している中身と位置は最後に戻す
    const std::string savedText = startText_->GetText();
    const Vector2 basePosition = *startText_->GetPositionPointer();

    startText_->SetText(startPrefix_);
    const float prefixWidth = startPrefix_.empty() ? 0.0f : startText_->MeasureSize().x;
    startText_->SetText(startSuffix_);
    const float suffixWidth = startSuffix_.empty() ? 0.0f : startText_->MeasureSize().x;
    const float prefixGap = startPrefix_.empty() ? 0.0f : startIconGap_;
    const float suffixGap = startSuffix_.empty() ? 0.0f : startIconGap_;

    // 保存している文字の位置を、文字と絵のまとまりの中心として使う
    const float totalWidth = prefixWidth + prefixGap + startIconSize_ + suffixGap + suffixWidth;
    const float groupLeft = basePosition.x - totalWidth * 0.5f;
    const float iconCenterX = groupLeft + prefixWidth + prefixGap + startIconSize_ * 0.5f;

    startText_->SetOpacity(opacity);
    if (!startPrefix_.empty())
    {
        startText_->SetText(startPrefix_);
        startText_->SetPosition({ groupLeft + prefixWidth * 0.5f, basePosition.y });
        startText_->Draw();
    }

    startIcon_->SetScreenAnchor(*startText_->GetScreenAnchorPointer());
    startIcon_->SetPosition({ iconCenterX, basePosition.y + startIconOffsetY_ });
    startIcon_->SetSize({ startIconSize_, startIconSize_ });
    startIcon_->SetColor(Vector4(1.0f, 1.0f, 1.0f, opacity));
    startIcon_->Draw();

    if (!startSuffix_.empty())
    {
        startText_->SetText(startSuffix_);
        startText_->SetPosition({ iconCenterX + startIconSize_ * 0.5f + suffixGap + suffixWidth * 0.5f, basePosition.y });
        startText_->Draw();
    }

    startText_->SetText(savedText);
    startText_->SetPosition(basePosition);
}

void TitleMenu::DrawBestRecord(float opacity)
{
    // まだ記録がなければ数字の代わりに線を出す
    const int bestMoney = GameRecords::GetBestMoney(StageCatalog::GetSelectedStage().settingsName);
    const std::string value = bestMoney > 0 ? std::to_string(bestMoney) : "---";
    std::string text = bestFormat_;
    const size_t placeholder = text.find("{}");
    if (placeholder != std::string::npos)
    {
        text.replace(placeholder, 2, value);
    }
    bestText_->SetText(text);

    // 保存している文字の位置を、絵と文字のまとまりの中心として使う
    const Vector2 basePosition = *bestText_->GetPositionPointer();
    const float textWidth = bestText_->MeasureSize().x;
    const float groupLeft = basePosition.x - (bestIconSize_ + bestIconGap_ + textWidth) * 0.5f;

    bestIcon_->SetPosition({ groupLeft + bestIconSize_ * 0.5f, basePosition.y + bestIconOffsetY_ });
    bestIcon_->SetSize({ bestIconSize_, bestIconSize_ });
    Vector4 iconColor = { 1.0f, 1.0f, 1.0f, 1.0f };
    const std::any savedColor = ParameterStore::GetInstance().GetAnyValue({ "PlayerHud" }, "Money_IconColor");
    if (const Vector4* color = std::any_cast<Vector4>(&savedColor))
    {
        iconColor = *color;
    }
    iconColor.w *= opacity;
    bestIcon_->SetColor(iconColor);
    bestIcon_->Draw();

    bestText_->SetPosition({ groupLeft + bestIconSize_ + bestIconGap_ + textWidth * 0.5f, basePosition.y });
    bestText_->SetOpacity(opacity);
    bestText_->Draw();
    bestText_->SetPosition(basePosition);
}

void TitleMenu::DrawStageSelect(float opacity)
{

    stageLabelText_->SetOpacity(opacity * stageLabelOpacity_);
    stageLabelText_->Draw();

    const StageAppearance& appearance = StageCatalog::GetSelectedAppearance();
    stageText_->SetText(appearance.name);
    stageText_->SetColor(appearance.color);
    stageText_->SetOpacity(opacity);
    stageText_->Draw();

    // 最後に触った方のボタンを出し、外へ向かってゆっくり揺らす
    const bool isUsingController = GameInput::IsUsingController();
    stageLeftIcon_->SetTexture(isUsingController ? "dpad_left" : "keyboard_a");
    stageRightIcon_->SetTexture(isUsingController ? "dpad_right" : "keyboard_d");

    const float bob = (std::sin(arrowTimer_ * stageArrowBobSpeed_) * 0.5f + 0.5f) * stageArrowBobDistance_;
    const float halfNameWidth = stageText_->MeasureSize().x * 0.5f;
    const float iconCenterX = halfNameWidth + stageArrowGap_ + stageArrowSize_ * 0.5f + bob;
    const Vector2& namePosition = *stageText_->GetPositionPointer();

    stageLeftIcon_->SetPosition({ namePosition.x - iconCenterX, namePosition.y });
    stageRightIcon_->SetPosition({ namePosition.x + iconCenterX, namePosition.y });
    for (Sprite* icon : { stageLeftIcon_.get(), stageRightIcon_.get() })
    {
        icon->SetSize({ stageArrowSize_, stageArrowSize_ });
        icon->SetColor(Vector4(1.0f, 1.0f, 1.0f, opacity));
        icon->Draw();
    }
}

void TitleMenu::DebugGui()
{
    if (!Inspector::Begin(GameInspectorCategory::kUI, "タイトル画面", binder_.get()))
    {
        return;
    }

    binder_->DrawTextElement("TitleText", "タイトル");
    binder_->DrawTextElement("SubtitleText", "サブタイトル");

    if (EditorGui::Section("START GAME"))
    {
        binder_->Draw("StartPrefix", "絵の前の文字");
        binder_->Draw("StartSuffix", "絵の後ろの文字");
        binder_->DrawTextElement("StartText", "文字の見た目 (中身は使わず、前後の文字を出す)");
        binder_->Draw("StartIconSize", "決定のボタンの絵の大きさ");
        binder_->Draw("StartIconGap", "絵と前後の文字の間");
        binder_->Draw("StartIconOffsetY", "絵の上下のずれ");
    }

    if (EditorGui::Section("ステージを選ぶ"))
    {
        binder_->DrawTextElement("StageLabelText", "見出し (STAGE)");
        binder_->Draw("StageLabelOpacity", "見出しの濃さ");
        binder_->DrawTextElement("StageText", "ステージ名 (中身は選んでいるステージから作る)");
        for (const StageDefinition& stage : StageCatalog::GetStages())
        {
            binder_->Draw("StageName_" + stage.settingsName, stage.settingsName + " の名前");
            binder_->Draw("StageColor_" + stage.settingsName, stage.settingsName + " の名前の色");
        }
        binder_->Draw("StageArrowSize", "左右のボタンの絵の大きさ");
        binder_->Draw("StageArrowGap", "ステージ名から絵までの間");
        binder_->Draw("StageArrowBobDistance", "絵を揺らす幅");
        binder_->Draw("StageArrowBobSpeed", "絵を揺らす速さ");
    }

    if (EditorGui::Section("最高記録"))
    {
        binder_->Draw("BestText_FontSize", "金額の大きさ");
        binder_->Draw("BestText_Pos", "位置 (お金の絵と金額をまとめた中心)");
        binder_->DrawTextElement("BestText", "金額のそのほかの設定");
        binder_->Draw("BestFormat", "書式 ({} に金額が入る)");
        binder_->Draw("BestIconSize", "お金の絵の大きさ");
        binder_->Draw("BestIconGap", "お金の絵と金額の間");
        binder_->Draw("BestIconOffsetY", "お金の絵の上下のずれ");
    }

    if (EditorGui::Section("パッドをすすめる表示"))
    {
        binder_->DrawTextElement("PadHintText", "文字");
        binder_->Draw("PadHintIconPos", "パッドの絵の位置 (右上から)");
        binder_->Draw("PadHintIconSize", "パッドの絵の大きさ");
    }

    if (EditorGui::Section("出方と消え方"))
    {
        binder_->Draw("FadeInTime", "黒い画面が明けるまで (秒)");
        binder_->Draw("TextFadeInDelay", "文字が出始めるまで (秒)");
        binder_->Draw("TextFadeTime", "文字が出きるまで (秒)");
        binder_->Draw("FadeOutTime", "決めてから文字が消えるまで (秒)");
        binder_->Draw("BlinkSpeed", "点滅の速さ");
        binder_->Draw("BlinkMinOpacity", "点滅で一番薄いときの濃さ");
    }

    Inspector::End();
}
