#pragma once
#include "Vector2.h"
#include "Matrix4x4.h"

namespace FS
{

class WorldTransform;
class Camera;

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
    static void DrawMenuBar();
    static void EndFrame(ID3D12GraphicsCommandList* commandList);
    /// ImGuiの終了処理
    static void Finalize();
    // リセット要求を確認・取得
    static bool GetSceneResetRequested() { return resetSceneSize_; }
    static void ClearSceneResetRequested() { resetSceneSize_ = false; }

    /// 毎フレーム、現在有効なカメラ行列をセットする関数
    static void SetGizmoCamera(const Matrix4x4& view, const Matrix4x4& proj);

    /// Gizmoを出せるようにする関数
    static void DrawGizmo(WorldTransform& transform);

    static bool DrawGizmoMatrix(Matrix4x4& worldMatrix);

    /// シーンビューの情報をセット
    static void SetSceneViewRect(const Vector2& min, const Vector2& size, bool isHovered);

    // GUI全体の表示状態
    static bool IsGuiVisible() { return showGui_; }
    static void SetGuiVisible(bool visible) { showGui_ = visible; }
    /// エディター表示とゲーム画面を切り替える
    static void ToggleGui();

    // 外部から情報を取る用
    static bool IsSceneHovered() { return isSceneHovered_; }
    static Vector2 GetSceneViewportMin() { return sceneRectMin_; }
    static Vector2 GetSceneViewportSize() { return sceneRectSize_; }

private:
    /// 1・2・3 キーで、Gizmo の移動・回転・拡大を切り替える
    static void UpdateGizmoOperation();
    /// ImGuizmo は右手系なので、Z を反転したビュー行列とプロジェクション行列を作る
    static void MakeRightHandedCamera(Matrix4x4& outView, Matrix4x4& outProjection);

    static bool dockInitialized_;
    static bool resetSceneSize_;
    static bool showGui_; // GUI表示フラグ

    /// 操作モードを保持する変数
    static int gizmoOperation_;

    // 状態保持用
    static Vector2 sceneRectMin_;
    static Vector2 sceneRectSize_;
    static bool isSceneHovered_;

    // Gizmo計算用の行列
    static Matrix4x4 gizmoViewMatrix_;
    static Matrix4x4 gizmoProjMatrix_;
};

}