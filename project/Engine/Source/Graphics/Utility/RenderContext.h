#pragma once

namespace FS
{

/// ゲームを描く解像度と、画面に出すときのビューポートを持つ
class RenderContext
{
public:
    /// renderWidth/Heightはゲームを描く解像度、outputWidth/Heightはスワップチェーンの大きさ
    RenderContext(uint32_t renderWidth, uint32_t renderHeight, uint32_t outputWidth, uint32_t outputHeight);

    // ゲームを描くとき
    const D3D12_VIEWPORT& GetViewport() const { return viewport_; }
    const D3D12_RECT& GetScissorRect() const { return scissorRect_; }

    /// 描いた画面をスワップチェーンに出すときに使い、縦横比を保って余った所は黒い帯になる
    const D3D12_VIEWPORT& GetOutputViewport() const { return outputViewport_; }
    const D3D12_RECT& GetOutputScissorRect() const { return outputScissorRect_; }

private:
    D3D12_VIEWPORT viewport_{};
    D3D12_RECT scissorRect_{};
    D3D12_VIEWPORT outputViewport_{};
    D3D12_RECT outputScissorRect_{};
};

}
