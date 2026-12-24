#include "pch.h"
#include "DebugGuiManager.h"
#include "EditorWindowName.h"
#include "EditorTable.h"
#include "Engine.h"
#include "TimeManager.h"
#include "ImGuiManager.h"
#include "LightManager.h"
#include "DebugCamera.h"
#include "ShaderDescriptorHeap.h"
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
    ImGui::Begin(EditorWindowName::kGlobalDebug);

    DrawPerformanceSummary();

    // 絵の見せ方はSceneのメニューバーに置き、ここには全体の状態とツールだけを置く
    TimeManager* time = &TimeManager::GetInstance();

    ImGui::SeparatorText("時間");
    bool isPaused = time->IsPaused();
    if (ImGui::Checkbox("一時停止", &isPaused))
    {
        if (isPaused)
        {
            time->Pause();
        }
        else
        {
            time->Resume();
        }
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
    ImGui::Text("|");
    ImGui::SameLine();
    ImGui::Text("フレーム %.2f ms", frameMilliseconds);
    ImGui::SameLine();
    ImGui::Text("|");
    ImGui::SameLine();
    if (gpuMilliseconds > 0.0f)
    {
        ImGui::Text("GPU %.2f ms", gpuMilliseconds);
    }
    else
    {
        ImGui::Text("GPU -");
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

void DebugGuiManager::DrawRenderStatisticsWindow()
{
    // GPUの数の読み返しとパイプラインの統計は、ウィンドウを開いている間だけ取る
    engine_->GetRenderStatistics()->SetEnabled(isRenderStatisticsOpen_ && ImGuiManager::IsGuiVisible());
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
    ImGui::SetItemTooltip("止めたときのカメラの位置で、モデル、木、草、植物のカリングを続ける");
    ImGui::SameLine();
    if (ImGui::Button("止めて外から見る"))
    {
        rendererManager->SetCullingFrozen(true);
        engine_->GetDebugCamera()->SetEnabled(true);
        DebugDraw::SetEnabled(true);
    }
    ImGui::SetItemTooltip("デバッグカメラ (Yキー) に切りかえ、止めた視錐台を水色の線で外から見る");

    ImGui::SeparatorText("描いた数");
    engine_->GetRenderStatistics()->DrawGui(Engine::GetClientWidth(), Engine::GetClientHeight());

    // カリングしないものは、上限までどれだけ余裕があるかを見る
    ImGui::SeparatorText("上限のある描画");
    struct CapacityRow
    {
        const char* name;
        uint32_t count;
        uint32_t maxCount;
        const char* tooltip = nullptr;
    };
    const CapacityRow capacityRows[] = {
        { "スプライト", rendererManager->GetSpriteCount(), rendererManager->GetMaxSpriteCount() },
        { "パーティクル", rendererManager->GetParticleCount(), rendererManager->GetMaxParticleCount() },
        { "トレイル", rendererManager->GetTrailCount(), rendererManager->GetMaxTrailCount() },
        { "デバッグ線", rendererManager->GetLineCount(), rendererManager->GetMaxLineCount() },
        { "モデルの描画枠", rendererManager->GetModelCount(), rendererManager->GetMaxModelCount(), "影を描く分も含む" },
    };
    if (ImGui::BeginTable("CapacityCounts", 3, EditorTable::kFlags))
    {
        ImGui::TableSetupColumn("種類", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("数 / 上限", ImGuiTableColumnFlags_WidthFixed, EditorTable::NumberColumnWidth("00000 / 00000"));
        ImGui::TableSetupColumn("使用率", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableHeadersRow();

        // 8割を超えたら上限が近いので赤くする
        constexpr float kWarningRatio = 0.8f;
        char text[32];
        for (const CapacityRow& row : capacityRows)
        {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(row.name);
            if (row.tooltip)
            {
                ImGui::SetItemTooltip("%s", row.tooltip);
            }

            ImGui::TableSetColumnIndex(1);
            std::snprintf(text, sizeof(text), "%u / %u", row.count, row.maxCount);
            EditorTable::TextRight(text);

            ImGui::TableSetColumnIndex(2);
            const float usageRatio = row.maxCount > 0 ? std::clamp(static_cast<float>(row.count) / static_cast<float>(row.maxCount), 0.0f, 1.0f) : 0.0f;
            std::snprintf(text, sizeof(text), "%.0f%%", usageRatio * 100.0f);
            EditorTable::RatioCell(usageRatio, text, usageRatio >= kWarningRatio ? EditorTable::kWarningBarColor : EditorTable::BarColor());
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
    drawList->AddRectFilled(boxMin, boxMax, IM_COL32(0, 0, 0, 150), 0.0f);
    drawList->AddText(ImVec2(boxMin.x + kPadding, boxMin.y + kPadding), IM_COL32(255, 255, 255, 230), text);
}

void DebugGuiManager::DrawSceneMenuBar()
{
    if (!ImGui::BeginMenuBar()) return;

    // ほかのエンジンのビューポートと同じく、絵の見せ方と絵の上での操作は絵のすぐ上に置く
    // ショートカットの文字は既定で灰色なので、普通の文字と同じ色にして読みやすくする
    ImGui::PushStyleColor(ImGuiCol_TextDisabled, ImGui::GetStyleColorVec4(ImGuiCol_Text));

    DrawGizmoOperationButtons();
    ImGui::Separator();
    DrawDisplayMenu();
    DrawDebugCameraMenu();

    ImGui::PopStyleColor();
    ImGui::EndMenuBar();
}

void DebugGuiManager::DrawGizmoOperationButtons()
{
    struct GizmoOperationItem
    {
        const char* label;
        const char* tooltip;
        int operation;
    };
    const GizmoOperationItem items[] = {
        { "移動", "選んだ物を動かす (1キー)", ImGuizmo::TRANSLATE },
        { "回転", "選んだ物を回す (2キー)", ImGuizmo::ROTATE },
        { "拡大", "選んだ物の大きさを変える (3キー)", ImGuizmo::SCALE },
    };

    // 何を切り替えるボタンかが分かるよう、前に名前を出す
    ImGui::TextUnformatted("ギズモ");
    for (const GizmoOperationItem& item : items)
    {
        // 選んでいるものは背景の色を変えて、今どれかが分かるようにする
        const bool isSelected = ImGuiManager::GetGizmoOperation() == item.operation;
        if (ImGui::MenuItem(item.label, nullptr, isSelected))
        {
            ImGuiManager::SetGizmoOperation(item.operation);
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetTooltip("%s", item.tooltip);
        }
    }
}

void DebugGuiManager::DrawDisplayMenu()
{
    if (!ImGui::BeginMenu("表示")) return;

    bool isDebugDrawEnabled = DebugDraw::IsEnabled();
    if (ImGui::MenuItem("デバッグ描画", nullptr, &isDebugDrawEnabled))
    {
        DebugDraw::SetEnabled(isDebugDrawEnabled);
    }
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("当たり判定や視錐台などの線を出す");
    }

    RendererManager* rendererManager = engine_->GetRendererManager();
    bool isSpriteDrawEnabled = rendererManager->IsSpriteDrawEnabled();
    if (ImGui::MenuItem("スプライト", nullptr, &isSpriteDrawEnabled))
    {
        rendererManager->SetSpriteDrawEnabled(isSpriteDrawEnabled);
    }
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("UI のスプライトを描く");
    }

    ImGui::MenuItem("FPS と GPU の時間", nullptr, &isPerformanceOverlayVisible_);
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Scene の右上に重ねて出す");
    }

    ImGui::EndMenu();
}

void DebugGuiManager::DrawDebugCameraMenu()
{
    if (!debugCamera_) return;

    if (ImGui::BeginMenu("デバッグカメラ"))
    {
        // メニューは中身で幅が決まるので、幅を決めておかないと残りの幅に伸ばす入力欄が0になって触れない
        ImGui::Dummy(ImVec2(ImGui::GetFontSize() * 20.0f, 0.0f));

        bool isEnabled = debugCamera_->IsEnabled();
        if (ImGui::MenuItem("使う", "Yキー", &isEnabled))
        {
            debugCamera_->SetEnabled(isEnabled);
        }
        ImGui::Separator();
        debugCamera_->DebugGui(*engineBinder_);
        ImGui::EndMenu();
    }
}

void DebugGuiManager::BeginSceneView(
    ShaderDescriptorHeap* shaderDescriptorHeap,
    uint32_t srvIndexToShow)
{
#ifdef ENABLE_IMGUI
    if (!ImGuiManager::IsGuiVisible()) return;

    D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle = shaderDescriptorHeap->GetGPUHandle(srvIndexToShow);

    // 「レイアウトの初期化」のあとは、位置と大きさを戻す
    ImGuiCond cond = ImGuiCond_FirstUseEver;
    if (ImGuiManager::IsSceneResetRequested())
    {
        cond = ImGuiCond_Always;
        ImGuiManager::ClearSceneResetRequested();
    }

    ImGui::SetNextWindowSize(ImVec2(800, 450), cond);
    ImGui::SetNextWindowPos(ImVec2(0, 0), cond);

    // 絵をウィンドウの端まで出すため、余白を0にする
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin(EditorWindowName::kScene, nullptr, ImGuiWindowFlags_MenuBar);
    ImGui::PopStyleVar();

    DrawSceneMenuBar();
    isSceneViewBegun_ = true;

    ImVec2 windowSize = ImGui::GetContentRegionAvail();

    // 画面と同じ比率のまま、ウィンドウに収める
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

    // 余った分の真ん中に置く
    ImVec2 cursorStart = ImGui::GetCursorPos();
    ImVec2 offset;
    offset.x = (windowSize.x - finalSize.x) * 0.5f;
    offset.y = (windowSize.y - finalSize.y) * 0.5f;

    ImGui::SetCursorPos(ImVec2(cursorStart.x + offset.x, cursorStart.y + offset.y));

    ImGui::Image(reinterpret_cast<ImTextureID>(reinterpret_cast<void*>(gpuHandle.ptr)), finalSize);

    ImVec2 vMin = ImGui::GetItemRectMin();
    ImVec2 vMax = ImGui::GetItemRectMax();
    bool isHovered = ImGui::IsItemHovered();

    // Gizmoは絵の範囲に重ねて描く
    ImGuizmo::SetRect(vMin.x, vMin.y, vMax.x - vMin.x, vMax.y - vMin.y);
    ImGuizmo::SetDrawlist();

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
