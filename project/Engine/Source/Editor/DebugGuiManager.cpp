#include "pch.h"
#include "DebugGuiManager.h"
#include "EditorWindowName.h"
#include "EditorTable.h"
#include "EditorGui.h"
#include "Inspector.h"
#include "Engine.h"
#include "TimeManager.h"
#include "ImGuiManager.h"
#include "LightManager.h"
#include "DebugCamera.h"
#include "ShaderDescriptorHeap.h"
#include "DebugDraw.h"
#include "PropertyBinder.h"
#include "ParameterStore.h"
#include "DevError.h"
#include "GpuProfiler.h"
#include "BufferViewer.h"
#include "Logger.h"
#include "RenderStatistics.h"
#include "ParticleSystem.h"
#include "ParticleEditor.h"

namespace FS
{

#ifdef ENABLE_IMGUI
namespace
{

struct ShortcutDescription
{
    const char* keys;
    const char* description;
};

constexpr ShortcutDescription kShortcuts[] = {
    { "F1", "エディターとゲームだけの画面を切り替える" },
    { "Ctrl+S", "保存していない変更をすべて保存する" },
    { "Ctrl+Z", "インスペクターで変えた値を 1 つ戻す" },
    { "Ctrl+Y / Ctrl+Shift+Z", "戻した値をやり直す" },
    { "1 / 2 / 3", "ギズモを移動 / 回転 / 拡大にする" },
    { "Y", "デバッグカメラを使う・やめる" },
    { "中ボタンのドラッグ", "デバッグカメラを回す (Shift を押しながらで平行移動)" },
    { "ホイール回転", "デバッグカメラを寄せる・離す" },
    { "左クリック", "一時停止中かデバッグカメラのとき、ゲーム画面の物を選ぶ" },
};

constexpr const char* kWindowSettingsTypeName = "EditorWindows";

// 背景を透明にして、メニューの項目と同じ見た目にする
bool MenuBarButton(const char* label, const char* tooltip)
{
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    const bool isPressed = ImGui::Button(label);
    ImGui::PopStyleColor();
    ImGui::SetItemTooltip("%s", tooltip);
    return isPressed;
}

}
#endif

DebugGuiManager::DebugGuiManager() = default;

DebugGuiManager::~DebugGuiManager()
{
#ifdef ENABLE_IMGUI
    // ImGuiを片付ける前に消えるときは、消えた自分を読み書きしないよう外す
    if (ImGui::GetCurrentContext())
    {
        ImGui::RemoveSettingsHandler(kWindowSettingsTypeName);
    }
    PropertyBinder::SetRevertAllExtension({}, {});
#endif
}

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

    windowOpenFlags_ = {
        { "Outliner", &isOutlinerOpen_, true },
        { "Inspector", &isInspectorOpen_, true },
        { "Log", &isLogOpen_, true },
        { "GpuProfiler", &isGpuProfilerOpen_, true },
        { "RenderStatistics", &isRenderStatisticsOpen_, true },
        { "BufferViewer", &isBufferViewerOpen_, true },
        { "ParticleEditor", &isParticleEditorOpen_, true },
        { "ParameterStore", &isParameterStoreOpen_, true },
    };
    ResetWindowOpenStates();

#ifdef ENABLE_IMGUI
    // ImGuiが最初のフレームでimgui_layout.iniを読む前に登録する
    if (ImGuiSettingsHandler* registeredHandler = ImGui::FindSettingsHandler(kWindowSettingsTypeName))
    {
        registeredHandler->UserData = this;
    }
    else
    {
        ImGuiSettingsHandler handler;
        handler.TypeName = kWindowSettingsTypeName;
        handler.TypeHash = ImHashStr(kWindowSettingsTypeName);
        handler.ReadOpenFn = [](ImGuiContext*, ImGuiSettingsHandler* settingsHandler, const char*) -> void* { return settingsHandler->UserData; };
        handler.ReadLineFn = [](ImGuiContext*, ImGuiSettingsHandler*, void* entry, const char* line) { static_cast<DebugGuiManager*>(entry)->ReadWindowSetting(line); };
        handler.WriteAllFn = [](ImGuiContext*, ImGuiSettingsHandler* settingsHandler, ImGuiTextBuffer* buffer) { static_cast<const DebugGuiManager*>(settingsHandler->UserData)->WriteWindowSettings(buffer); };
        handler.UserData = this;
        ImGui::AddSettingsHandler(&handler);
    }

    // 「保存した値にすべて戻す」で、パーティクルのプリセットも一緒に戻す
    PropertyBinder::SetRevertAllExtension(
        [this]()
        {
            std::vector<std::string> fileNames;
            if (const ParticleEditor* particleEditor = GetParticleEditor())
            {
                for (const std::string& presetName : particleEditor->GetUnsavedPresetNames())
                {
                    fileNames.push_back("Particle/" + presetName + ".json");
                }
            }
            return fileNames;
        },
        [this]()
        {
            if (ParticleEditor* particleEditor = GetParticleEditor())
            {
                particleEditor->RevertChangedPresets();
            }
        });
#endif
    Inspector::Initialize();
}

void DebugGuiManager::ResetWindowOpenStates()
{
    for (const WindowOpenFlag& flag : windowOpenFlags_)
    {
        *flag.isOpen = flag.isOpenByDefault;
    }
}

void DebugGuiManager::SetSceneList(const std::vector<std::string>& sceneNames, const std::string& currentSceneName)
{
    sceneNames_ = sceneNames;
    currentSceneName_ = currentSceneName;
}

std::optional<std::string> DebugGuiManager::TakeSceneChangeRequest()
{
    std::optional<std::string> requested = std::move(requestedSceneName_);
    requestedSceneName_.reset();
    return requested;
}

void DebugGuiManager::BeginFrame()
{
#ifdef ENABLE_IMGUI
    if (!ImGuiManager::IsGuiVisible()) return;

    Inspector::BeginFrame(&isOutlinerOpen_, &isInspectorOpen_);
#endif
}

void DebugGuiManager::EndFrame()
{
#ifdef ENABLE_IMGUI
    // GPUの統計は描画の統計のタブが見えている間だけ取り、見えたかは前のフレームのBeginで分かる
    engine_->GetRenderStatistics()->SetEnabled(isRenderStatisticsVisible_ && ImGuiManager::IsGuiVisible());
    isRenderStatisticsVisible_ = false;
    if (!ImGuiManager::IsGuiVisible()) return;

    // 最初の並びを作り直したときは、開くウィンドウも最初の状態に戻す
    if (ImGuiManager::TakeDefaultLayoutBuilt())
    {
        ResetWindowOpenStates();
        isLogTabFocusRequested_ = true;
    }

    UpdateUndoTarget();
    HandleShortcuts();
    DrawMainMenuBar();
    DrawMenuPopups();

    Inspector::EndFrame();

    Logger::GetInstance().DrawGui(&isLogOpen_);
    engine_->GetGpuProfiler()->DebugGui(&isGpuProfilerOpen_);
    engine_->GetBufferViewer()->DebugGui(&isBufferViewerOpen_);
    DrawRenderStatisticsWindow();
    ParameterStore::GetInstance().DrawWindow(&isParameterStoreOpen_);

    if (lightManager_)
    {
        lightManager_->DrawSelectedLightGizmo();
    }

    DevError::DrawGui();

    // 新しく出たウィンドウはタブが前に出るので、出し終えてからログを前に出し、操作はゲーム画面に戻す
    if (isLogTabFocusRequested_)
    {
        isLogTabFocusRequested_ = false;
        ImGui::SetWindowFocus(EditorWindowName::kLog);
        ImGui::SetWindowFocus(EditorWindowName::kScene);
    }

    MarkWindowSettingsDirtyIfChanged();
#endif
}

#ifdef ENABLE_IMGUI

bool DebugGuiManager::IsEditorWindowFocused() const
{
    const ImGuiWindow* focusedWindow = ImGui::GetCurrentContext()->NavWindow;
    if (!focusedWindow)
    {
        return false;
    }
    const ImGuiWindow* sceneWindow = ImGui::FindWindowByName(EditorWindowName::kScene);
    return focusedWindow->RootWindow != sceneWindow;
}

void DebugGuiManager::HandleShortcuts()
{
    // 文字を入力している間は、入力欄が自分でCtrl+Zなどを使う
    const ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput || !io.KeyCtrl || !IsEditorWindowFocused())
    {
        return;
    }

    if (ImGui::IsKeyPressed(ImGuiKey_S, false))
    {
        SaveAllChanges();
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Z, true))
    {
        if (io.KeyShift)
        {
            Redo();
        }
        else
        {
            Undo();
        }
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Y, true))
    {
        Redo();
    }
}

ParticleEditor* DebugGuiManager::GetParticleEditor() const
{
    ParticleSystem* particleSystem = engine_->GetParticleSystem();
    return particleSystem ? particleSystem->GetEditor() : nullptr;
}

std::vector<std::string> DebugGuiManager::CollectUnsavedFileNames() const
{
    std::vector<std::string> fileNames;
    for (const std::string& fileName : ParameterStore::GetInstance().GetUnsavedFileNames())
    {
        fileNames.push_back(fileName + ".json");
    }
    if (const ParticleEditor* particleEditor = GetParticleEditor())
    {
        for (const std::string& presetName : particleEditor->GetUnsavedPresetNames())
        {
            fileNames.push_back("Particle/" + presetName + ".json");
        }
    }
    return fileNames;
}

void DebugGuiManager::SaveAllChanges()
{
    ParameterStore::GetInstance().SaveChangedFiles();
    if (ParticleEditor* particleEditor = GetParticleEditor())
    {
        particleEditor->SaveChangedPresets();
    }
}

void DebugGuiManager::UpdateUndoTarget()
{
    const ImGuiWindow* focusedWindow = ImGui::GetCurrentContext()->NavWindow;
    if (!focusedWindow)
    {
        return;
    }
    // メニューを開いている間は、開く前に触っていたウィンドウを相手のままにする
    if (focusedWindow->Flags & (ImGuiWindowFlags_Popup | ImGuiWindowFlags_ChildMenu | ImGuiWindowFlags_Tooltip))
    {
        return;
    }
    const ImGuiWindow* rootWindow = focusedWindow->RootWindow;
    if (std::strcmp(rootWindow->Name, "##MainMenuBar") == 0)
    {
        return;
    }
    const bool isParticleEditor = rootWindow->ID == ImHashStr(EditorWindowName::kParticleEditor);
    undoTarget_ = isParticleEditor ? UndoTarget::ParticleEditor : UndoTarget::Inspector;
}

bool DebugGuiManager::CanUndo() const
{
    if (undoTarget_ == UndoTarget::ParticleEditor)
    {
        const ParticleEditor* particleEditor = GetParticleEditor();
        return particleEditor && particleEditor->CanUndo();
    }
    return PropertyBinder::CanUndo();
}

bool DebugGuiManager::CanRedo() const
{
    if (undoTarget_ == UndoTarget::ParticleEditor)
    {
        const ParticleEditor* particleEditor = GetParticleEditor();
        return particleEditor && particleEditor->CanRedo();
    }
    return PropertyBinder::CanRedo();
}

void DebugGuiManager::Undo()
{
    if (undoTarget_ == UndoTarget::ParticleEditor)
    {
        if (ParticleEditor* particleEditor = GetParticleEditor())
        {
            particleEditor->Undo();
        }
        return;
    }
    PropertyBinder::Undo();
}

void DebugGuiManager::Redo()
{
    if (undoTarget_ == UndoTarget::ParticleEditor)
    {
        if (ParticleEditor* particleEditor = GetParticleEditor())
        {
            particleEditor->Redo();
        }
        return;
    }
    PropertyBinder::Redo();
}

void DebugGuiManager::DrawMainMenuBar()
{
    if (!ImGui::BeginMainMenuBar()) return;

    // ゲーム画面の上のメニューとそろえ、ショートカットの文字を普通の色にする
    ImGui::PushStyleColor(ImGuiCol_TextDisabled, ImGui::GetStyleColorVec4(ImGuiCol_Text));

    DrawFileMenu();
    DrawEditMenu();
    DrawSceneMenu();
    DrawWindowMenu();
    DrawHelpMenu();
    DrawMenuBarStatus();

    ImGui::PopStyleColor();
    ImGui::EndMainMenuBar();
}

void DebugGuiManager::DrawFileMenu()
{
    if (!ImGui::BeginMenu("ファイル")) return;

    const std::vector<std::string> unsavedFileNames = CollectUnsavedFileNames();
    if (ImGui::MenuItem("すべて保存", "Ctrl+S", false, !unsavedFileNames.empty()))
    {
        SaveAllChanges();
    }
    if (!unsavedFileNames.empty() && ImGui::IsItemHovered())
    {
        std::string fileList;
        for (const std::string& fileName : unsavedFileNames)
        {
            fileList += fileName + "\n";
        }
        fileList.pop_back();
        ImGui::SetTooltip("%s", fileList.c_str());
    }
    if (ImGui::MenuItem("保存した値にすべて戻す..."))
    {
        isRevertAllRequested_ = true;
    }

    ImGui::Separator();
    if (ImGui::MenuItem("終了", "Alt+F4"))
    {
        // メッセージループがWM_QUITを受け取って終了処理に進む
        PostQuitMessage(0);
    }
    ImGui::EndMenu();
}

void DebugGuiManager::DrawEditMenu()
{
    if (!ImGui::BeginMenu("編集")) return;

    if (ImGui::MenuItem("元に戻す", "Ctrl+Z", false, CanUndo()))
    {
        Undo();
    }
    if (ImGui::MenuItem("やり直す", "Ctrl+Y", false, CanRedo()))
    {
        Redo();
    }
    ImGui::EndMenu();
}

void DebugGuiManager::DrawSceneMenu()
{
    if (!ImGui::BeginMenu("シーン")) return;

    for (const std::string& sceneName : sceneNames_)
    {
        if (ImGui::MenuItem(sceneName.c_str(), nullptr, sceneName == currentSceneName_))
        {
            requestedSceneName_ = sceneName;
        }
    }
    if (sceneNames_.empty())
    {
        ImGui::MenuItem("シーンが登録されていない", nullptr, false, false);
    }
    ImGui::EndMenu();
}

void DebugGuiManager::DrawWindowMenu()
{
    if (!ImGui::BeginMenu("ウィンドウ")) return;

    ImGui::MenuItem("アウトライナー", nullptr, &isOutlinerOpen_);
    ImGui::MenuItem("インスペクター", nullptr, &isInspectorOpen_);
    ImGui::Separator();
    ImGui::MenuItem("ログ", nullptr, &isLogOpen_);
    ImGui::MenuItem("GPU 時間", nullptr, &isGpuProfilerOpen_);
    ImGui::SetItemTooltip("パスごとの GPU 時間を表とグラフで出す");
    ImGui::MenuItem("描画の統計", nullptr, &isRenderStatisticsOpen_);
    ImGui::SetItemTooltip("カリングを止める操作と、カリングの前後の数・三角形の数");
    ImGui::MenuItem("バッファビューアー", nullptr, &isBufferViewerOpen_);
    ImGui::SetItemTooltip("深度・法線・影・フロクセル・体の跡を画像で見る");
    ImGui::MenuItem("パーティクルエディター", nullptr, &isParticleEditorOpen_);
    ImGui::MenuItem("保存データ", nullptr, &isParameterStoreOpen_);
    ImGui::SetItemTooltip("調整値の JSON をそのまま見て編集する");
    ImGui::Separator();
    if (ImGui::MenuItem("レイアウトを最初に戻す"))
    {
        // 開くウィンドウは、並びを作り直したフレームに最初の状態へ戻す
        ImGuiManager::RequestLayoutReset();
    }
    ImGui::Separator();
    // 隠すとメニューも消えるので、戻すキーが分かるように右にF1を出しておく
    if (ImGui::MenuItem("エディターを隠す", "F1"))
    {
        ImGuiManager::ToggleGui();
    }
    ImGui::EndMenu();
}

void DebugGuiManager::DrawHelpMenu()
{
    if (!ImGui::BeginMenu("ヘルプ")) return;

    if (ImGui::MenuItem("ショートカット"))
    {
        isShortcutListRequested_ = true;
    }
    ImGui::EndMenu();
}

void DebugGuiManager::DrawMenuBarStatus()
{
    TimeManager& time = TimeManager::GetInstance();
    const ImGuiStyle& style = ImGui::GetStyle();

    const std::vector<std::string> unsavedFileNames = CollectUnsavedFileNames();
    const std::string unsavedLabel = std::format("{} 保存していない変更 {}", EditorIcon::kDot, unsavedFileNames.size());
    const std::string pauseLabel = time.IsPaused() ? EditorGui::WithIcon(EditorIcon::kPlay, "再開") : EditorGui::WithIcon(EditorIcon::kPause, "一時停止");
    const float speedWidth = ImGui::GetFontSize() * 7.0f;

    // 右に寄せるため、並べる物の幅を先に足す
    float statusWidth = ImGui::CalcTextSize(pauseLabel.c_str()).x + style.FramePadding.x * 2.0f + style.ItemSpacing.x
        + speedWidth + style.ItemSpacing.x;
    if (!unsavedFileNames.empty())
    {
        statusWidth += ImGui::CalcTextSize(unsavedLabel.c_str()).x + style.ItemSpacing.x * 2.0f;
    }
    const float offset = ImGui::GetContentRegionAvail().x - statusWidth;
    if (offset > 0.0f)
    {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + offset);
    }

    // 押し間違えて保存しないよう、ボタンにせず知らせるだけにし、マウスを置くとファイルを出す
    if (!unsavedFileNames.empty())
    {
        ImGui::TextColored(EditorGui::kUnsavedColor, "%s", unsavedLabel.c_str());
        if (ImGui::IsItemHovered())
        {
            std::string fileList;
            for (const std::string& fileName : unsavedFileNames)
            {
                fileList += fileName + "\n";
            }
            ImGui::SetTooltip("%s保存は Ctrl+S か「ファイル」→「すべて保存」", fileList.c_str());
        }
        ImGui::Spacing();
    }

    if (MenuBarButton(pauseLabel.c_str(), "ゲームの時間を止める・進める"))
    {
        if (time.IsPaused())
        {
            time.Resume();
        }
        else
        {
            time.Pause();
        }
    }

    float timeScale = time.GetTimeScale();
    ImGui::SetNextItemWidth(speedWidth);
    if (ImGui::SliderFloat("##TimeScale", &timeScale, 0.0f, 5.0f, "速さ %.2fx"))
    {
        time.SetTimeScale(timeScale);
    }
    ImGui::SetItemTooltip("ゲームの時間の速さ。右クリックで等倍に戻す");
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
    {
        time.SetTimeScale(1.0f);
    }
}

void DebugGuiManager::DrawMenuPopups()
{
    if (isRevertAllRequested_)
    {
        isRevertAllRequested_ = false;
        PropertyBinder::OpenRevertToSavedPopup({});
    }
    PropertyBinder::DrawRevertToSavedPopup({});

    constexpr const char* kShortcutPopupName = "ショートカット###ShortcutList";
    if (isShortcutListRequested_)
    {
        isShortcutListRequested_ = false;
        ImGui::OpenPopup(kShortcutPopupName);
    }
    if (ImGui::BeginPopupModal(kShortcutPopupName, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        if (ImGui::BeginTable("Shortcuts", 2, EditorTable::kFlags))
        {
            ImGui::TableSetupColumn("キー", ImGuiTableColumnFlags_WidthFixed, EditorTable::NumberColumnWidth("Ctrl+Y / Ctrl+Shift+Z"));
            ImGui::TableSetupColumn("すること", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 28.0f);
            ImGui::TableHeadersRow();
            for (const ShortcutDescription& shortcut : kShortcuts)
            {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextUnformatted(shortcut.keys);
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(shortcut.description);
            }
            ImGui::EndTable();
        }
        ImGui::TextDisabled("Ctrl のショートカットは、ゲーム画面ではないウィンドウを触っているときに使える");
        if (ImGui::Button("閉じる", ImVec2(120.0f, 0.0f)) || ImGui::IsKeyPressed(ImGuiKey_Escape))
        {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void DebugGuiManager::MarkWindowSettingsDirtyIfChanged()
{
    std::vector<bool> currentStates;
    currentStates.reserve(windowOpenFlags_.size());
    for (const WindowOpenFlag& flag : windowOpenFlags_)
    {
        currentStates.push_back(*flag.isOpen);
    }
    // 最初のフレームは読み込んだ状態を覚えるだけにする
    if (!previousWindowOpenStates_.empty() && currentStates != previousWindowOpenStates_)
    {
        ImGui::MarkIniSettingsDirty();
    }
    previousWindowOpenStates_ = std::move(currentStates);
}

void DebugGuiManager::ReadWindowSetting(const char* line)
{
    const std::string_view text(line);
    const size_t separator = text.find('=');
    if (separator == std::string_view::npos)
    {
        return;
    }
    const std::string_view settingName = text.substr(0, separator);
    const bool isOpen = text.substr(separator + 1) == "1";
    for (const WindowOpenFlag& flag : windowOpenFlags_)
    {
        if (settingName == flag.settingName)
        {
            *flag.isOpen = isOpen;
        }
    }
}

void DebugGuiManager::WriteWindowSettings(ImGuiTextBuffer* buffer) const
{
    buffer->appendf("[%s][State]\n", kWindowSettingsTypeName);
    for (const WindowOpenFlag& flag : windowOpenFlags_)
    {
        buffer->appendf("%s=%d\n", flag.settingName, *flag.isOpen ? 1 : 0);
    }
    buffer->append("\n");
}

void DebugGuiManager::DrawRenderStatisticsWindow()
{
    if (!isRenderStatisticsOpen_) return;

    if (!ImGui::Begin(EditorWindowName::kRenderStatistics, &isRenderStatisticsOpen_))
    {
        ImGui::End();
        return;
    }
    isRenderStatisticsVisible_ = true;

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
        ImGui::SetTooltip("ゲーム画面の右上に重ねて出す");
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
    if (!ImGuiManager::IsGuiVisible()) return;

    D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle = shaderDescriptorHeap->GetGPUHandle(srvIndexToShow);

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
}

void DebugGuiManager::EndSceneView()
{
    if (!isSceneViewBegun_) return;

    isSceneViewBegun_ = false;
    ImGui::End();
}

#else

void DebugGuiManager::BeginSceneView(ShaderDescriptorHeap*, uint32_t) {}
void DebugGuiManager::EndSceneView() {}

#endif

}
