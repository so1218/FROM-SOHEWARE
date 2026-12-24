#include "pch.h"
#include "Engine.h"
#include "ProjectConfig.h"
#include "Window.h"
#include "FrameLimiter.h"
#include "GraphicsDevice.h"
#include "CommandManager.h"
#include "SwapChain.h"
#include "DescriptorHeapManager.h"
#include "RTVManager.h"
#include "FrameConstants.h"
#include "RenderContext.h"
#include "ShaderManager.h"
#include "RootSignatureManager.h"
#include "PSOManager.h"
#include "DebugCamera.h"
#include "DebugGuiManager.h"
#include "AudioDevice.h"
#include "DebugLayerManager.h"
#include "Logger.h"
#include "Input.h"
#include "ImGuiManager.h"
#include "ShapeGenerator.h"
#include "DSVManager.h"
#include "TimeManager.h"
#include "ModelManager.h"
#include "TextureManager.h"
#include "AudioManager.h"
#include "AnimationManager.h"
#include "ParameterStore.h"
#include "DebugDraw.h"
#include "ShaderDescriptorHeap.h"
#include "EnvironmentManager.h"
#include "AudioPlayer.h"
#include "FontManager.h"

#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dxguid.lib")
#pragma comment(lib, "dxcompiler.lib")
#pragma comment(lib, "xaudio2.lib")
#pragma comment(lib, "winmm.lib")

namespace FS
{

uint32_t Engine::sClientWidth = 1280;
uint32_t Engine::sClientHeight = 720;

Engine::Engine() = default;

Engine::~Engine()
{
    Finalize();
}

void Engine::Finalize()
{
    if (isFinalized_ || !commandManager_) return;
    isFinalized_ = true;
    LOG_INFO("エンジンを終了する");

    // GPUが使い終わるのを待ってから片付ける
    commandManager_->WaitForGPU();

    ModelManager::GetInstance().Clear();
    FontManager::GetInstance().Clear();
    EnvironmentManager::GetInstance().Finalize();
    ImGuiManager::Finalize();
    Input::GetInstance().Finalize();
    AudioDevice::GetInstance().Finalize();

    frameLimiter_->Finalize();
    rendererManager_->Finalize();

    // CloseWindowは最小化するだけなので、DestroyWindowで閉じる
    if (IsWindow(window_->GetHwnd()))
    {
        DestroyWindow(window_->GetHwnd());
    }
    CoUninitialize();
}

void Engine::Initialize(const ProjectConfig& config)
{
    [[maybe_unused]] const auto startTime = std::chrono::steady_clock::now();

    InitializePlatform(config);
    InitializeGraphics();
    InitializeRenderer();
    InitializeResources();
    InitializeAudio();
    InitializeDevelopmentTools();

    // 時間帯と天気
    EnvironmentManager::GetInstance().Initialize(this);

    LOG_INFO("エンジンを起動した: {:.2f} 秒", SecondsSince(startTime));
}

void Engine::SetSceneCamera(Camera* sceneCamera)
{
    RenderCameraState camera{
        sceneCamera->GetViewMatrix(),
        sceneCamera->GetProjectionMatrix(),
        sceneCamera->GetTranslation(),
        sceneCamera->GetNearClip(),
        sceneCamera->GetFarClip()
    };

#ifdef ENABLE_DEBUG_CAMERA
    // デバッグカメラはエディターを出しているときだけ使い、ゲーム画面では必ずシーンのカメラで描く
    if (!ImGuiManager::IsGuiVisible())
    {
        debugCamera_->SetEnabled(false);
    }
    else if (Input::GetInstance().IsKeyTriggered(DIK_Y))
    {
        debugCamera_->SetEnabled(!debugCamera_->IsEnabled());
    }

    if (debugCamera_->IsEnabled())
    {
        camera.view = debugCamera_->GetViewMatrix();
        camera.projection = debugCamera_->GetProjectionMatrix();
        camera.eyePosition = debugCamera_->GetCameraWorldPosition();

#ifdef ENABLE_DEBUG_DRAW
        // シーンのカメラが映している範囲
        DebugDraw::DrawFrustum(sceneCamera->GetViewProjectionMatrix(), { 1.0f, 1.0f, 0.0f, 1.0f });
#endif
    }
#endif

#ifdef ENABLE_IMGUI
    // ギズモとゲーム画面のクリックで選ぶ処理は、実際に描いているカメラに合わせる
    ImGuiManager::SetGizmoCamera(camera.view, camera.projection);
#endif

    SetCameraState(camera);
}

void Engine::SetCameraState(const RenderCameraState& camera)
{
    camera_ = camera;

    frameConstants_->Update(camera.view, camera.projection, camera.eyePosition,
        camera.nearClip, camera.farClip,
        lightManager_->GetDirectionalLightData()[0]);

    rendererManager_->SetCameraState(camera.view, camera.projection, camera.eyePosition);
    // GPUカリングもカリングを止めた時のカメラで行う
    frameConstants_->SetCullingView(rendererManager_->GetCullingViewProjection(), rendererManager_->GetCullingCameraPosition());

#ifdef ENABLE_DEBUG_DRAW
    if (rendererManager_->IsCullingFrozen())
    {
        DebugDraw::DrawFrustum(rendererManager_->GetCullingViewProjection(), { 0.3f, 0.9f, 1.0f, 1.0f });
    }
#endif

    Vector3 camUp = { camera.view.m[0][1], camera.view.m[1][1], camera.view.m[2][1] };
    Vector3 camFront = { camera.view.m[0][2], camera.view.m[1][2], camera.view.m[2][2] };
    AudioPlayer::GetInstance().SetListener(camera.eyePosition, camFront, camUp);
}

void Engine::BeginFrame()
{
    TimeManager::GetInstance().Update();
    Input::GetInstance().Update();

    ImGuiManager::BeginFrame();

#ifdef ENABLE_IMGUI
    debugGuiManager_->BeginFrame();
#endif

    lightManager_->BeginFrame();

    debugCamera_->Update();

    AudioPlayer::GetInstance().Update();

    GetPostEffectManager()->Update(camera_.view, camera_.projection, camera_.eyePosition);

#ifdef ENABLE_IMGUI
    debugGuiManager_->BeginSceneView(shaderDescriptorHeap_.get(), GetPostEffectManager()->GetFinalPassSRVIndex());
#endif
    rendererManager_->BeginFrame();
}

void Engine::EndFrame()
{
#ifdef ENABLE_IMGUI
    // シーンの調整の項目を描き終えてから、アウトライナーとメニューを描く
    debugGuiManager_->EndFrame();
#endif

    // コードが登録したライトとギズモで動かした値がそろってから、置いたライトを空いた枠に入れる
    lightManager_->SubmitPlacedLights(camera_.eyePosition);

    // このフレームに登録されたライトがそろってから、位置を表示する
    lightManager_->DrawDebugLights();

    renderPipeline_->Render(this, rendererManager_.get(), commandManager_.get(), camera_);

    frameLimiter_->WaitNextFrame();

    // GPUが使い終わったアップロード用のバッファを捨てる
    textureLoader_->OnFrameEnd(
        commandManager_->GetLastSignaledFenceValue(),
        commandManager_->GetCompletedFenceValue());
}

void Engine::InitializePlatform(const ProjectConfig& config)
{
    CoInitializeEx(0, COINIT_MULTITHREADED);
    Logger::GetInstance().Initialize();
    ParameterStore::GetInstance().LoadFiles();

    // 自分でDPIを扱わないと、Windowsの拡大表示でウィンドウ全体が引き伸ばされてぼやける
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    DecideClientSize(config);

    window_ = std::make_unique<Window>(GetClientWidth(), GetClientHeight());
    window_->Create(config.windowTitle, config.isFullscreen);
    LOG_INFO("画面の大きさ: {}x{}、{}", GetClientWidth(), GetClientHeight(), config.isFullscreen ? "フルスクリーン" : "ウィンドウ");

    Input::GetInstance().Initialize(window_->GetHInstance(), window_->GetHwnd());
    TimeManager::GetInstance().Initialize();

    frameLimiter_ = std::make_unique<FrameLimiter>(config.targetFPS);
    frameLimiter_->Initialize(window_->GetHwnd());
}

void Engine::DecideClientSize(const ProjectConfig& config)
{
    if (config.isFullscreen)
    {
        // フルスクリーンはメインモニターの解像度で描く
        MONITORINFO monitorInfo = { sizeof(MONITORINFO) };
        GetMonitorInfo(MonitorFromPoint({ 0, 0 }, MONITOR_DEFAULTTOPRIMARY), &monitorInfo);
        sClientWidth = monitorInfo.rcMonitor.right - monitorInfo.rcMonitor.left;
        sClientHeight = monitorInfo.rcMonitor.bottom - monitorInfo.rcMonitor.top;
    }
    else
    {
        // 窓はWindowsの拡大率に合わせて大きくし、そのまま描く解像度にする
        const float dpiScale = static_cast<float>(GetDpiForSystem()) / USER_DEFAULT_SCREEN_DPI;
        sClientWidth = static_cast<uint32_t>(static_cast<float>(config.width) * dpiScale);
        sClientHeight = static_cast<uint32_t>(static_cast<float>(config.height) * dpiScale);
    }
}

void Engine::InitializeGraphics()
{
#ifdef _DEBUG
    DebugLayerManager::GetInstance().Initialize();
#endif

    graphicsDevice_ = std::make_unique<GraphicsDevice>();
    graphicsDevice_->Initialize();

    commandManager_ = std::make_unique<CommandManager>();
    commandManager_->Initialize(graphicsDevice_->GetDevice());

    swapChain_ = std::make_unique<SwapChain>();
    // スワップチェーンは実際のウィンドウの大きさで作り、フルスクリーンならモニターの解像度になる
    swapChain_->Initialize(window_->GetHwnd(), commandManager_->GetCommandQueue(),
        window_->GetClientWidth(), window_->GetClientHeight(), graphicsDevice_->GetDXGIFactory());
    swapChain_->SetSyncInterval(frameLimiter_->GetSyncInterval());

    descriptorManager_ = std::make_unique<DescriptorHeapManager>();

    shaderDescriptorHeap_ = std::make_unique<ShaderDescriptorHeap>();
    shaderDescriptorHeap_->Initialize(graphicsDevice_->GetDevice());

    dsvManager_ = std::make_unique<DSVManager>();
    dsvManager_->Initialize(graphicsDevice_->GetDevice(), descriptorManager_.get(), shaderDescriptorHeap_.get());

    rtvManager_ = std::make_unique<RTVManager>();
    rtvManager_->Initialize(graphicsDevice_->GetDevice(), swapChain_->GetSwapChain(), descriptorManager_.get());

    offscreenRTVManager_ = std::make_unique<OffscreenRTVManager>();
    offscreenRTVManager_->Initialize(graphicsDevice_->GetDevice(), shaderDescriptorHeap_.get(), descriptorManager_.get());

    lightManager_ = std::make_unique<LightManager>();
    lightManager_->Initialize(graphicsDevice_->GetDevice());

    frameConstants_ = std::make_unique<FrameConstants>();
    frameConstants_->Initialize(graphicsDevice_->GetDevice());
}

void Engine::InitializeRenderer()
{
    renderContext_ = std::make_unique<RenderContext>(GetClientWidth(), GetClientHeight(),
        window_->GetClientWidth(), window_->GetClientHeight());

    shaderManager_ = std::make_unique<ShaderManager>();
    shaderManager_->Initialize();

    rootSignatureManager_ = std::make_unique<RootSignatureManager>();
    rootSignatureManager_->Initialize(graphicsDevice_->GetDevice());

    psoManager_ = std::make_unique<PSOManager>();
    psoManager_->Initialize(
        graphicsDevice_->GetDevice(),
        shaderManager_.get(),
        rootSignatureManager_.get()
    );

    renderPipeline_ = std::make_unique<RenderPipeline>();
    renderPipeline_->Initialize(this);
}

void Engine::InitializeResources()
{
    textureLoader_ = std::make_unique<TextureLoader>();
    textureLoader_->Initialize(
        graphicsDevice_->GetDevice(),
        commandManager_->GetCommandList(),
        shaderDescriptorHeap_.get()
    );

    rendererManager_ = std::make_unique<RendererManager>();
    rendererManager_->Initialize(
        graphicsDevice_.get(),
        commandManager_.get(),
        psoManager_.get(),
        rootSignatureManager_.get(),
        textureLoader_.get(),
        shaderDescriptorHeap_.get(),
        lightManager_.get(),
        frameConstants_.get(),
        GetPostEffectManager(),
        renderPipeline_->GetRenderCoordinator(),
        GetClientWidth(),
        GetClientHeight(),
        GetShadowMap()
    );
    rendererManager_->SetRenderStatistics(renderPipeline_->GetRenderStatistics());
    rendererManager_->SetGpuProfiler(renderPipeline_->GetGpuProfiler());

    // モデルは読むときにテクスチャを名前で引くので、テクスチャを先に読む
    TextureManager::GetInstance().LoadAllTextures(this);
    ModelManager::GetInstance().LoadAllModels(this);
    AnimationManager::GetInstance().LoadAllAnimations();

    FontManager::GetInstance().LoadFromCSV(this);

    particleSystem_ = std::make_unique<ParticleSystem>(this);
    particleSystem_->Initialize();
}

void Engine::InitializeDevelopmentTools()
{
    // ImGuiはSRVのヒープを使い、デバッグ描画はRendererManagerに線を送るので、描画の準備ができてから
    ID3D12DescriptorHeap* srvHeap = shaderDescriptorHeap_->GetHeap();
    ImGuiManager::Initialize(window_->GetHwnd(), graphicsDevice_->GetDevice(),
        rtvManager_->GetRTVDesc(), swapChain_->GetSwapChainDesc(), srvHeap,
        srvHeap->GetCPUDescriptorHandleForHeapStart(),
        srvHeap->GetGPUDescriptorHandleForHeapStart()
    );

#ifdef ENABLE_DEBUG_DRAW
    DebugDraw::Initialize(rendererManager_.get());
#endif

    debugCamera_ = std::make_unique<DebugCamera>();
    debugCamera_->Initialize();

    debugGuiManager_ = std::make_unique<DebugGuiManager>();
    debugGuiManager_->Initialize(this, lightManager_.get(), debugCamera_.get());
}

void Engine::InitializeAudio()
{
    AudioDevice::GetInstance().Initialize();
    AudioManager::Initialize();
}

}
