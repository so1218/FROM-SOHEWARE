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
#include "SRVManager.h"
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
    // RenderCoordinatorの初期化
    renderCoordinator_ = std::make_unique<RenderCoordinator>();
    renderCoordinator_->Initialize(
        engine->GetSwapChain(),
        engine->GetRTVManager(),
        engine->GetOffscreenRTVManager(),
        engine->GetCommandManager(),
        engine->GetRenderContext(),
        engine->GetDSVManager()
    );

    // PostEffectManagerの初期化
    uint32_t offscreenDsvIndex = renderCoordinator_->GetOffscreenDsvIndex();
    uint32_t offscreenDepthSrvIndex = engine->GetDSVManager()->GetDSVTextureSRVIndex(offscreenDsvIndex);
    offscreenDepthSrvIndex_ = offscreenDepthSrvIndex;
    
    postEffectManager_ = std::make_unique<PostEffectManager>();
    postEffectManager_->Initialize(
        engine,
        engine->GetRootSignatureManager(),
        engine->GetPSOManager(),
        engine->GetSRVManager(),
        offscreenDepthSrvIndex
    );

    // ShadowMapの初期化
    shadowMap_ = std::make_unique<ShadowMap>();
    shadowMap_->Initialize(
        engine->GetGraphicsDevice()->GetDevice(),
        engine->GetSRVManager()
    );

    // ワールドインタラクションパスの初期化
    worldInteractionPass_ = std::make_unique<WorldInteractionPass>();
    worldInteractionPass_->Initialize(engine, engine->GetPSOManager());

    // 草の延焼
    grassFirePass_ = std::make_unique<GrassFirePass>();
    grassFirePass_->Initialize(engine, engine->GetPSOManager());

    // パスごとの GPU 時間
    gpuProfiler_ = std::make_unique<GpuProfiler>();
    gpuProfiler_->Initialize(engine->GetGraphicsDevice()->GetDevice(), engine->GetCommandManager()->GetCommandQueue());

    // 途中のバッファを見るデバッグ表示
    bufferViewer_ = std::make_unique<BufferViewer>();
    bufferViewer_->Initialize(engine);

    // カリングの前後の数と、シーンの GPU の統計
    renderStatistics_ = std::make_unique<RenderStatistics>();
    renderStatistics_->Initialize(engine->GetGraphicsDevice()->GetDevice());
}

void RenderPipeline::Render(Engine* engine, RendererManager* rendererManager, CommandManager* commandManager, const RenderCameraState& cameraState)
{
    auto* cmdList = commandManager->GetCommandList();

    GpuProfiler* profiler = gpuProfiler_.get();
    profiler->BeginFrame(commandManager->GetCompletedFenceValue());
    renderStatistics_->BeginFrame(commandManager->GetCompletedFenceValue());
    const uint32_t frameScope = profiler->BeginScope(cmdList, "フレーム全体");

    auto* lightManager = engine->GetLightManager();

    // ライトの方向を取得 
    Vector3 lightDir = lightManager->GetDirectionalLightData()[0].direction;

    // カスケード行列の計算・更新
    lightManager->UpdateCascadedShadows(
        lightDir,
        cameraState.view,       
        cameraState.projection, 
        cameraState.nearClip,        
        cameraState.farClip          
    );

    // カリング用フラスタムを更新
    rendererManager->UpdateCullingFrustums();

    // 地形ハイトマップのSRVインデックスを取得
    uint32_t heightMapSRV = rendererManager->GetTerrainHeightMapSRVIndex();

    // ハイトマップが有効な場合のみ WorldInteractionPass を実行
    if (heightMapSRV != 0)
    {
        GpuProfileScope profileScope(profiler, cmdList, "体の跡");

        // WorldInteractionSystem から渡された定数パラメータを Pass に渡す
        worldInteractionPass_->SetConstants(rendererManager->GetWorldInteractionConstants());

        // エンティティリストの転送
        worldInteractionPass_->UpdateEntities(rendererManager->GetInteractionEntities());

        // ワールドインタラクションパスの実行
        Vector2 interactionCenterXZ = rendererManager->GetWorldInteractionCenter();
        worldInteractionPass_->Execute(cmdList, heightMapSRV, interactionCenterXZ);

        // 描画側(Draw3D)に最新のインタラクションテクスチャのデータ・SRVを渡す
        rendererManager->SetWorldInteractionData(
            worldInteractionPass_->GetCurrentSRVIndex(),
            worldInteractionPass_->GetWorldSize(),
            interactionCenterXZ,
            worldInteractionPass_->GetConstantBufferAddress()
        );
    }
    else
    {
        // 地形がないシーンではデフォルト値をセット
        rendererManager->SetWorldInteractionData(0, 0.0f, Vector2(0.0f, 0.0f), 0);
    }

    // 草の燃え具合を進める
    {
        GpuProfileScope profileScope(profiler, cmdList, "草の延焼");
        grassFirePass_->Execute(cmdList, rendererManager->GetGrassFireSettings(), rendererManager->GetGrassIgnitions(),
            rendererManager->GetGrassFireDensityMapSrvIndex(), rendererManager->ConsumeGrassFireReset());
    }
    rendererManager->ClearGrassIgnitions();
    rendererManager->SetGrassFireData(grassFirePass_->GetCurrentSRVIndex(), grassFirePass_->GetConstantBufferAddress());
    rendererManager->SetGrassFireReadback(grassFirePass_->GetReadbackValues(), grassFirePass_->GetBurntReadbackValues(), GrassFirePass::kReadbackResolution);

    // シャドウパス
    {
        GpuProfileScope profileScope(profiler, cmdList, "影 (カスケード)");

        shadowMap_->TransitionToDepthWrite(cmdList); // ループの前に1回だけバリア

        // バッチの事前準備（1回だけ実行）
        rendererManager->PrepareShadowBatches();

        // カスケードごとの描画
        for (uint32_t i = 0; i < ShadowMap::kNumCascades; ++i)
        {
            shadowMap_->BeginPass(cmdList, i);

            rendererManager->DrawSceneForShadow(i);
        }

        shadowMap_->TransitionToRead(cmdList); // ループの後に1回だけバリア
    }

    // オフスクリーンパス
    {
        GpuProfileScope profileScope(profiler, cmdList, "シーン");

        renderCoordinator_->BeginOffscreenRender();
        renderStatistics_->BeginPipelineStatistics(cmdList);

        rendererManager->Draw3D();

        renderStatistics_->EndPipelineStatistics(cmdList);
        renderCoordinator_->EndOffscreenRender();
    }

    // ポストエフェクトの前に、深度バッファをSRVとして読み取れるように遷移
    renderCoordinator_->TransitionDepthToShaderResource();

    // ポストエフェクトパス
    {
        GpuProfileScope profileScope(profiler, cmdList, "ポストエフェクト");
        postEffectManager_->ExecutePostEffects(cmdList);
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
            viewerScope.emplace(profiler, cmdList, "バッファビューアー");
        }
        bufferViewer_->Execute(cmdList, viewerInputs);
    }

    // ポストエフェクトが終わったら、深度バッファを書き込み可能に戻す
    renderCoordinator_->TransitionDepthToDepthWrite();

    // 最終合成・トーンマップパス
    {
        GpuProfileScope profileScope(profiler, cmdList, "最終合成と UI");

        renderCoordinator_->BeginFrame();
        postEffectManager_->BeginFinalComposite(cmdList);
        rendererManager->DrawFullScreenQuadWithOffscreenTexture();

        rendererManager->DrawUI();

        postEffectManager_->EndFinalComposite(cmdList);
    }

    // バックバッファへの転送
    D3D12_CPU_DESCRIPTOR_HANDLE backBufferRTV = engine->GetRTVManager()->GetCurrentBackBufferRTVCPUHandle(engine->GetSwapChain());
    cmdList->OMSetRenderTargets(1, &backBufferRTV, FALSE, nullptr);

#ifdef ENABLE_IMGUI
    // 表示の切り替えに関係なく、このフレームで開いた Scene ウィンドウは必ず閉じる
    engine->GetDebugGuiManager()->EndSceneView();

    if (ImGuiManager::IsGuiVisible())
    {
        // GUI オン時: ImGuiのエディタドッキング画面として描画
        GpuProfileScope profileScope(profiler, cmdList, "ImGui");
        ID3D12DescriptorHeap* heaps[] = { engine->GetSRVManager()->GetSRVHeap() };
        cmdList->SetDescriptorHeaps(_countof(heaps), heaps);
        ImGuiManager::EndFrame(cmdList);
    }
    else
    {
        // GUI オフ時: 全画面にゲーム結果を直接描画 
        cmdList->RSSetViewports(1, &engine->GetRenderContext()->GetOutputViewport());
        cmdList->RSSetScissorRects(1, &engine->GetRenderContext()->GetOutputScissorRect());
        rendererManager->DrawFinalResult(postEffectManager_->GetFinalPassSRVIndex());

        // ImGuiの内部コマンドをクリアするためRenderだけ呼び出す
        ImGui::Render();
    }
#else
    // 製品版
    cmdList->RSSetViewports(1, &engine->GetRenderContext()->GetOutputViewport());
    cmdList->RSSetScissorRects(1, &engine->GetRenderContext()->GetOutputScissorRect());
    rendererManager->DrawFinalResult(postEffectManager_->GetFinalPassSRVIndex());
#endif

    profiler->EndScope(cmdList, frameScope);
    profiler->ResolveFrame(cmdList);
    renderStatistics_->ResolveFrame(cmdList);

    renderCoordinator_->EndFrame();

    // GPU がこのフェンスの値まで終えたら、測った値を読む
    profiler->OnFrameSubmitted(commandManager->GetLastSignaledFenceValue());
    renderStatistics_->OnFrameSubmitted(commandManager->GetLastSignaledFenceValue());
}

uint32_t RenderPipeline::GetWorldInteractionSRVIndex() const 
{ 
    return worldInteractionPass_->GetCurrentSRVIndex();
}

}