#pragma once

namespace FS
{

/// ImGui::Beginとドッキングの配置で同じ名前を使うので、ここにまとめる
/// タブの名前に数などを足しても同じウィンドウになるよう、###の後ろでIDを決める
namespace EditorWindowName
{
inline constexpr const char* kScene = "ゲーム画面###Scene";
inline constexpr const char* kOutliner = "アウトライナー###Outliner";
inline constexpr const char* kInspector = "インスペクター###Inspector";
inline constexpr const char* kParticleEditor = "パーティクルエディター###ParticleEditor";
inline constexpr const char* kParameterStore = "保存データ###ParameterStore";
inline constexpr const char* kGpuProfiler = "GPU 時間###GpuProfiler";
inline constexpr const char* kBufferViewer = "バッファビューアー###BufferViewer";
inline constexpr const char* kRenderStatistics = "描画の統計###RenderStatistics";
inline constexpr const char* kLog = "ログ###Log";
inline constexpr const char* kDevError = "開発用のエラー###DevError";
}

}
