#pragma once
#include "Vector.h"

namespace FS
{

class LightManager;
class DebugCamera;
class Engine;
class ShaderDescriptorHeap;
class PropertyBinder;
class ParticleEditor;

/// エディターのメニューとウィンドウを出し、保存と元に戻すのショートカットを受け付ける
class DebugGuiManager
{
public:
    DebugGuiManager();
    ~DebugGuiManager();

    void Initialize(Engine* engine, LightManager* lightManager, DebugCamera* debugCamera);

    /// ImGuiのフレームを始めたあと、ゲームのDebugGuiより前に呼ぶ
    void BeginFrame();
    /// ゲームのDebugGuiを呼び終えてから呼ぶ
    void EndFrame();

    void BeginSceneView(ShaderDescriptorHeap* shaderDescriptorHeap, uint32_t srvIndexToShow);
    void EndSceneView();

    /// 毎フレーム渡す
    void SetSceneList(const std::vector<std::string>& sceneNames, const std::string& currentSceneName);
    /// 受け取ると空に戻る
    std::optional<std::string> TakeSceneChangeRequest();

    bool* GetParticleEditorOpenFlag() { return &isParticleEditorOpen_; }

private:
    Engine* engine_ = nullptr;
    LightManager* lightManager_ = nullptr;
    DebugCamera* debugCamera_ = nullptr;

    /// フレームの途中で表示が切り替わっても、Beginした回だけEndするために覚えておく
    bool isSceneViewBegun_ = false;

    // 最初の状態はwindowOpenFlags_で決め、そのあとはimgui_layout.iniに書いて次の起動に持ち越す
    bool isOutlinerOpen_ = false;
    bool isInspectorOpen_ = false;
    bool isLogOpen_ = false;
    bool isGpuProfilerOpen_ = false;
    bool isBufferViewerOpen_ = false;
    bool isRenderStatisticsOpen_ = false;
    bool isParticleEditorOpen_ = false;
    bool isParameterStoreOpen_ = false;

    struct WindowOpenFlag
    {
        /// ウィンドウの見出しを変えても変えない
        const char* settingName = nullptr;
        bool* isOpen = nullptr;
        bool isOpenByDefault = false;
    };
    std::vector<WindowOpenFlag> windowOpenFlags_;
    /// 変わったときだけimgui_layout.iniを書き直すために比べる
    std::vector<bool> previousWindowOpenStates_;

    /// パーティクルエディターを最後に触ったときだけ、プリセットの変更を戻す
    enum class UndoTarget
    {
        Inspector,
        ParticleEditor,
    };
    UndoTarget undoTarget_ = UndoTarget::Inspector;

    /// 描画の統計のタブが前に出ていたか
    bool isRenderStatisticsVisible_ = false;
    /// 最初の並びを作ったあと、ログのタブを前に出す
    bool isLogTabFocusRequested_ = false;
    bool isPerformanceOverlayVisible_ = true;

    // シーンの切り替え
    std::vector<std::string> sceneNames_;
    std::string currentSceneName_;
    std::optional<std::string> requestedSceneName_;

    // メニューから開くポップアップ
    bool isRevertAllRequested_ = false;
    bool isShortcutListRequested_ = false;

    /// デバッグカメラの設定をEngineGlobal.jsonに保存する
    std::unique_ptr<PropertyBinder> engineBinder_;

    void HandleShortcuts();
    /// しゃがむCtrlとぶつからないよう、ゲーム画面を触っている間はショートカットを受け付けない
    bool IsEditorWindowFocused() const;

    // 保存と元に戻すは、インスペクターの値とパーティクルのプリセットの両方を受け持つ
    /// パーティクルは「Particle/」を前に付ける
    std::vector<std::string> CollectUnsavedFileNames() const;
    void SaveAllChanges();
    /// 最後に触ったウィンドウから、元に戻す相手を決める
    void UpdateUndoTarget();
    bool CanUndo() const;
    bool CanRedo() const;
    void Undo();
    void Redo();
    ParticleEditor* GetParticleEditor() const;

    // 上のメニューバー
    void DrawMainMenuBar();
    void DrawFileMenu();
    void DrawEditMenu();
    void DrawSceneMenu();
    void DrawWindowMenu();
    void DrawHelpMenu();
    /// メニューバーの右端に、一時停止とゲームの速さを並べる
    void DrawMenuBarStatus();
    void DrawMenuPopups();

    // ウィンドウの開き閉じ
    void ResetWindowOpenStates();
    void MarkWindowSettingsDirtyIfChanged();
    /// 1行は「名前=0か1」
    void ReadWindowSetting(const char* line);
    void WriteWindowSettings(ImGuiTextBuffer* buffer) const;

    void DrawRenderStatisticsWindow();
    /// ゲーム画面の右上に重ねる
    void DrawPerformanceOverlay(const ImVec2& sceneMin, const ImVec2& sceneMax);
    // ゲーム画面の上のメニューバー
    void DrawSceneMenuBar();
    void DrawGizmoOperationButtons();
    void DrawDisplayMenu();
    void DrawDebugCameraMenu();
};

}
