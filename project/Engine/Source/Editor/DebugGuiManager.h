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

/// エディターの枠組みを出す
/// 上のメニューバー、ゲームの絵を出すゲーム画面、アウトライナーとインスペクター、ログなどのツールのウィンドウ
class DebugGuiManager
{
public:
    DebugGuiManager();
    ~DebugGuiManager();

    void Initialize(Engine* engine, LightManager* lightManager, DebugCamera* debugCamera);

    /// フレームの初めに、インスペクターの見出しを出す
    void BeginFrame();
    /// フレームの終わりに、メニューバーとツールのウィンドウを出し、ショートカットを受け付ける
    void EndFrame();

    void BeginSceneView(ShaderDescriptorHeap* shaderDescriptorHeap, uint32_t srvIndexToShow);
    void EndSceneView();

    /// メニューの「シーン」に並べるシーンと、今のシーンの名前を毎フレーム渡す
    void SetSceneList(const std::vector<std::string>& sceneNames, const std::string& currentSceneName);
    /// メニューで選ばれたシーンの名前で、受け取ると空に戻る
    std::optional<std::string> TakeSceneChangeRequest();

    /// パーティクルエディターを開いているか
    bool* GetParticleEditorOpenFlag() { return &isParticleEditorOpen_; }

private:
    Engine* engine_ = nullptr;
    LightManager* lightManager_ = nullptr;
    DebugCamera* debugCamera_ = nullptr;

    /// フレームの途中で表示が切り替わっても、Beginした回だけEndするために覚えておく
    bool isSceneViewBegun_ = false;

    // ウィンドウを開いているか
    // 最初の状態はwindowOpenFlags_で決め、そのあとはimgui_layout.iniに書いて次の起動に持ち越す
    bool isOutlinerOpen_ = false;
    bool isInspectorOpen_ = false;
    bool isLogOpen_ = false;
    bool isGpuProfilerOpen_ = false;
    bool isBufferViewerOpen_ = false;
    bool isRenderStatisticsOpen_ = false;
    bool isParticleEditorOpen_ = false;
    bool isParameterStoreOpen_ = false;

    /// 開き閉じを覚えるウィンドウ
    struct WindowOpenFlag
    {
        /// imgui_layout.iniに書く名前で、ウィンドウの見出しを変えても変えない
        const char* settingName = nullptr;
        bool* isOpen = nullptr;
        bool isOpenByDefault = false;
    };
    std::vector<WindowOpenFlag> windowOpenFlags_;
    /// 前のフレームの開き閉じで、変わったらimgui_layout.iniを書き直す
    std::vector<bool> previousWindowOpenStates_;

    /// 元に戻す相手で、パーティクルエディターを触っている間だけそのプリセットの変更を戻す
    enum class UndoTarget
    {
        Inspector,
        ParticleEditor,
    };
    UndoTarget undoTarget_ = UndoTarget::Inspector;

    /// 描画の統計のタブが前に出て中身が見えていたか
    bool isRenderStatisticsVisible_ = false;
    /// 最初の並びを作ったあと、下のタブでログを前に出す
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

    /// Ctrl+Sなどを受け付ける
    void HandleShortcuts();
    /// ゲーム画面ではないエディターのウィンドウを触っているか
    /// ゲーム画面を触っている間はゲームの操作(Ctrlでしゃがむなど)とぶつかるので、ショートカットを受け付けない
    bool IsEditorWindowFocused() const;

    // 保存と元に戻すは、インスペクターの値とパーティクルのプリセットの両方を受け持つ
    /// 保存していないファイルの名前で、パーティクルは「Particle/」を前に付ける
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
    /// メニューバーの右に、一時停止と時間の速さと保存していない変更の数を並べる
    void DrawMenuBarStatus();
    /// メニューから頼まれたポップアップを開いて描く
    void DrawMenuPopups();

    // ウィンドウの開き閉じ
    /// すべてのウィンドウを最初の開き閉じに戻す
    void ResetWindowOpenStates();
    /// 開き閉じが変わったら、imgui_layout.iniを書き直すようにImGuiに知らせる
    void MarkWindowSettingsDirtyIfChanged();
    /// imgui_layout.iniの「名前=0か1」の1行から、ウィンドウの開き閉じを読む
    void ReadWindowSetting(const char* line);
    void WriteWindowSettings(ImGuiTextBuffer* buffer) const;

    /// カリングを止める操作と、描画の統計のウィンドウを出す
    void DrawRenderStatisticsWindow();
    /// ゲーム画面の右上にFPSとGPUの時間を重ねる
    void DrawPerformanceOverlay(const ImVec2& sceneMin, const ImVec2& sceneMax);
    /// ゲーム画面の絵の上に、Gizmoの切り替えと表示とデバッグカメラのメニューを出す
    void DrawSceneMenuBar();
    /// 移動と回転と拡大のボタンを並べ、選んでいるものを目立たせる
    void DrawGizmoOperationButtons();
    /// デバッグ描画とスプライトと性能の表示を切り替える
    void DrawDisplayMenu();
    /// デバッグカメラのオンとオフと速さ
    void DrawDebugCameraMenu();
};

}
