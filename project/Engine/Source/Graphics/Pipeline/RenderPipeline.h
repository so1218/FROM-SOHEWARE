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
class ShaderDescriptorHeap;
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

/// 描画に使うカメラの値
struct RenderCameraState 
{
    Matrix4x4 view;
    Matrix4x4 projection;
    Vector3 eyePosition;
    float nearClip;
    float farClip;
};

/// 影、シーン、ポストエフェクト、最終合成の順に1フレームを描く
class RenderPipeline
{
public:
    RenderPipeline();
    ~RenderPipeline();

    void Initialize(Engine* engine);

    void Render(Engine* engine,
        RendererManager* rendererManager,
        CommandManager* commandManager,
        const RenderCameraState& cameraState);

    ShadowMap* GetShadowMap() const { return shadowMap_.get(); }
    PostEffectManager* GetPostEffectManager() const { return postEffectManager_.get(); }
    RenderCoordinator* GetRenderCoordinator() const { return renderCoordinator_.get(); }
    GpuProfiler* GetGpuProfiler() const { return gpuProfiler_.get(); }
    BufferViewer* GetBufferViewer() const { return bufferViewer_.get(); }
    RenderStatistics* GetRenderStatistics() const { return renderStatistics_.get(); }

    uint32_t GetWorldInteractionSRVIndex() const;

private:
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