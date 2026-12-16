#pragma once
#include "Engine.h"

namespace FS
{

class Sprite;
class PropertyBinder;

/// 画面全体を黒で覆い、シーンの切り替えを隠す
class Fade
{
public:
    enum class Status
    {
        None,
        FadeIn,
        FadeOut,
    };

    explicit Fade(Engine* engine);
    ~Fade();

    void Initialize();
    void Update();
    void Draw();
    void DebugGui();

    /// FadeOutで暗くなり、FadeInで明るくなる
    void Start(Status status);
    void Stop();
    bool IsFinished() const;

private:
    Engine* engine_ = nullptr;
    std::unique_ptr<Sprite> sprite_;
    std::unique_ptr<PropertyBinder> binder_;

    Vector2 spritePosition_ = { 0.0f, 0.0f };
    Vector2 spriteSize_ = { 0.0f, 0.0f };

    bool useAlphaFade_ = true;
    bool useDissolve_ = false;
    float edgeWidth_ = 0.0f;
    float edgeIntensity_ = 0.0f;
    Vector3 edgeColor_ = { 1.0f, 1.0f, 1.0f };

    Status status_ = Status::None;
    float duration_ = 1.0f;
    float counter_ = 0.0f;
};

}
