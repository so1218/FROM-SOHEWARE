#include "pch.h"
#include "RenderPipeline.h"
#include "Engine.h" 
#include "GraphicsDevice.h"
#include "SwapChain.h"
#include "RTVManager.h"
#include "RenderContext.h"
#include "RootSignatureManager.h"
#include "PSOManager.h"
#include "DebugGuiManager.h"
#include "ShadowMap.h"
#include "PostEffectManager.h"
#include "RenderCoordinator.h"
#include "RendererManager.h"
#include "CommandManager.h"
#include "ImGuiManager.h"
#include "ShaderDescriptorHeap.h"
#include "DSVManager.h"
#include "WorldInteractionPass.h"
#include "GrassFirePass.h"
#include "GpuProfiler.h"
#include "BufferViewer.h"
#include "RenderStatistics.h"
#include "VolumetricFogPass.h"

namespace FS
{

RenderPipeline::RenderPipeline() = default;
RenderPipeline::~RenderPipeline() = default;

void RenderPipeline::Initialize(Engine* engine)
{
    renderCoordinator_ = std::make_unique<RenderCoordinator>();
    renderCoordinator_->Initialize(
        engine->GetSwapChain(),
        engine->GetRTVManager(),
        engine->GetOffscreenRTVManager(),
        engine->GetCommandManager(),
        engine->GetRenderContext(),
        engine->GetDSVManager()
    );

    uint32_t offscreenDsvIndex = renderCoordinator_->GetOffscreenDsvIndex();
    uint32_t offscreenDepthSrvIndex = engine->GetDSVManager()->GetDSVTextureSRVIndex(offscreenDsvIndex);
    offscreenDepthSrvIndex_ = offscreenDepthSrvIndex;
    
    postEffectManager_ = std::make_unique<PostEffectManager>();
    postEffectManager_->Initialize(
        engine,
        engine->GetRootSignatureManager(),
        engine->GetPSOManager(),
        engine->GetShaderDescriptorHeap(),
        offscreenDepthSrvIndex
    );

    shadowMap_ = std::make_unique<ShadowMap>();
    shadowMap_->Initialize(
        engine->GetGraphicsDevice()->GetDevice(),
        engine->GetShaderDescriptorHeap()
    );

    worldInteractionPass_ = std::make_unique<WorldInteractionPass>();
    worldInteractionPass_->Initialize(engine, engine->GetPSOManager());

    // 草の延焼
    grassFirePass_ = std::make_unique<GrassFirePass>();
    grassFirePass_->Initialize(engine, engine->GetPSOManager());

    // パスごとのGPU時間
    gpuProfiler_ = std::make_unique<GpuProfiler>();
    gpuProfiler_->Initialize(engine->GetGraphicsDevice()->GetDevice(), engine->GetCommandManager()->GetCommandQueue());

    // 途中のバッファを見るデバッグ表示
    bufferViewer_ = std::make_unique<BufferViewer>();
    bufferViewer_->Initialize(engine);

    // カリングの前後の数と、シーンのGPUの統計
    renderStatistics_ = std::make_unique<RenderStatistics>();
    renderStatistics_->Initialize(engine->GetGraphicsDevice()->GetDevice());
}

void RenderPipeline::Render(Engine* engine, RendererManager* rendererManager, CommandManager* commandManager, const RenderCameraState& cameraState)
{
    auto* commandList = commandManager->GetCommandList();

    GpuProfiler* profiler = gpuProfiler_.get();
    profiler->BeginFrame(commandManager->GetCompletedFenceValue());
    renderStatistics_->BeginFrame(commandManager->GetCompletedFenceValue());
    const uint32_t frameScope = profiler->BeginScope(commandList, "フレーム全体");

    auto* lightManager = engine->GetLightManager();

    Vector3 lightDirection = lightManager->GetDirectionalLightData()[0].direction;

    lightManager->UpdateCascadedShadows(
        lightDirection,
        cameraState.view,       
        cameraState.projection, 
        cameraState.nearClip,        
        cameraState.farClip          
    );

    rendererManager->UpdateCullingFrustums();

    uint32_t heightMapSRV = rendererManager->GetTerrainHeightMapSRVIndex();

    if (heightMapSRV != 0)
    {
        GpuProfileScope profileScope(profiler, commandList, "体の跡");

        worldInteractionPass_->SetConstants(rendererManager->GetWorldInteractionConstants());

        worldInteractionPass_->UpdateEntities(rendererManager->GetInteractionEntities());

        Vector2 interactionCenterXZ = rendererManager->GetWorldInteractionCenter();
        worldInteractionPass_->Execute(commandList, heightMapSRV, interactionCenterXZ);

        rendererManager->SetWorldInteractionData(
            worldInteractionPass_->GetCurrentSRVIndex(),
            worldInteractionPass_->GetWorldSize(),
            interactionCenterXZ,
            worldInteractionPass_->GetConstantBufferAddress()
        );
    }
    else
    {
        // 地形がないシーンでは跡の地図を使わないので、0を渡す
        rendererManager->SetWorldInteractionData(0, 0.0f, Vector2(0.0f, 0.0f), 0);
    }

    // 草の燃え具合を進める
    {
        GpuProfileScope profileScope(profiler, commandList, "草の延焼");
        grassFirePass_->Execute(commandList, rendererManager->GetGrassFireSettings(), rendererManager->GetGrassIgnitions(),
            rendererManager->GetGrassFireDensityMapSrvIndex(), rendererManager->ConsumeGrassFireReset());
    }
    rendererManager->ClearGrassIgnitions();
    rendererManager->SetGrassFireData(grassFirePass_->GetCurrentSRVIndex(), grassFirePass_->GetConstantBufferAddress());
    rendererManager->SetGrassFireReadback(grassFirePass_->GetReadbackValues(), grassFirePass_->GetBurntReadbackValues(), GrassFirePass::kReadbackResolution);

    {
        GpuProfileScope profileScope(profiler, commandList, "影 (カスケード)");

        shadowMap_->TransitionToDepthWrite(commandList);

        // バッチはカスケードで同じなので、ループの前に1回だけ作る
        rendererManager->PrepareShadowBatches();

        for (uint32_t i = 0; i < ShadowMap::kNumCascades; ++i)
        {
            shadowMap_->BeginPass(commandList, i);

            rendererManager->DrawSceneForShadow(i);
        }

        shadowMap_->TransitionToRead(commandList);
    }

    {
        GpuProfileScope profileScope(profiler, commandList, "シーン");

        renderCoordinator_->BeginOffscreenRender();
        renderStatistics_->BeginPipelineStatistics(commandList);

        rendererManager->Draw3D();

        renderStatistics_->EndPipelineStatistics(commandList);
        renderCoordinator_->EndOffscreenRender();
    }

    renderCoordinator_->TransitionDepthToShaderResource();

    {
        GpuProfileScope profileScope(profiler, commandList, "ポストエフェクト");
        postEffectManager_->ExecutePostEffects(commandList);
    }

    // 深度を読める間に、途中のバッファを表示用の画像に直す
    {
        BufferViewer::Inputs viewerInputs;
        viewerInputs.depthSrvIndex = offscreenDepthSrvIndex_;
        viewerInputs.normalSrvIndex = engine->GetOffscreenRTVManager()->GetOffscreenSRVIndex(static_cast<uint32_t>(GBufferIndex::Normal));
        viewerInputs.shadowMap = shadowMap_.get();
        viewerInputs.volumetricFogPass = postEffectManager_->GetVolumetricFogPass();
        viewerInputs.isVolumetricFogEnabled = postEffectManager_->GetCompositeSettings()->enableVolumetricFog != 0;
        viewerInputs.interactionSrvIndex = rendererManager->GetWorldInteractionSRVIndex();
        viewerInputs.interactionWidth = worldInteractionPass_->GetWidth();
        viewerInputs.interactionHeight = worldInteractionPass_->GetHeight();
        viewerInputs.nearClip = cameraState.nearClip;
        viewerInputs.farClip = cameraState.farClip;

        // 閉じているフレームは何もしないので、表にも出さない
        std::optional<GpuProfileScope> viewerScope;
        if (bufferViewer_->IsRequested())
        {
            viewerScope.emplace(profiler, commandList, "バッファビューアー");
        }
        bufferViewer_->Execute(commandList, viewerInputs);
    }

    renderCoordinator_->TransitionDepthToDepthWrite();

    {
        GpuProfileScope profileScope(profiler, commandList, "最終合成と UI");

        renderCoordinator_->BeginFrame();
        postEffectManager_->BeginFinalComposite(commandList);
        rendererManager->DrawFullScreenQuadWithOffscreenTexture();

        rendererManager->DrawUI();

        postEffectManager_->EndFinalComposite(commandList);
    }

    // ここからはバックバッファに描く
    D3D12_CPU_DESCRIPTOR_HANDLE backBufferRTV = engine->GetRTVManager()->GetCurrentBackBufferRTVCPUHandle(engine->GetSwapChain());
    commandList->OMSetRenderTargets(1, &backBufferRTV, FALSE, nullptr);

#ifdef ENABLE_IMGUI
    // 表示の切り替えに関係なく、このフレームで開いたSceneウィンドウは必ず閉じる
    engine->GetDebugGuiManager()->EndSceneView();

    if (ImGuiManager::IsGuiVisible())
    {
        GpuProfileScope profileScope(profiler, commandList, "ImGui");
        ID3D12DescriptorHeap* heaps[] = { engine->GetShaderDescriptorHeap()->GetHeap() };
        commandList->SetDescriptorHeaps(_countof(heaps), heaps);
        ImGuiManager::EndFrame(commandList);
    }
    else
    {
        commandList->RSSetViewports(1, &engine->GetRenderContext()->GetOutputViewport());
        commandList->RSSetScissorRects(1, &engine->GetRenderContext()->GetOutputScissorRect());
        rendererManager->DrawFinalResult(postEffectManager_->GetFinalPassSRVIndex());

        // 描かなくても、ImGuiのフレームを終えるためにRenderだけ呼ぶ
        ImGui::Render();
    }
#else
    commandList->RSSetViewports(1, &engine->GetRenderContext()->GetOutputViewport());
    commandList->RSSetScissorRects(1, &engine->GetRenderContext()->GetOutputScissorRect());
    rendererManager->DrawFinalResult(postEffectManager_->GetFinalPassSRVIndex());
#endif

    profiler->EndScope(commandList, frameScope);
    profiler->ResolveFrame(commandList);
    renderStatistics_->ResolveFrame(commandList);

    renderCoordinator_->EndFrame();

    // GPUがこのフェンスの値まで終えたら、測った値を読む
    profiler->OnFrameSubmitted(commandManager->GetLastSignaledFenceValue());
    renderStatistics_->OnFrameSubmitted(commandManager->GetLastSignaledFenceValue());
}

uint32_t RenderPipeline::GetWorldInteractionSRVIndex() const 
{ 
    return worldInteractionPass_->GetCurrentSRVIndex();
}

}