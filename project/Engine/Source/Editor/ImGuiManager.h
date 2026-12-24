#pragma once
#include "Vector2.h"
#include "Matrix4x4.h"

namespace FS
{

class WorldTransform;
class Camera;

/// ImGuiとImGuizmoを動かし、エディターのウィンドウのドッキングとGizmoを扱う
class ImGuiManager
{
public:
    static void Initialize(
        HWND hwnd,
        ID3D12Device* device,
        D3D12_RENDER_TARGET_VIEW_DESC rtvDesc,
        const DXGI_SWAP_CHAIN_DESC1& swapChainDesc,
        ID3D12DescriptorHeap* srvDescriptorHeap,
        D3D12_CPU_DESCRIPTOR_HANDLE cpuHandle,
        D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle);

    static void BeginFrame();
    static void EndFrame(ID3D12GraphicsCommandList* commandList);
    static void Finalize();
    /// 次のフレームで、ウィンドウを最初の並びに戻す
    static void RequestLayoutReset();
    /// 最初の並びを作ったフレームにtrueを返し、受け取ると戻る
    static bool TakeDefaultLayoutBuilt();

    /// Gizmoを描く前に、毎フレーム今のカメラの行列を渡す
    static void SetGizmoCamera(const Matrix4x4& view, const Matrix4x4& proj);
    /// ゲーム画面を描いているカメラの行列で、SetGizmoCameraで渡したもの
    static const Matrix4x4& GetCameraViewMatrix() { return gizmoViewMatrix_; }
    static const Matrix4x4& GetCameraProjectionMatrix() { return gizmoProjMatrix_; }

    /// transformのGizmoを出し、ドラッグした分をtransformに書き戻す
    static void DrawGizmo(WorldTransform& transform);

    /// ドラッグしている間はtrueを返す
    static bool DrawGizmoMatrix(Matrix4x4& worldMatrix);

    /// ImGuizmo::OPERATIONの値で、Gizmoで移動と回転と拡大のどれをするか
    static int GetGizmoOperation() { return gizmoOperation_; }
    static void SetGizmoOperation(int operation) { gizmoOperation_ = operation; }

    /// Sceneのウィンドウでゲームの絵を描いた範囲と、マウスが上にあるかを受け取る
    static void SetSceneViewRect(const Vector2& min, const Vector2& size, bool isHovered);

    static bool IsGuiVisible() { return isGuiVisible_; }
    static void SetGuiVisible(bool isVisible) { isGuiVisible_ = isVisible; }
    /// エディター表示とゲーム画面を切り替える
    static void ToggleGui();

    static bool IsSceneHovered() { return isSceneHovered_; }
    static Vector2 GetSceneViewportMin() { return sceneRectMin_; }
    static Vector2 GetSceneViewportSize() { return sceneRectSize_; }

private:
    /// 1、2、3キーで、Gizmoの移動と回転と拡大を切り替える
    static void UpdateGizmoOperation();
    /// ImGuizmoは右手系なので、Zを反転したビュー行列とプロジェクション行列を作る
    static void MakeRightHandedCamera(Matrix4x4& outView, Matrix4x4& outProjection);

    /// ウィンドウを最初の並びにドッキングする
    static void BuildDefaultLayout(ImGuiID dockSpaceId, const ImVec2& dockSize);

    static bool isDockInitialized_;
    static bool isDefaultLayoutBuilt_;
    static bool isGuiVisible_;

    /// ImGuizmo::OPERATIONの値
    static int gizmoOperation_;

    static Vector2 sceneRectMin_;
    static Vector2 sceneRectSize_;
    static bool isSceneHovered_;

    static Matrix4x4 gizmoViewMatrix_;
    static Matrix4x4 gizmoProjMatrix_;
};

}
