#include "pch.h"
#include "PostEffectManager.h"
#include "TimeManager.h"
#include "Engine.h"
#include "GraphicsDevice.h"
#include "RTVManager.h"
#include "RootSignatureManager.h"
#include "PSOManager.h"
#include "ShaderDescriptorHeap.h"
#include "PropertyBinder.h"
#include "EditorGui.h"
#include "Inspector.h"
#include "DebugDraw.h"
#include "Frustum.h"
#include "GpuProfiler.h"

namespace FS
{

PostEffectManager::~PostEffectManager()
{
}

void PostEffectManager::Initialize(
    Engine* engine,
    RootSignatureManager* rootSignatureManager,
    PSOManager* psoManager,
    ShaderDescriptorHeap* shaderDescriptorHeap,
    uint32_t sceneDepthSrvIndex)
{
    engine_ = engine;
    shaderDescriptorHeap_ = shaderDescriptorHeap;
    rootSignatureManager_ = rootSignatureManager;

    sceneTextureIndex_ = engine->GetOffscreenRTVManager()->GetOffscreenSRVIndex(static_cast<uint32_t>(GBufferIndex::Color));
    sceneDepthIndex_ = sceneDepthSrvIndex;

    uint32_t width = Engine::GetClientWidth();
    uint32_t height = Engine::GetClientHeight();

    brightPass_ = std::make_unique<BrightExtractPass>();
    brightPass_->Initialize(engine, width, height, psoManager);

    bloomPass_ = std::make_unique<BloomPass>();
    bloomPass_->Initialize(engine, width, height, psoManager);

    uint32_t halfW = std::max(1u, width / 2);
    uint32_t halfH = std::max(1u, height / 2);

    dofPass_ = std::make_unique<DoFPass>();
    dofPass_->Initialize(engine, halfW, halfH, psoManager);

    compositePass_ = std::make_unique<FinalCompositePass>();
    compositePass_->Initialize(engine, width, height, psoManager, shaderDescriptorHeap);

    ssaoPass_ = std::make_unique<SSAOPass>();
    ssaoPass_->Initialize(engine, halfW, halfH, psoManager);

    ssaoBlurPass_ = std::make_unique<BilateralBlurPass>();
    ssaoBlurPass_->Initialize(engine, halfW, halfH, psoManager);

    uint32_t volFogW = std::max(1u, width / 2);
    uint32_t volFogH = std::max(1u, height / 2);
    volumetricFogPass_ = std::make_unique<VolumetricFogPass>();
    volumetricFogPass_->Initialize(engine, volFogW, volFogH, psoManager);

    volumetricFogBilateralPass_ = std::make_unique<VolumetricFogBilateralPass>();
    volumetricFogBilateralPass_->Initialize(engine, volFogW, volFogH, psoManager);

    ID3D12Device* device = engine->GetGraphicsDevice()->GetDevice();
    constantBuffer_ = GpuBufferFactory::CreateMappedConstantBuffer<PostEffectData>(
        device,
        &cbData_
    );

    auto [finalResource, finalRtvHandle, finalSrvIndex, uavIndex] =
        engine_->GetOffscreenRTVManager()->CreateOffscreenRenderTarget(
            width, height, Vector4(0, 0, 0, 1), DXGI_FORMAT_R16G16B16A16_FLOAT
        );

    finalPassResource_ = finalResource;
    finalPassRTVHandle_ = finalRtvHandle;
    finalPassSRVIndex_ = finalSrvIndex;

    // GPUに渡す値を一度作っておく
    screenResolution_ = Vector2(float(width), float(height));
    ComposeScreenEffects();
}

void PostEffectManager::SetOverlayVignette(float amount, const Vector3& color, float start, float end)
{
    overlayVignetteAmount_ = std::clamp(amount, 0.0f, 1.0f);
    overlayVignetteColor_ = color;
    overlayVignetteStart_ = std::max(start, 0.0f);
    overlayVignetteEnd_ = std::max(end, overlayVignetteStart_);
}

void PostEffectManager::AddFrameScreenEffect(const ScreenEffectValues& values)
{
    frameScreenEffects_.push_back(values);
}

ScreenEffectHandle PostEffectManager::PlayScreenEffect(const ScreenEffectRequest& request)
{
    ActiveScreenEffect effect;
    effect.handle = nextScreenEffectHandle_++;
    // 一周して0にならないようにする
    if (nextScreenEffectHandle_ == 0)
    {
        nextScreenEffectHandle_ = 1;
    }
    effect.request = request;
    activeScreenEffects_.push_back(effect);
    return effect.handle;
}

void PostEffectManager::StopScreenEffect(ScreenEffectHandle handle, bool isImmediate)
{
    for (auto it = activeScreenEffects_.begin(); it != activeScreenEffects_.end(); ++it)
    {
        if (it->handle != handle)
        {
            continue;
        }
        if (isImmediate || it->request.fadeOutTime <= 0.0f)
        {
            activeScreenEffects_.erase(it);
        }
        else if (it->stopTime < 0.0f)
        {
            it->stopTime = it->elapsedTime;
        }
        return;
    }
}

void PostEffectManager::ClearScreenEffects()
{
    activeScreenEffects_.clear();
    frameScreenEffects_.clear();
}

bool PostEffectManager::IsScreenEffectPlaying(ScreenEffectHandle handle) const
{
    return std::any_of(activeScreenEffects_.begin(), activeScreenEffects_.end(),
        [handle](const ActiveScreenEffect& effect) { return effect.handle == handle; });
}

float PostEffectManager::CalculateScreenEffectWeight(const ActiveScreenEffect& effect)
{
    const ScreenEffectRequest& request = effect.request;
    const float time = effect.elapsedTime;

    const float fadeInWeight = request.fadeInTime > 0.0f ? std::min(time / request.fadeInTime, 1.0f) : 1.0f;

    // 止められたときは、その時刻からフェードアウトする
    float fadeOutStart = std::numeric_limits<float>::max();
    if (effect.stopTime >= 0.0f)
    {
        fadeOutStart = effect.stopTime;
    }
    else if (request.duration > 0.0f)
    {
        fadeOutStart = request.duration - std::max(request.fadeOutTime, 0.0f);
    }

    float fadeOutWeight = 1.0f;
    if (time >= fadeOutStart)
    {
        if (request.fadeOutTime <= 0.0f)
        {
            return -1.0f;
        }
        fadeOutWeight = 1.0f - (time - fadeOutStart) / request.fadeOutTime;
        if (fadeOutWeight <= 0.0f)
        {
            return -1.0f;
        }
    }
    return std::min(fadeInWeight, fadeOutWeight) * CalculatePulse(request, time);
}

float PostEffectManager::CalculatePulse(const ScreenEffectRequest& request, float time)
{
    const float depth = std::clamp(request.pulseDepth, 0.0f, 1.0f);
    if (request.pulseFrequency <= 0.0f || depth <= 0.0f)
    {
        return 1.0f;
    }

    // 規則正しい揺れ
    const float phase = time * request.pulseFrequency;
    const float wave = 0.5f + 0.5f * std::cos(phase * 2.0f * std::numbers::pi_v<float>);

    // 不規則な揺れ
    auto hash = [](float value)
        {
            const float result = std::sin(value * 12.9898f) * 43758.5453f;
            return result - std::floor(result);
        };
    const float noisePosition = phase * 2.0f;
    const float noiseIndex = std::floor(noisePosition);
    float noiseRatio = noisePosition - noiseIndex;
    noiseRatio = noiseRatio * noiseRatio * (3.0f - 2.0f * noiseRatio);
    const float noise = hash(noiseIndex) + (hash(noiseIndex + 1.0f) - hash(noiseIndex)) * noiseRatio;

    const float randomness = std::clamp(request.pulseRandomness, 0.0f, 1.0f);
    const float strength = wave + (noise - wave) * randomness;
    return 1.0f - depth * (1.0f - strength);
}

void PostEffectManager::BlendScreenEffectValues(PostEffectData& data, const ScreenEffectValues& values, float weight)
{
    if (weight <= 0.0f)
    {
        return;
    }

    const float radialBlurStrength = values.radialBlurStrength * weight;
    const float currentRadialBlur = (data.flag & RADIAL_BLUR) ? data.radialBlurStrength : 0.0f;
    if (radialBlurStrength > currentRadialBlur)
    {
        data.radialBlurStrength = radialBlurStrength;
        data.radialBlurCenter = values.radialBlurCenter;
        data.flag |= RADIAL_BLUR;
    }

    const Vector2 chromaOffset = values.chromaOffset * weight;
    const float currentChroma = (data.flag & CHROM_ABERRATION) ? data.chromaOffset.Length() : 0.0f;
    if (chromaOffset.Length() > currentChroma)
    {
        data.chromaOffset = chromaOffset;
        data.flag |= CHROM_ABERRATION;
    }

    if (values.pixelationSize > 1.0f)
    {
        const float pixelationSize = 1.0f + (values.pixelationSize - 1.0f) * weight;
        const float currentPixelation = (data.flag & PIXELATION) ? data.pixelationSize : 1.0f;
        if (pixelationSize > currentPixelation)
        {
            data.pixelationSize = pixelationSize;
            data.flag |= PIXELATION;
        }
    }

    const float noiseAmount = values.noiseAmount * weight;
    const float currentNoise = (data.flag & SCREEN_NOISE) ? data.noiseAmount : 0.0f;
    if (noiseAmount > currentNoise)
    {
        data.noiseAmount = noiseAmount;
        data.flag |= SCREEN_NOISE;
    }

    const float vignetteAmount = std::clamp(values.vignetteAmount, 0.0f, 1.0f) * weight;
    if (vignetteAmount > data.overlayVignetteAmount)
    {
        data.overlayVignetteAmount = vignetteAmount;
        data.overlayVignetteColor = values.vignetteColor;
        data.overlayVignetteStart = std::max(values.vignetteStart, 0.0f);
        data.overlayVignetteEnd = std::max(values.vignetteEnd, data.overlayVignetteStart);
    }
}

void PostEffectManager::ComposeScreenEffects()
{
    if (!cbData_)
    {
        return;
    }

    // シーンの設定を土台にする
    const ScreenEffectSettings& settings = screenEffectSettings_;
    PostEffectData data = {};
    data.totalTime = static_cast<float>(TimeManager::GetInstance().GetTotalTime());
    data.screenResolution = screenResolution_;
    data.vignetteAmount = settings.vignetteAmount;
    data.vignetteRadius = settings.vignetteRadius;
    data.vignetteSoftness = settings.vignetteSoftness;
    data.vignetteEllipseScale = settings.vignetteEllipseScale;
    data.vignetteColor = settings.vignetteColor;
    data.chromaOffset = settings.chromaOffset;
    data.pixelationSize = settings.pixelationSize;
    data.radialBlurStrength = settings.radialBlurStrength;
    data.radialBlurCenter = settings.radialBlurCenter;
    data.noiseAmount = settings.noiseAmount;
    data.noiseSpeed = settings.noiseSpeed;
    data.noiseScale = settings.noiseScale;
    data.overlayVignetteAmount = overlayVignetteAmount_;
    data.overlayVignetteColor = overlayVignetteColor_;
    data.overlayVignetteStart = overlayVignetteStart_;
    data.overlayVignetteEnd = overlayVignetteEnd_;

    data.flag = 0;
    if (settings.isVignetteEnabled)
    {
        data.flag |= VIGNETTE;
    }
    if (settings.isChromaticAberrationEnabled)
    {
        data.flag |= CHROM_ABERRATION;
    }
    if (settings.isPixelationEnabled)
    {
        data.flag |= PIXELATION;
    }
    if (settings.isRadialBlurEnabled)
    {
        data.flag |= RADIAL_BLUR;
    }
    if (settings.isScreenNoiseEnabled)
    {
        data.flag |= SCREEN_NOISE;
    }

    // 重ねる演出は、効果ごとに土台より強いときだけ上書き
    for (const ActiveScreenEffect& effect : activeScreenEffects_)
    {
        BlendScreenEffectValues(data, effect.request.values, CalculateScreenEffectWeight(effect));
    }
    for (const ScreenEffectValues& values : frameScreenEffects_)
    {
        BlendScreenEffectValues(data, values, 1.0f);
    }
    // このフレームの分は使い終わったので捨てる
    frameScreenEffects_.clear();

    // 作った値をまとめて書き込むだけにする
    *cbData_ = data;
}

void PostEffectManager::Update(const Matrix4x4& viewMatrix, const Matrix4x4& projectionMatrix, const Vector3& cameraPosition)
{
    // 重ねている画面演出の時間を進め、消えきったものを外す
    {
        TimeManager* timeManager = &TimeManager::GetInstance();
        const float deltaTime = timeManager->GetDeltaTime();
        const float unscaledDeltaTime = timeManager->GetUnscaledDeltaTime();
        for (ActiveScreenEffect& effect : activeScreenEffects_)
        {
            effect.elapsedTime += effect.request.useUnscaledTime ? unscaledDeltaTime : deltaTime;
        }
        std::erase_if(activeScreenEffects_,
            [](const ActiveScreenEffect& effect) { return CalculateScreenEffectWeight(effect) < 0.0f; });
    }

    if (volumetricFogPass_)
    {
        volumetricFogPass_->BeginFrame();

        // 映っていない置いた霧は送らない
        constexpr float kSelfShadowReach = 15.0f;
        Frustum frustum;
        frustum.ExtractFromMatrix(viewMatrix * projectionMatrix);
        const float fogMaxDistance = volumetricFogPass_->GetSettings()->maxDistance;

        for (const auto& volume : volumetricFogPass_->GetFogVolumesData())
        {
            // 球はscale.xが半径
            float radius = (volume.type == 0) ? volume.scale.x : volume.scale.Length();
            radius += kSelfShadowReach;

            if ((volume.position - cameraPosition).Length() - radius > fogMaxDistance)
            {
                continue;
            }

            Vector3 extent = { radius, radius, radius };
            if (!frustum.IntersectsAABB(volume.position - extent, volume.position + extent))
            {
                continue;
            }

            volumetricFogPass_->SubmitFogVolume(volume);
        }
    }
}

void PostEffectManager::ExecutePostEffects(ID3D12GraphicsCommandList* commandList)
{
    // ゲームの更新でこのフレームに渡された演出も入れるため、描く直前に値を作る
    ComposeScreenEffects();

    auto* offscreenRTV = engine_->GetOffscreenRTVManager();
    context_.shaderDescriptorHeap = shaderDescriptorHeap_;
    context_.rootSignatureManager = rootSignatureManager_;
    context_.sceneColorSrvIndex = sceneTextureIndex_;
    context_.sceneDepthSrvIndex = sceneDepthIndex_;
    context_.normalSrvIndex = offscreenRTV->GetOffscreenSRVIndex(static_cast<uint32_t>(GBufferIndex::Normal));

    ID3D12DescriptorHeap* heaps[] = { shaderDescriptorHeap_->GetHeap() };
    commandList->SetDescriptorHeaps(1, heaps);

    const FinalCompositeSettings* compositeSettings = compositePass_->GetSettings();
    GpuProfiler* profiler = engine_->GetGpuProfiler();

    if (compositeSettings->enableSSAO != 0)
    {
        GpuProfileScope profileScope(profiler, commandList, "SSAO");
        ssaoPass_->Execute(commandList, context_);
        ssaoBlurPass_->Execute(commandList, context_, ssaoPass_->GetGPUHandle());
    }

    {
        GpuProfileScope profileScope(profiler, commandList, "ブルーム");
        brightPass_->Execute(commandList, context_);
        bloomPass_->Execute(commandList, context_, brightPass_->GetGPUHandle());
    }

    if (compositeSettings->enableDoF != 0)
    {
        GpuProfileScope profileScope(profiler, commandList, "被写界深度");
        dofPass_->Execute(commandList, context_);
    }

    if (compositeSettings->enableVolumetricFog != 0)
    {
        GpuProfileScope profileScope(profiler, commandList, "ボリュームフォグ");

        volumetricFogPass_->Execute(commandList, context_);

        volumetricFogBilateralPass_->SetRawFogSrvIndex(volumetricFogPass_->GetSRVIndex());
        volumetricFogBilateralPass_->Execute(commandList, context_);
    }

    {
        GpuProfileScope profileScope(profiler, commandList, "合成");
        commandList->SetGraphicsRootSignature(rootSignatureManager_->GetRootSignature("PostProcess"));

        auto GetCopySourceHandleCPU = [&](uint32_t index) {
            return shaderDescriptorHeap_->GetCopySourceHandleCPU(index);
            };

        compositePass_->SetupInputViews(
            engine_->GetGraphicsDevice()->GetDevice(),
            GetCopySourceHandleCPU(sceneTextureIndex_),
            GetCopySourceHandleCPU(bloomPass_->GetSRVIndex()),
            GetCopySourceHandleCPU(dofPass_->GetSRVIndex()),
            GetCopySourceHandleCPU(sceneDepthIndex_),
            GetCopySourceHandleCPU(volumetricFogBilateralPass_->GetSRVIndex()),
            GetCopySourceHandleCPU(ssaoBlurPass_->GetSRVIndex())
        );

        compositePass_->Execute(commandList, context_);
        commandList->SetDescriptorHeaps(1, heaps);
    }
}

void PostEffectManager::BeginFinalComposite(ID3D12GraphicsCommandList* commandList)
{
    auto barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        finalPassResource_.Get(),
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
        D3D12_RESOURCE_STATE_RENDER_TARGET
    );
    commandList->ResourceBarrier(1, &barrier);

    commandList->OMSetRenderTargets(1, &finalPassRTVHandle_, FALSE, nullptr);
}

void PostEffectManager::EndFinalComposite(ID3D12GraphicsCommandList* commandList)
{
    auto barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        finalPassResource_.Get(),
        D3D12_RESOURCE_STATE_RENDER_TARGET,
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE
    );
    commandList->ResourceBarrier(1, &barrier);
}

void PostEffectManager::BindProperties(PropertyBinder& binder, const std::string& prefix)
{
    prefix_ = prefix;
    std::string p = prefix_.empty() ? "" : prefix_ + "/";

    if (!cbData_) return;

    // 前のシーンで重ねていた演出は持ち越さない
    ClearScreenEffects();

    BrightExtractSettings* brightSettings = GetBrightSettings();
    BloomSettings* bloomSettings = GetBloomSettings();
    FinalCompositeSettings* compositeSettings = GetCompositeSettings();
    DoFSettings* dofSettings = GetDoFSettings();
    SSAOSettings* ssaoSettings = GetSSAOSettings();
    BilateralBlurSettings* bilateralSettings = GetBilateralBlurSettings();
    VolumetricFogSettings* volFogSettings = GetVolumetricFogSettings();
    FogBilateralSettings* fogBilateralSettings = GetFogBilateralSettings();

    // 画面演出はScreenEffectSettingsに保存し、GPUに渡す値はComposeScreenEffectsで毎フレーム作る
    ScreenEffectSettings& screen = screenEffectSettings_;
    binder.Bind(p + "Vignette/Enable", &screen.isVignetteEnabled, false);
    binder.Bind(p + "Vignette/Amount", &screen.vignetteAmount, 0.0f, 0.1f, 0.0f, 10.0f);
    binder.Bind(p + "Vignette/Radius", &screen.vignetteRadius, 0.0f, 0.05f, 0.0f, 1.0f);
    binder.Bind(p + "Vignette/Softness", &screen.vignetteSoftness, 0.0f, 0.05f, 0.0f, 1.0f);
    binder.Bind(p + "Vignette/EllipseScale", &screen.vignetteEllipseScale, { 1.0f, 1.0f });
    binder.BindColor(p + "Vignette/Color", &screen.vignetteColor, screen.vignetteColor);

    binder.Bind(p + "ChromAberration/Enable", &screen.isChromaticAberrationEnabled, false);
    binder.Bind(p + "ChromAberration/Offset", &screen.chromaOffset, { 0.0f, 0.0f }, 0.001f);

    binder.Bind(p + "Pixelation/Enable", &screen.isPixelationEnabled, false);
    binder.Bind(p + "Pixelation/Size", &screen.pixelationSize, 1.0f, 0.5f, 1.0f, 64.0f);

    binder.Bind(p + "RadialBlur/Enable", &screen.isRadialBlurEnabled, false);
    binder.Bind(p + "RadialBlur/Strength", &screen.radialBlurStrength, 0.0f, 0.01f, 0.0f, 0.2f);
    binder.Bind(p + "RadialBlur/Center", &screen.radialBlurCenter, { 0.5f, 0.5f }, 0.01f, 0.0f, 1.0f);

    binder.Bind(p + "ScreenNoise/Enable", &screen.isScreenNoiseEnabled, false);
    binder.Bind(p + "ScreenNoise/Amount", &screen.noiseAmount, 0.0f, 0.01f, 0.0f, 1.0f);
    binder.Bind(p + "ScreenNoise/Speed", &screen.noiseSpeed, 1.0f, 0.1f, 0.0f, 10.0f);
    binder.Bind(p + "ScreenNoise/Scale", &screen.noiseScale, 0.5f, 0.01f, 0.0f, 1.0f);

    if (compositeSettings && ssaoSettings)
    {
        binder.BindBool(p + "SSAO/Enable", &compositeSettings->enableSSAO, false);
        binder.Bind(p + "SSAO/Radius", &ssaoSettings->radius, 1.0f, 0.1f, 0.1f, 50.0f);
        binder.Bind(p + "SSAO/Intensity", &ssaoSettings->intensity, 1.0f, 0.1f, 0.0f, 10.0f);
        binder.Bind(p + "SSAO/Bias", &ssaoSettings->bias, 0.005f, 0.001f, 0.0f, 1.0f);
        binder.Bind(p + "SSAO/SampleCount", &ssaoSettings->sampleCount, 16, 1.0f, 4, 64);
        binder.Bind(p + "SSAO/FadeStart", &ssaoSettings->fadeStart, 100.0f, 1.0f, 0.0f, 1000.0f);
        binder.Bind(p + "SSAO/FadeEnd", &ssaoSettings->fadeEnd, 200.0f, 1.0f, 0.0f, 1000.0f);

        if (bilateralSettings)
        {
            binder.Bind(p + "SSAO/BilateralDepthTolerance", &bilateralSettings->depthTolerance, 1.0f, 0.01f, 0.0f, 100.0f);
            binder.Bind(p + "SSAO/BilateralNormalTolerance", &bilateralSettings->normalTolerance, 32.0f, 0.5f, 0.0f, 256.0f);
        }
    }

    if (brightSettings)
    {
        binder.Bind(p + "Bloom/Threshold", &brightSettings->threshold, 1.0f, 0.1f, 0.0f, 10.0f);
        binder.Bind(p + "Bloom/ExtractIntensity", &brightSettings->intensity, 1.0f, 0.1f, 0.0f, 5.0f);
    }
    if (bloomSettings)
    {
        binder.Bind(p + "Bloom/Radius", &bloomSettings->radius, 1.0f, 0.05f, 0.0f, 5.0f);
    }
    if (compositeSettings)
    {
        binder.Bind(p + "Bloom/CompositeIntensity", &compositeSettings->bloomIntensity, 1.0f, 0.1f, 0.0f, 5.0f);
    }

    if (compositeSettings && dofSettings)
    {
        binder.BindBool(p + "DoF/Enable", &compositeSettings->enableDoF, false);
        binder.Bind(p + "DoF/FocusDistance", &dofSettings->focusDistance, 10.0f, 0.5f, 0.1f, 500.0f);
        binder.Bind(p + "DoF/FocusRange", &dofSettings->focusRange, 5.0f, 0.5f, 0.1f, 100.0f);
        binder.Bind(p + "DoF/BokehRadius", &dofSettings->bokehRadius, 5.0f, 0.5f, 1.0f, 50.0f);
        binder.Bind(p + "DoF/TransitionRange", &dofSettings->transitionRange, 10.0f, 0.5f, 0.1f, 100.0f);
        binder.Bind(p + "DoF/BokehHighlightThreshold", &dofSettings->bokehHighlightThreshold, 1.0f, 0.05f, 0.0f, 2.0f);
        binder.Bind(p + "DoF/BokehHighlightIntensity", &dofSettings->bokehHighlightIntensity, 1.0f, 1.0f, 0.0f, 200.0f);
    }

    if (compositeSettings && volFogSettings)
    {
        binder.BindBool(p + "VolumetricFog/Enable", &compositeSettings->enableVolumetricFog, false);
        binder.BindColor(p + "VolumetricFog/Albedo", &volFogSettings->albedo, { 0.8f, 0.8f, 0.8f });
        binder.Bind(p + "VolumetricFog/ExtinctionScale", &volFogSettings->extinctionScale, 0.2f, 0.01f, 0.0f, 10.0f);
        binder.Bind(p + "VolumetricFog/Anisotropy", &volFogSettings->anisotropy, 0.7f, 0.01f, -0.99f, 0.99f);
        binder.BindColor(p + "VolumetricFog/AmbientLight", &volFogSettings->ambientLight, { 0.0f, 0.0f, 0.0f });

        binder.Bind(p + "VolumetricFog/Extinction", &volFogSettings->extinction, 0.005f, 0.001f, 0.0f, 1.0f);
        binder.Bind(p + "VolumetricFog/HeightDensity", &volFogSettings->heightDensity, 0.0f, 0.01f, 0.0f, 5.0f);
        binder.Bind(p + "VolumetricFog/BaseHeight", &volFogSettings->baseHeight, 0.0f, 0.5f, -100.0f, 100.0f);
        binder.Bind(p + "VolumetricFog/HeightFalloff", &volFogSettings->heightFalloff, 0.1f, 0.001f, 0.0f, 1.0f);
        binder.Bind(p + "VolumetricFog/TerrainFollow", &volFogSettings->terrainFollow, 0.0f, 0.01f, 0.0f, 1.0f);
        binder.Bind(p + "VolumetricFog/TerrainFogOffset", &volFogSettings->terrainFogOffset, 0.0f, 0.05f, -10.0f, 50.0f);

        binder.Bind(p + "VolumetricFog/NoiseScale", &volFogSettings->noiseScale, 0.01f, 0.001f, 0.0f, 1.0f);
        binder.Bind(p + "VolumetricFog/NoiseDistortion", &volFogSettings->noiseDistortion, 0.15f, 0.01f, 0.0f, 1.0f);
        binder.Bind(p + "VolumetricFog/WindSpeedMultiplier", &volFogSettings->windSpeedMultiplier, 1.0f, 0.05f, 0.0f, 10.0f);
        binder.Bind(p + "VolumetricFog/Coverage", &volFogSettings->coverage, 0.85f, 0.01f, 0.0f, 1.0f);
        binder.Bind(p + "VolumetricFog/Erosion", &volFogSettings->erosion, 0.4f, 0.01f, 0.0f, 1.0f);
        binder.Bind(p + "VolumetricFog/NoiseIntensity", &volFogSettings->noiseIntensity, 1.0f, 0.01f, 0.0f, 1.0f);
        binder.Bind(p + "VolumetricFog/NoiseFeather", &volFogSettings->noiseFeather, 0.3f, 0.01f, 0.001f, 2.0f);

        binder.Bind(p + "VolumetricFog/MaxDistance", &volFogSettings->maxDistance, 500.0f, 5.0f, 10.0f, 5000.0f);
        binder.Bind(p + "VolumetricFog/TemporalWeight", &volFogSettings->temporalWeight, 0.05f, 0.01f, 0.01f, 0.5f);

        if (fogBilateralSettings)
        {
            binder.Bind(p + "VolumetricFog/BilateralBlurRadius", &fogBilateralSettings->blurRadius, 2, 1.0f, 1, 5);
            binder.Bind(p + "VolumetricFog/BilateralSpatialSigma", &fogBilateralSettings->spatialSigma, 2.0f, 0.1f, 0.1f, 10.0f);
            binder.Bind(p + "VolumetricFog/BilateralDepthSigma", &fogBilateralSettings->depthSigma, 0.001f, 0.0001f, 0.00001f, 0.1f);
        }

        if (volumetricFogPass_)
        {
            VolumetricFogPass::InteractionSettings& interaction = volumetricFogPass_->GetInteractionSettings();
            const VolumetricFogPass::InteractionSettings defaults;
            const std::string key = p + "VolumetricFog/Interaction/";
            binder.Bind(key + "Enable", &interaction.isEnabled, defaults.isEnabled);
            binder.Bind(key + "TrailThreshold", &interaction.trailThreshold, defaults.trailThreshold, 0.01f, 0.0f, 0.99f);
            binder.Bind(key + "TrailCarve", &interaction.trailCarve, defaults.trailCarve, 0.01f, 0.0f, 1.0f);
            binder.Bind(key + "TrailWarp", &interaction.trailWarp, defaults.trailWarp, 0.05f, 0.0f, 10.0f);
            binder.Bind(key + "TrailSwirl", &interaction.trailSwirl, defaults.trailSwirl, 0.05f, 0.0f, 6.3f);
            binder.Bind(key + "TrailHeight", &interaction.trailHeight, defaults.trailHeight, 0.05f, 0.1f, 20.0f);
            binder.Bind(key + "RimBoost", &interaction.rimBoost, defaults.rimBoost, 0.01f, 0.0f, 2.0f);
            binder.Bind(key + "TrailResponse", &interaction.trailResponseWeight, defaults.trailResponseWeight, 0.01f, 0.0f, 1.0f);
            binder.Bind(key + "SwirlTurbulence", &interaction.swirlTurbulence, defaults.swirlTurbulence, 0.05f, 0.0f, 6.3f);
            binder.Bind(key + "CarveBreakup", &interaction.carveBreakup, defaults.carveBreakup, 0.01f, 0.0f, 1.0f);
            binder.Bind(key + "TurbulenceScale", &interaction.turbulenceScale, defaults.turbulenceScale, 0.01f, 0.01f, 5.0f);
            binder.Bind(key + "TurbulenceSpeed", &interaction.turbulenceSpeed, defaults.turbulenceSpeed, 0.01f, 0.0f, 5.0f);
        }

        BindFogVolumes(binder);
    }
}

// 置いた霧の項目で、霧を足したり消したりしたら要素の場所が変わるので登録し直す
void PostEffectManager::BindFogVolumes(PropertyBinder& binder)
{
    if (!volumetricFogPass_) return;

    const std::string p = prefix_.empty() ? "" : prefix_ + "/";
    auto& volumes = volumetricFogPass_->GetFogVolumesData();
    fogVolumeCount_ = static_cast<int>(volumes.size());

    binder.Bind(p + "FogVolumes/Count", &fogVolumeCount_, fogVolumeCount_, 1.0f, 0, static_cast<int>(MAX_FOG_VOLUMES));

    if (fogVolumeCount_ < 0)
    {
        fogVolumeCount_ = 0;
    }
    if (fogVolumeCount_ > static_cast<int>(MAX_FOG_VOLUMES))
    {
        fogVolumeCount_ = static_cast<int>(MAX_FOG_VOLUMES);
    }

    volumes.resize(fogVolumeCount_);

    for (int i = 0; i < fogVolumeCount_; ++i)
    {
        std::string vp = p + "FogVolumes/" + std::to_string(i) + "/";
        auto& vol = volumes[i];

        binder.Bind(vp + "Type", &vol.type, vol.type, 1.0f, 0, 1);
        binder.Bind(vp + "IsVisible", &vol.isVisible, vol.isVisible);
        binder.Bind(vp + "Position", &vol.position, vol.position, 0.1f);
        binder.Bind(vp + "Rotation", &vol.rotation, vol.rotation, 1.0f);
        binder.Bind(vp + "Scale", &vol.scale, vol.scale, 0.1f, 0.1f, 1000.0f);
        binder.BindColor(vp + "Color", &vol.color, vol.color);
        binder.Bind(vp + "Density", &vol.density, vol.density, 0.01f, 0.0f, 10.0f);
        binder.Bind(vp + "BlendDistance", &vol.blendDistance, vol.blendDistance, 0.01f, 0.0f, 1.0f);
        binder.Bind(vp + "WindDirection", &vol.windDirection, vol.windDirection, 0.05f, -1.0f, 1.0f);
        binder.Bind(vp + "WindSpeed", &vol.windSpeed, vol.windSpeed, 0.01f, -5.0f, 5.0f);
        binder.Bind(vp + "NoiseScale", &vol.noiseScale, vol.noiseScale, 0.01f);
        binder.Bind(vp + "NoiseIntensity", &vol.noiseIntensity, vol.noiseIntensity, 0.01f, 0.0f, 1.0f);
        binder.Bind(vp + "Coverage", &vol.coverage, vol.coverage, 0.01f, 0.0f, 1.0f);
        binder.Bind(vp + "Erosion", &vol.erosion, vol.erosion, 0.01f, 0.0f, 1.0f);
        binder.Bind(vp + "NoiseFeather", &vol.noiseFeather, vol.noiseFeather, 0.01f, 0.001f, 2.0f);
        binder.Bind(vp + "DistortionAmount", &vol.distortionAmount, vol.distortionAmount, 0.01f, 0.0f, 1.0f);
        binder.Bind(vp + "HeightFalloff", &vol.heightFalloff, vol.heightFalloff, 0.05f, 0.0f, 10.0f);
    }
}

void PostEffectManager::DebugGui(PropertyBinder& binder)
{
    std::string p = prefix_.empty() ? "" : prefix_ + "/";

    if (EditorGui::Section("画面の効果"))
    {
        binder.Draw(p + "Vignette/Enable", "ビネットを使う");
        if (screenEffectSettings_.isVignetteEnabled)
        {
            ImGui::Indent();
            binder.Draw(p + "Vignette/Amount", "強さ");
            binder.Draw(p + "Vignette/Radius", "半径");
            binder.Draw(p + "Vignette/Softness", "ソフトネス");
            binder.Draw(p + "Vignette/EllipseScale", "楕円の縦横比");
            binder.Draw(p + "Vignette/Color", "色");
            ImGui::Unindent();
        }

        binder.Draw(p + "ChromAberration/Enable", "色収差を使う");
        if (screenEffectSettings_.isChromaticAberrationEnabled)
        {
            ImGui::Indent();
            binder.Draw(p + "ChromAberration/Offset", "オフセット (X, Y)");
            ImGui::Unindent();
        }

        binder.Draw(p + "Pixelation/Enable", "ピクセル化を使う");
        if (screenEffectSettings_.isPixelationEnabled)
        {
            ImGui::Indent();
            binder.Draw(p + "Pixelation/Size", "ピクセルサイズ");
            ImGui::Unindent();
        }

        binder.Draw(p + "RadialBlur/Enable", "放射ブラーを使う");
        if (screenEffectSettings_.isRadialBlurEnabled)
        {
            ImGui::Indent();
            binder.Draw(p + "RadialBlur/Strength", "ブラーの強さ");
            binder.Draw(p + "RadialBlur/Center", "中心 (UV)");
            ImGui::Unindent();
        }

        binder.Draw(p + "ScreenNoise/Enable", "画面ノイズを使う");
        if (screenEffectSettings_.isScreenNoiseEnabled)
        {
            ImGui::Indent();
            binder.Draw(p + "ScreenNoise/Amount", "強さ");
            binder.Draw(p + "ScreenNoise/Speed", "変わる速さ");
            binder.Draw(p + "ScreenNoise/Scale", "粒の細かさ");
            ImGui::Unindent();
        }
    }

    if (EditorGui::Section("SSAO"))
    {
        binder.Draw(p + "SSAO/Enable", "使う");
        binder.Draw(p + "SSAO/Radius", "調べる半径 (m)");
        binder.Draw(p + "SSAO/Intensity", "影の濃さ");
        binder.Draw(p + "SSAO/Bias", "バイアス");
        binder.Draw(p + "SSAO/SampleCount", "サンプル数");
        binder.Draw(p + "SSAO/FadeStart", "薄くし始める距離 (m)");
        binder.Draw(p + "SSAO/FadeEnd", "消える距離 (m)");

        EditorGui::SubHeading("ノイズ除去");
        binder.Draw(p + "SSAO/BilateralDepthTolerance", "深度の許容度");
        binder.Draw(p + "SSAO/BilateralNormalTolerance", "法線の許容度");
    }

    if (EditorGui::Section("ブルーム"))
    {
        binder.Draw(p + "Bloom/Threshold", "しきい値");
        binder.Draw(p + "Bloom/ExtractIntensity", "抽出の強さ");
        binder.Draw(p + "Bloom/Radius", "広がる半径");
        binder.Draw(p + "Bloom/CompositeIntensity", "合成の強さ");
    }

    if (EditorGui::Section("被写界深度"))
    {
        binder.Draw(p + "DoF/Enable", "使う");
        binder.Draw(p + "DoF/FocusDistance", "ピントの距離 (m)");
        binder.Draw(p + "DoF/FocusRange", "ピントが合う幅 (m)");
        binder.Draw(p + "DoF/BokehRadius", "ぼけの大きさ");
        binder.Draw(p + "DoF/TransitionRange", "ぼけきるまでの距離 (m)");
        binder.Draw(p + "DoF/BokehHighlightThreshold", "ボケになる明るさ");
        binder.Draw(p + "DoF/BokehHighlightIntensity", "ボケの強さ");
    }

    if (EditorGui::Section("ボリュメトリックフォグ"))
    {
        binder.Draw(p + "VolumetricFog/Enable", "使う");

        EditorGui::SubHeading("散乱");
        binder.Draw(p + "VolumetricFog/Albedo", "散乱の色");
        binder.Draw(p + "VolumetricFog/ExtinctionScale", "全体の濃さの倍率");
        binder.Draw(p + "VolumetricFog/Anisotropy", "異方性 (-1 ~ 1、正で前方に散乱)");
        binder.Draw(p + "VolumetricFog/AmbientLight", "環境光");

        EditorGui::SubHeading("高さと濃さ");
        binder.Draw(p + "VolumetricFog/Extinction", "どこでも同じ濃さ");
        binder.Draw(p + "VolumetricFog/HeightDensity", "高さの霧の一番濃い所");
        binder.Draw(p + "VolumetricFog/BaseHeight", "基準の高さ (m)");
        binder.Draw(p + "VolumetricFog/HeightFalloff", "上へ薄くなる速さ");
        binder.Draw(p + "VolumetricFog/TerrainFollow", "地面に沿わせる割合 (0 = 世界の高さ、1 = 地面から)");
        binder.Draw(p + "VolumetricFog/TerrainFogOffset", "地面に沿うときの一番濃い高さ (地面から m)");

        EditorGui::SubHeading("ノイズ");
        binder.Draw(p + "VolumetricFog/NoiseScale", "ノイズの大きさ");
        binder.Draw(p + "VolumetricFog/NoiseDistortion", "ノイズのゆがみ");
        binder.Draw(p + "VolumetricFog/WindSpeedMultiplier", "風で流れる速さの倍率");
        binder.Draw(p + "VolumetricFog/Coverage", "霧の量");
        binder.Draw(p + "VolumetricFog/Erosion", "縁の削り");
        binder.Draw(p + "VolumetricFog/NoiseIntensity", "ノイズの強さ");
        binder.Draw(p + "VolumetricFog/NoiseFeather", "ノイズの境目のぼかし");

        EditorGui::SubHeading("描画");
        binder.Draw(p + "VolumetricFog/MaxDistance", "描く距離 (m)");
        binder.Draw(p + "VolumetricFog/TemporalWeight", "テンポラルの合成率");

        EditorGui::SubHeading("ノイズ除去");
        binder.Draw(p + "VolumetricFog/BilateralBlurRadius", "半径");
        binder.Draw(p + "VolumetricFog/BilateralSpatialSigma", "距離の重み (σ)");
        binder.Draw(p + "VolumetricFog/BilateralDepthSigma", "深度の重み (σ)");

        EditorGui::SubHeading("体で霧を押しのける");
        binder.Draw(p + "VolumetricFog/Interaction/Enable", "押しのける");
        binder.Draw(p + "VolumetricFog/Interaction/TrailThreshold", "通った跡のうち削る所 (大きいほど体の近くだけ)");
        binder.Draw(p + "VolumetricFog/Interaction/TrailCarve", "通った跡で地面の霧を削る割合");
        binder.Draw(p + "VolumetricFog/Interaction/TrailWarp", "通った跡から霧の模様を押しやる距離 (m)");
        binder.Draw(p + "VolumetricFog/Interaction/TrailSwirl", "跡が薄れるときに霧が巻く角度 (ラジアン)");
        binder.Draw(p + "VolumetricFog/Interaction/TrailHeight", "通った跡が効く高さ (m)");
        binder.Draw(p + "VolumetricFog/Interaction/RimBoost", "押しのけた縁で霧を濃くする割合");
        binder.Draw(p + "VolumetricFog/Interaction/TrailResponse", "押しのけている所の反応の速さ");
        binder.Draw(p + "VolumetricFog/Interaction/SwirlTurbulence", "巻く角度の乱れ (ラジアン)");
        binder.Draw(p + "VolumetricFog/Interaction/CarveBreakup", "削る境目の崩れ");
        binder.Draw(p + "VolumetricFog/Interaction/TurbulenceScale", "乱れの模様の細かさ (1/m)");
        binder.Draw(p + "VolumetricFog/Interaction/TurbulenceSpeed", "乱れの模様が変わる速さ");
    }

    if (volumetricFogPass_ && EditorGui::Section("置いた霧"))
    {
        auto& volumes = volumetricFogPass_->GetFogVolumesData();

        const bool canAdd = volumes.size() < MAX_FOG_VOLUMES;
        if (!canAdd)
        {
            ImGui::BeginDisabled();
        }
        if (ImGui::Button("霧を足す", ImVec2(-FLT_MIN, 0.0f)))
        {
            volumes.push_back(VolumetricFogPass::FogVolumeData());
            ParameterStore::GetInstance().SetValue(binder.GetGroupPath(), p + "FogVolumes/Count", static_cast<int>(volumes.size()));
            BindFogVolumes(binder);
        }
        if (!canAdd)
        {
            ImGui::EndDisabled();
        }

        bool isErased = false;
        for (size_t i = 0; i < volumes.size(); ++i)
        {
            std::string vp = p + "FogVolumes/" + std::to_string(i) + "/";
            ImGui::PushID(static_cast<int>(i));

            if (Inspector::IsFiltering())
            {
                ImGui::SetNextItemOpen(true);
            }
            const bool isNodeOpen = ImGui::TreeNodeEx(("霧 " + std::to_string(i)).c_str(), ImGuiTreeNodeFlags_AllowOverlap);

            const float deleteButtonWidth = ImGui::GetFontSize() * 3.5f;
            ImGui::SameLine(ImGui::GetContentRegionAvail().x - deleteButtonWidth);
            if (EditorGui::DangerButton("消す", ImVec2(deleteButtonWidth, 0.0f)))
            {
                volumes.erase(volumes.begin() + i);
                // 詰めた値を保存データにも書いてから登録し直さないと、消す前の同じ番号の値が読まれ、最後の霧が消えたように見える
                ParameterStore& parameterStore = ParameterStore::GetInstance();
                for (size_t shiftedIndex = i; shiftedIndex < volumes.size(); ++shiftedIndex)
                {
                    const std::string shiftedKey = p + "FogVolumes/" + std::to_string(shiftedIndex) + "/";
                    const VolumetricFogPass::FogVolumeData& shifted = volumes[shiftedIndex];
                    parameterStore.SetValue(binder.GetGroupPath(), shiftedKey + "Type", shifted.type);
                    parameterStore.SetValue(binder.GetGroupPath(), shiftedKey + "IsVisible", shifted.isVisible);
                    parameterStore.SetValue(binder.GetGroupPath(), shiftedKey + "Position", shifted.position);
                    parameterStore.SetValue(binder.GetGroupPath(), shiftedKey + "Rotation", shifted.rotation);
                    parameterStore.SetValue(binder.GetGroupPath(), shiftedKey + "Scale", shifted.scale);
                    parameterStore.SetValue(binder.GetGroupPath(), shiftedKey + "Color", shifted.color);
                    parameterStore.SetValue(binder.GetGroupPath(), shiftedKey + "Density", shifted.density);
                    parameterStore.SetValue(binder.GetGroupPath(), shiftedKey + "BlendDistance", shifted.blendDistance);
                    parameterStore.SetValue(binder.GetGroupPath(), shiftedKey + "WindDirection", shifted.windDirection);
                    parameterStore.SetValue(binder.GetGroupPath(), shiftedKey + "WindSpeed", shifted.windSpeed);
                    parameterStore.SetValue(binder.GetGroupPath(), shiftedKey + "NoiseScale", shifted.noiseScale);
                    parameterStore.SetValue(binder.GetGroupPath(), shiftedKey + "NoiseIntensity", shifted.noiseIntensity);
                    parameterStore.SetValue(binder.GetGroupPath(), shiftedKey + "Coverage", shifted.coverage);
                    parameterStore.SetValue(binder.GetGroupPath(), shiftedKey + "Erosion", shifted.erosion);
                    parameterStore.SetValue(binder.GetGroupPath(), shiftedKey + "NoiseFeather", shifted.noiseFeather);
                    parameterStore.SetValue(binder.GetGroupPath(), shiftedKey + "DistortionAmount", shifted.distortionAmount);
                    parameterStore.SetValue(binder.GetGroupPath(), shiftedKey + "HeightFalloff", shifted.heightFalloff);
                }
                parameterStore.SetValue(binder.GetGroupPath(), p + "FogVolumes/Count", static_cast<int>(volumes.size()));
                isErased = true;
                if (isNodeOpen)
                {
                    ImGui::TreePop();
                }
                ImGui::PopID();
                break;
            }

            if (isNodeOpen)
            {
                binder.Draw(vp + "IsVisible", "デバッグ描画で形を出す");
                binder.Draw(vp + "Type", "形 (0 = 球、1 = 箱)");
                binder.Draw(vp + "Position", "位置");
                binder.Draw(vp + "Rotation", "回転 (度)");
                binder.Draw(vp + "Scale", "大きさ (球は半径)");
                binder.Draw(vp + "Color", "散乱の色");
                binder.Draw(vp + "Density", "濃さ");
                binder.Draw(vp + "BlendDistance", "境目のぼかし");
                binder.Draw(vp + "WindDirection", "風の向き");
                binder.Draw(vp + "WindSpeed", "風の速さ");
                binder.Draw(vp + "NoiseScale", "ノイズの大きさ");
                binder.Draw(vp + "NoiseIntensity", "ノイズの強さ");
                binder.Draw(vp + "Coverage", "霧の量");
                binder.Draw(vp + "Erosion", "縁の削り");
                binder.Draw(vp + "NoiseFeather", "ノイズの境目のぼかし");
                binder.Draw(vp + "DistortionAmount", "流れのゆがみ");
                binder.Draw(vp + "HeightFalloff", "上へ薄くなる速さ");

                ImGui::TreePop();
            }
            ImGui::PopID();
        }

        if (isErased)
        {
            BindFogVolumes(binder);
        }
    }
}

void PostEffectManager::DrawFogVolumeShapes() const
{
    if (!volumetricFogPass_) return;

    const auto& volumes = volumetricFogPass_->GetFogVolumesData();
    for (const auto& vol : volumes)
    {
        if (!vol.isVisible) continue;

        Vector4 drawColor = { vol.color.x, vol.color.y, vol.color.z, 1.0f };
        if (drawColor.x == 0.0f && drawColor.y == 0.0f && drawColor.z == 0.0f)
        {
            drawColor = { 1.0f, 1.0f, 1.0f, 1.0f };
        }

        if (vol.type == 0)
        {
            float radius = (std::max)(vol.scale.x, 0.1f);
            DebugDraw::DrawSphere(vol.position, radius, drawColor);
        }
        else if (vol.type == 1)
        {
            Matrix4x4 rotationMatrix = Matrix4x4::MakeRotateXYZ({
                Math::ToRadians(vol.rotation.x),
                Math::ToRadians(vol.rotation.y),
                Math::ToRadians(vol.rotation.z)
                });
            Vector3 fullSize = { vol.scale.x * 2.0f, vol.scale.y * 2.0f, vol.scale.z * 2.0f };
            DebugDraw::DrawOBB(vol.position, fullSize, rotationMatrix, drawColor);
        }
    }
}

}
