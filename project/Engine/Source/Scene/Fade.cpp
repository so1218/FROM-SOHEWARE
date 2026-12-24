#include "pch.h"
#include "Fade.h"
#include "Inspector.h"
#include "EditorGui.h"
#include "Sprite.h"
#include "PropertyBinder.h"
#include "TimeManager.h"

namespace FS
{

Fade::Fade(Engine* engine)
{
    engine_ = engine;

    sprite_ = std::make_unique<Sprite>(engine_);
}

Fade::~Fade() = default;

void Fade::Initialize()
{
    spriteSize_ = { Engine::GetUIWidth(), Engine::GetUIHeight() };

    sprite_->SetPosition(spritePosition_);
    sprite_->SetSize(spriteSize_);
    sprite_->SetColor(0x000000FF);
    sprite_->SetLayerOrder(9999);

    sprite_->SetVisible(false);
    sprite_->SetDissolveTexture("noise_39");

    binder_ = std::make_unique<PropertyBinder>(engine_, "Fade");

    binder_->Bind("duration_", &duration_, 1.0f);
    binder_->Bind("Enable Alpha Fade", &useAlphaFade_, true);
    binder_->Bind("Enable Dissolve", &useDissolve_, false);
    binder_->Bind("Dissolve Edge Width", &edgeWidth_, 0.04f);
    binder_->Bind("Dissolve Intensity", &edgeIntensity_, 2.0f);
    binder_->BindColor("Dissolve Color", &edgeColor_, { 1.0f, 1.0f, 1.0f });
}

void Fade::Update()
{
    if (status_ == Status::None)
    {
        sprite_->SetVisible(false);
        return;
    }

    sprite_->SetVisible(true);

    // ポーズやスローで時間の速さが変わっても、フェードは同じ速さで進める
    counter_ += TimeManager::GetInstance().GetUnscaledDeltaTime();
    if (counter_ >= duration_)
    {
        counter_ = duration_;
    }

    float progress = (duration_ > 0.0f) ? std::clamp(counter_ / duration_, 0.0f, 1.0f) : 1.0f;

    float alpha = 1.0f;

    if (useAlphaFade_)
    {
        if (status_ == Status::FadeIn)
        {
            alpha = 1.0f - progress;
        }
        else
        {
            alpha = progress;
        }
    }

    sprite_->SetColor(Vector4{ 0.0f, 0.0f, 0.0f, alpha });

    if (useDissolve_)
    {
        sprite_->SetEnableDissolve(true);

        auto* material = sprite_->GetMaterial();
        if (material)
        {
            material->edgeWidth = edgeWidth_;
            material->edgeIntensity = edgeIntensity_;
            material->edgeColor = edgeColor_;

            if (status_ == Status::FadeIn)
            {
                material->dissolveThreshold = progress;
            }
            else
            {
                material->dissolveThreshold = 1.0f - progress;
            }
        }
    }
    else
    {
        sprite_->SetEnableDissolve(false);
    }
}

void Fade::Draw()
{
    if (status_ == Status::None)
    {
        return;
    }
    sprite_->Draw();
}

void Fade::DebugGui()
{
    if (!Inspector::Begin(InspectorCategory::kRendering, "フェード", binder_.get()))
    {
        return;
    }

    binder_->Draw("duration_", "フェードの時間 (秒)");
    binder_->Draw("Enable Alpha Fade", "黒く暗くするフェードを使う");

    if (EditorGui::Section("ディゾルブ", ImGuiTreeNodeFlags_DefaultOpen))
    {
        binder_->Draw("Enable Dissolve", "ディゾルブを使う");
        if (useDissolve_)
        {
            binder_->Draw("Dissolve Edge Width", "縁の幅");
            binder_->Draw("Dissolve Intensity", "縁の光の強さ");
            binder_->Draw("Dissolve Color", "縁の色");
        }
    }

    Inspector::End();
}

void Fade::Start(Status status)
{
    status_ = status;
    counter_ = 0.0f;

    sprite_->SetVisible(true);
}

void Fade::Stop()
{
    status_ = Status::None;
    sprite_->SetVisible(false);
}

bool Fade::IsFinished() const
{
    switch (status_)
    {
    case Status::FadeIn:
    case Status::FadeOut:
        if (counter_ >= duration_)
        {
            return true;
        }
        else
        {
            return false;
        }
    }

    return true;
}

}
