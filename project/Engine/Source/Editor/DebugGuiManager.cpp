#include "pch.h"
#include "DebugGuiManager.h"
#include "EditorWindowName.h"
#include "Engine.h"
#include "TimeManager.h"
#include "ImGuiManager.h"
#include "LightManager.h"
#include "DebugCamera.h"
#include "SRVManager.h"
#include "DebugDraw.h"
#include "PropertyBinder.h"
#include "DevError.h"
#include "GpuProfiler.h"
#include "BufferViewer.h"
#include "Logger.h"
#include "RenderStatistics.h"

namespace FS
{

DebugGuiManager::DebugGuiManager() = default;
DebugGuiManager::~DebugGuiManager() = default;

void DebugGuiManager::Initialize(Engine* engine, LightManager* lightManager, DebugCamera* debugCamera)
{
    engine_ = engine;
    lightManager_ = lightManager;
    debugCamera_ = debugCamera;

    engineBinder_ = std::make_unique<PropertyBinder>(engine_, "EngineGlobal");
    if (debugCamera_)
    {
        debugCamera_->BindProperties(*engineBinder_);
    }
}

void DebugGuiManager::Update()
{
#ifdef ENABLE_IMGUI
    // メインのデバッグウィンドウ
    ImGui::Begin(EditorWindowName::kGlobalDebug);

    DrawPerformanceSummary();

    TimeManager* time = &TimeManager::GetInstance();
    RendererManager* rendererManager = engine_->GetRendererManager();
    DebugCamera* debugCamera = engine_->GetDebugCamera();

    ImGui::SeparatorText("表示");
    const ToggleItem displayToggles[] = {
        { "デバッグカメラ", debugCamera->IsEnabled(), [debugCamera](bool isOn) { debugCamera->SetEnabled(isOn); }, "エディターの表示のときだけ、自由に動かせるカメラで見る (Y キーでも切り替わる)" },
        { "デバッグ描画", DebugDraw::IsEnabled(), [](bool isOn) { DebugDraw::SetEnabled(isOn); }, "当たり判定や視錐台などの線を出す" },
        { "スプライト", rendererManager->IsSpriteDrawEnabled(), [rendererManager](bool isOn) { rendererManager->SetSpriteDrawEnabled(isOn); }, "UI のスプライトを描く" },
        { "Scene に性能", isPerformanceOverlayVisible_, [this](bool isOn) { isPerformanceOverlayVisible_ = isOn; }, "Scene の右上に FPS と GPU の時間を重ねる" },
    };
    DrawToggleGrid(displayToggles);

    ImGui::SeparatorText("時間");
    bool isPaused = time->IsPaused();
    if (ImGui::Checkbox("一時停止", &isPaused))
    {
        if (isPaused) time->Pause();
        else time->Resume();
    }
    ImGui::SameLine();
    float timeScale = time->GetTimeScale();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 10.0f);
    if (ImGui::SliderFloat("速さ", &timeScale, 0.0f, 5.0f, "%.2fx"))
    {
        time->SetTimeScale(timeScale);
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("等倍"))
    {
        time->SetTimeScale(1.0f);
    }

    ImGui::SeparatorText("ツール");
    const ToggleItem toolToggles[] = {
        { "GPU 時間", isGpuProfilerOpen_, [this](bool isOn) { isGpuProfilerOpen_ = isOn; }, "パスごとの GPU 時間を表とグラフで出す" },
        { "バッファビューアー", isBufferViewerOpen_, [this](bool isOn) { isBufferViewerOpen_ = isOn; }, "深度・法線・影・フロクセル・体の跡を画像で見る" },
        { "描画の統計", isRenderStatisticsOpen_, [this](bool isOn) { isRenderStatisticsOpen_ = isOn; }, "カリングを止める操作と、カリングの前後の数・三角形の数" },
        { "ログ", isLogOpen_, [this](bool isOn) { isLogOpen_ = isOn; }, "ログを種類と文字で絞り込んで見る" },
    };
    DrawToggleGrid(toolToggles);

    ImGui::Spacing();
    if (ImGui::CollapsingHeader("デバッグカメラの設定"))
    {
        if (debugCamera_)
        {
            debugCamera_->DebugGui(*engineBinder_);
        }
    }
    if (ImGui::CollapsingHeader("時間の詳細"))
    {
        DrawTimeSettings();
    }

    ImGui::End();

    Logger::GetInstance().DrawGui(&isLogOpen_);

    engine_->GetGpuProfiler()->DebugGui(&isGpuProfilerOpen_);
    engine_->GetBufferViewer()->DebugGui(&isBufferViewerOpen_);
    DrawRenderStatisticsWindow();

    if (lightManager_)
    {
        lightManager_->DrawSelectedLightGizmo();
    }

    DevError::DrawGui();
#endif
}

#ifdef ENABLE_IMGUI

void DebugGuiManager::DrawPerformanceSummary()
{
    TimeManager& time = TimeManager::GetInstance();
    const float averageFps = time.GetAverageFPS();
    const float frameMilliseconds = averageFps > 0.0f ? 1000.0f / averageFps : 0.0f;
    const float gpuMilliseconds = engine_->GetGpuProfiler()->GetFrameMilliseconds();

    ImGui::Text("%.1f FPS", averageFps);
    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    ImGui::Text("フレーム %.2f ms", frameMilliseconds);
    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    if (gpuMilliseconds > 0.0f)
    {
        ImGui::Text("GPU %.2f ms", gpuMilliseconds);
    }
    else
    {
        ImGui::TextDisabled("GPU -");
    }
}

void DebugGuiManager::DrawToggleGrid(std::span<const ToggleItem> items)
{
    const ImGuiStyle& style = ImGui::GetStyle();
    const float itemGap = style.ItemSpacing.x * 2.0f;
    const float lineRight = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;

    ImGui::PushID(items.data());
    for (size_t itemIndex = 0; itemIndex < items.size(); ++itemIndex)
    {
        const ToggleItem& item = items[itemIndex];

        if (itemIndex > 0)
        {
            const float itemWidth = ImGui::GetFrameHeight() + style.ItemInnerSpacing.x + ImGui::CalcTextSize(item.label).x;
            if (ImGui::GetItemRectMax().x + itemGap + itemWidth <= lineRight)
            {
                ImGui::SameLine(0.0f, itemGap);
            }
        }

        bool isOn = item.isOn;
        if (ImGui::Checkbox(item.label, &isOn))
        {
            item.setOn(isOn);
        }
        ImGui::SetItemTooltip("%s", item.tooltip);
    }
    ImGui::PopID();
}

void DebugGuiManager::DrawTimeSettings()
{
    TimeManager* time = &TimeManager::GetInstance();

    ImGui::Text("瞬間 FPS            : %.1f", time->GetFPS());
    ImGui::Text("DeltaTime (Scaled)  : %.2f ms", time->GetDeltaTime() * 1000.0f);
    ImGui::Text("DeltaTime (Unscaled): %.2f ms", time->GetUnscaledDeltaTime() * 1000.0f);
    ImGui::Text("総実行時間 (Total)  : %.2f s", time->GetTotalTime());
}

void DebugGuiManager::DrawRenderStatisticsWindow()
{
    if (!isRenderStatisticsOpen_) return;

    if (!ImGui::Begin(EditorWindowName::kRenderStatistics, &isRenderStatisticsOpen_))
    {
        ImGui::End();
        return;
    }

    RendererManager* rendererManager = engine_->GetRendererManager();

    ImGui::SeparatorText("カリング");
    bool isCullingFrozen = rendererManager->IsCullingFrozen();
    if (ImGui::Checkbox("カリングを止める", &isCullingFrozen))
    {
        rendererManager->SetCullingFrozen(isCullingFrozen);
    }
    ImGui::SameLine();
    if (ImGui::Button("止めて外から見る"))
    {
        rendererManager->SetCullingFrozen(true);
        engine_->GetDebugCamera()->SetEnabled(true);
        DebugDraw::SetEnabled(true);
    }
    ImGui::TextWrapped("止めた時のカメラで、モデル・木・草・植物のカリングを続ける。デバッグカメラ (Y) で動くと、描いている範囲を外から見られる。止めた視錐台は水色の線で出る (デバッグ描画をオンにする)");

    ImGui::SeparatorText("カリングの前と後の数");
    engine_->GetRenderStatistics()->DrawGui(Engine::GetClientWidth(), Engine::GetClientHeight());

    // カリングしないものは、上限までどれだけ余裕があるかを見る
    ImGui::SeparatorText("カリングしない描画の数と上限");
    struct CapacityRow
    {
        const char* name;
        uint32_t count;
        uint32_t maxCount;
    };
    const CapacityRow capacityRows[] = {
        { "スプライト", rendererManager->GetSpriteCount(), rendererManager->GetMaxSpriteCount() },
        { "パーティクル", rendererManager->GetParticleCount(), rendererManager->GetMaxParticleCount() },
        { "トレイル", rendererManager->GetTrailCount(), rendererManager->GetMaxTrailCount() },
        { "線 (デバッグ描画)", rendererManager->GetLineCount(), rendererManager->GetMaxLineCount() },
        { "モデルの描画枠 (影を含む)", rendererManager->GetModelCount(), rendererManager->GetMaxModelCount() },
    };
    if (ImGui::BeginTable("CapacityCounts", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchProp))
    {
        ImGui::TableSetupColumn("種類", ImGuiTableColumnFlags_WidthStretch, 2.0f);
        ImGui::TableSetupColumn("数 / 上限", ImGuiTableColumnFlags_WidthStretch, 1.6f);
        ImGui::TableSetupColumn("使っている割合", ImGuiTableColumnFlags_WidthStretch, 2.0f);
        ImGui::TableHeadersRow();

        // 8 割を超えたら上限が近いので色を変える
        constexpr float kWarningRatio = 0.8f;
        for (const CapacityRow& row : capacityRows)
        {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(row.name);

            ImGui::TableSetColumnIndex(1);
            ImGui::Text("%u / %u", row.count, row.maxCount);

            ImGui::TableSetColumnIndex(2);
            const float usageRatio = row.maxCount > 0 ? std::clamp(static_cast<float>(row.count) / static_cast<float>(row.maxCount), 0.0f, 1.0f) : 0.0f;
            const bool isNearLimit = usageRatio >= kWarningRatio;
            if (isNearLimit)
            {
                ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4(0.9f, 0.35f, 0.3f, 1.0f));
            }
            char overlay[16];
            std::snprintf(overlay, sizeof(overlay), "%.0f%%", usageRatio * 100.0f);
            ImGui::ProgressBar(usageRatio, ImVec2(-FLT_MIN, 0.0f), overlay);
            if (isNearLimit)
            {
                ImGui::PopStyleColor();
            }
        }
        ImGui::EndTable();
    }

    ImGui::End();
}

void DebugGuiManager::DrawPerformanceOverlay(const ImVec2& sceneMin, const ImVec2& sceneMax)
{
    TimeManager& time = TimeManager::GetInstance();
    const float averageFps = time.GetAverageFPS();
    const float frameMilliseconds = averageFps > 0.0f ? 1000.0f / averageFps : 0.0f;
    const float gpuMilliseconds = engine_->GetGpuProfiler()->GetFrameMilliseconds();

    char text[128];
    if (gpuMilliseconds > 0.0f)
    {
        std::snprintf(text, sizeof(text), "FPS %.1f\nフレーム %.2f ms\nGPU %.2f ms", averageFps, frameMilliseconds, gpuMilliseconds);
    }
    else
    {
        std::snprintf(text, sizeof(text), "FPS %.1f\nフレーム %.2f ms\nGPU -", averageFps, frameMilliseconds);
    }

    // 絵の上でも読めるように、背景を暗くして右上に重ねる
    constexpr float kMargin = 8.0f;
    constexpr float kPadding = 6.0f;
    const ImVec2 textSize = ImGui::CalcTextSize(text);
    const ImVec2 boxMin(sceneMax.x - kMargin - textSize.x - kPadding * 2.0f, sceneMin.y + kMargin);
    const ImVec2 boxMax(sceneMax.x - kMargin, boxMin.y + textSize.y + kPadding * 2.0f);

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    drawList->AddRectFilled(boxMin, boxMax, IM_COL32(0, 0, 0, 150), 4.0f);
    drawList->AddText(ImVec2(boxMin.x + kPadding, boxMin.y + kPadding), IM_COL32(255, 255, 255, 230), text);
}

void DebugGuiManager::BeginSceneView(
    SRVManager* srvManager,
    uint32_t srvIndexToShow)
{
#ifdef ENABLE_IMGUI
    // GUIがオフの時は SceneView ウィンドウを生成しない
    if (!ImGuiManager::IsGuiVisible()) return;

    // GPUハンドル取得
    D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle = srvManager->GetSRVHandleGPU(srvIndexToShow);

    // リセット要求などのロジック
    ImGuiCond cond = ImGuiCond_FirstUseEver;
    if (ImGuiManager::GetSceneResetRequested())
    {
        cond = ImGuiCond_Always;
        ImGuiManager::ClearSceneResetRequested();
    }

    // ウィンドウ設定
    ImGui::SetNextWindowSize(ImVec2(800, 450), cond);
    ImGui::SetNextWindowPos(ImVec2(0, 0), cond);

    // パディングなしで開始
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin(EditorWindowName::kScene);
    ImGui::PopStyleVar();
    isSceneViewBegun_ = true;

    // ウィンドウの利用可能なサイズを取得
    ImVec2 windowSize = ImGui::GetContentRegionAvail();

    // アスペクト比計算
    float targetAspect = static_cast<float>(Engine::GetClientWidth()) / static_cast<float>(Engine::GetClientHeight());
    float windowAspect = windowSize.x / windowSize.y;

    ImVec2 finalSize = windowSize;
    if (windowAspect > targetAspect)
    {
        finalSize.x = windowSize.y * targetAspect;
    }
    else
    {
        finalSize.y = windowSize.x / targetAspect;
    }

    // 画像描画位置のオフセット計算
    ImVec2 cursorStart = ImGui::GetCursorPos();
    ImVec2 offset;
    offset.x = (windowSize.x - finalSize.x) * 0.5f;
    offset.y = (windowSize.y - finalSize.y) * 0.5f;

    ImGui::SetCursorPos(ImVec2(cursorStart.x + offset.x, cursorStart.y + offset.y));

    ImGui::Image(reinterpret_cast<ImTextureID>(reinterpret_cast<void*>(gpuHandle.ptr)), finalSize);

    // 座標計算
    ImVec2 vMin = ImGui::GetItemRectMin();
    ImVec2 vMax = ImGui::GetItemRectMax();
    bool isHovered = ImGui::IsItemHovered();

    // ImGuizmoのセットアップ 
    ImGuizmo::SetRect(vMin.x, vMin.y, vMax.x - vMin.x, vMax.y - vMin.y);
    ImGuizmo::SetDrawlist();

    // 計算結果をImGuiManagerへ
    ImGuiManager::SetSceneViewRect(
        Vector2(vMin.x, vMin.y),
        Vector2(vMax.x - vMin.x, vMax.y - vMin.y),
        isHovered
    );

    if (isPerformanceOverlayVisible_)
    {
        DrawPerformanceOverlay(vMin, vMax);
    }

#endif
}

void DebugGuiManager::EndSceneView()
{
    if (!isSceneViewBegun_) return;

    isSceneViewBegun_ = false;
    ImGui::End();
}

#endif

}