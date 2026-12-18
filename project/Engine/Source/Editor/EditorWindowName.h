#pragma once

namespace FS
{

/// ImGui::Beginとドッキングの配置で同じ名前を使うので、ここにまとめる
namespace EditorWindowName
{
inline constexpr const char* kGlobalDebug = "全体のデバッグ情報・設定";
inline constexpr const char* kScene = "Scene";
inline constexpr const char* kParticleEditor = "パーティクルエディター";
inline constexpr const char* kParameterStore = "パラメータの保存###ParameterStore";
inline constexpr const char* kSceneSelect = "シーンの選択";
inline constexpr const char* kGpuProfiler = "GPU 時間";
inline constexpr const char* kBufferViewer = "バッファビューアー";
inline constexpr const char* kRenderStatistics = "描画の統計";
inline constexpr const char* kLog = "ログ###Log"; // タブの名前に数を足しても同じウィンドウになるよう、###でIDを決める
}

}
