#pragma once
#include "Matrix4x4.h"
#include "Vector3.h" 

namespace FS
{

class Engine;
class ShadowMap;
class PostEffectManager;
class RenderCoordinator;
class CommandManager;
class RendererManager;
class SRVManager;
class RTVManager;
class SwapChain;
class RenderContext;
class DebugGuiManager;
class FluidSimulationPass;
class WorldInteractionPass;
class GrassFirePass;
class GpuProfiler;
class BufferViewer;
class RenderStatistics;

// カメラ情報をまとめる構造体
struct RenderCameraState 
{
    Matrix4x4 view;
    Matrix4x4 projection;
    Vector3 eyePos;
    float nearClip;
    float farClip;
};

class RenderPipeline
{
public:
    RenderPipeline();
    ~RenderPipeline();

    // 初期化
    void Initialize(Engine* engine);

    // エンジンから毎フレーム呼ばれる描画の元締め
    void Render(Engine* engine,
        RendererManager* rendererManager,
        CommandManager* commandManager,
        const RenderCameraState& cameraState);

    // Engine側からアクセスが必要な場合のゲッター
    ShadowMap* GetShadowMap() const { return shadowMap_.get(); }
    PostEffectManager* GetPostEffectManager() const { return postEffectManager_.get(); }
    RenderCoordinator* GetRenderCoordinator() const { return renderCoordinator_.get(); }
    GpuProfiler* GetGpuProfiler() const { return gpuProfiler_.get(); }
    BufferViewer* GetBufferViewer() const { return bufferViewer_.get(); }
    RenderStatistics* GetRenderStatistics() const { return renderStatistics_.get(); }

    uint32_t GetWorldInteractionSRVIndex() const;

private:
    // 描画手順に特化したマネージャー群
    std::unique_ptr<ShadowMap> shadowMap_;
    std::unique_ptr<PostEffectManager> postEffectManager_;
    std::unique_ptr<RenderCoordinator> renderCoordinator_;
    std::unique_ptr<WorldInteractionPass> worldInteractionPass_;
    std::unique_ptr<GrassFirePass> grassFirePass_;
    std::unique_ptr<GpuProfiler> gpuProfiler_;
    std::unique_ptr<BufferViewer> bufferViewer_;
    std::unique_ptr<RenderStatistics> renderStatistics_;
    uint32_t offscreenDepthSrvIndex_ = 0;
};

}