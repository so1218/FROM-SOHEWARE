#include "pch.h"
#include "ImGuiManager.h"
#include "EditorWindowName.h"
#include "WorldTransform.h"
#include "Camera.h"
#include "DebugDraw.h"
#include "DevError.h"

namespace FS
{

// 開発用のビルドはエディター表示、リリースとImGuiなしのビルドはゲーム画面から始める
#if defined(ENABLE_IMGUI) && defined(ENABLE_DEV_TOOLS)
bool ImGuiManager::isGuiVisible_ = true;
#else
bool ImGuiManager::isGuiVisible_ = false;
#endif
bool ImGuiManager::isDockInitialized_ = false;
int ImGuiManager::framesSinceGuiShown_ = 0;
bool ImGuiManager::isSceneResetRequested_ = false;
int ImGuiManager::gizmoOperation_ = ImGuizmo::TRANSLATE;
Vector2 ImGuiManager::sceneRectMin_ = { 0.0f, 0.0f };
Vector2 ImGuiManager::sceneRectSize_ = { 0.0f, 0.0f };
bool ImGuiManager::isSceneHovered_ = false;
Matrix4x4 ImGuiManager::gizmoViewMatrix_ = Matrix4x4::MakeIdentity();
Matrix4x4 ImGuiManager::gizmoProjMatrix_ = Matrix4x4::MakeIdentity();

void ImGuiManager::Initialize(
    HWND hwnd,
    ID3D12Device* device,
    D3D12_RENDER_TARGET_VIEW_DESC rtvDesc,
    const DXGI_SWAP_CHAIN_DESC1& swapChainDesc,
    ID3D12DescriptorHeap* srvDescriptorHeap,
    D3D12_CPU_DESCRIPTOR_HANDLE cpuHandle,
    D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle)
{
#ifdef ENABLE_IMGUI
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigFlags |= ImGuiConfigFlags_DpiEnableScaleFonts;

    io.IniFilename = "imgui_layout.ini";

    // デバッグ描画も、始まりの状態をそろえる
    DebugDraw::SetEnabled(isGuiVisible_);

    // フォント
    std::string fontPath = "Engine/Assets/Fonts/NotoSansJP-Bold.ttf";
    // Windowsの拡大率で、125%なら1.25
    // 最初から大きな文字で作るので、拡大してもぼやけない
    const float dpiScale = static_cast<float>(GetDpiForWindow(hwnd)) / USER_DEFAULT_SCREEN_DPI;
    float fontSize = 16.0f * dpiScale;

    ImFontConfig fontConfig;
    fontConfig.PixelSnapH = true;

    static const ImWchar ranges[] =
    {
        0x0020, 0x00FF, // 基本ラテン文字と、その補助
        0x2000, 0x206F, // … ― ‥ などの句読点
        0x2190, 0x21FF, // → ← などの矢印
        0x25A0, 0x25FF, // ◆ ● ■ などの図形
        0x2600, 0x26FF, // ★ ☆ などの記号
        0x3000, 0x303F, // 「」『』、〜 などの和文の記号
        0x3040, 0x309F, // ひらがな
        0x30A0, 0x30FF, // カタカナ
        0x4E00, 0x9FFF, // 漢字
        0xFF00, 0xFFEF, // 全角の英数字と記号、半角カナ
        0,
    };

    ImFont* font = io.Fonts->AddFontFromFileTTF(fontPath.c_str(), fontSize, &fontConfig, ranges);

    if (!font)
    {
        io.Fonts->AddFontDefault();
        DevError::Report(std::format("エディターのフォントを読めなかったので、ImGuiの既定のフォントを使う: {}\nこの場所にフォントのファイルを置く", fontPath));
    }

    ImGuiStyle& style = ImGui::GetStyle();

    // 暗いテーマをもとに、下で色を上書きする
    ImGui::StyleColorsDark();

    // 色
    const ImVec4 bgDark = ImVec4(0.03f, 0.03f, 0.03f, 0.95f);
    const ImVec4 bgPanel = ImVec4(0.05f, 0.05f, 0.05f, 0.85f);
    const ImVec4 textParchment = ImVec4(0.96f, 0.94f, 0.88f, 1.00f);
    const ImVec4 textDisabled = ImVec4(0.45f, 0.43f, 0.40f, 1.00f);

    const ImVec4 navyBase = ImVec4(0.03f, 0.07f, 0.15f, 1.00f);
    const ImVec4 navyHover = ImVec4(0.06f, 0.12f, 0.25f, 1.00f);
    const ImVec4 navyActive = ImVec4(0.10f, 0.18f, 0.35f, 1.00f);
    const ImVec4 navyBorder = ImVec4(0.08f, 0.14f, 0.26f, 0.85f);

    // ウィンドウと背景
    style.Colors[ImGuiCol_WindowBg] = bgDark;
    style.Colors[ImGuiCol_ChildBg] = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    style.Colors[ImGuiCol_PopupBg] = ImVec4(0.04f, 0.04f, 0.04f, 0.96f);
    // 確認のポップアップを出している間に後ろへかぶせる色
    // ポップアップに目が行くよう、後ろを暗く沈める
    style.Colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.6f);
    style.Colors[ImGuiCol_Border] = navyBorder;
    style.Colors[ImGuiCol_BorderShadow] = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);

    // フレーム
    style.Colors[ImGuiCol_FrameBg] = ImVec4(0.05f, 0.05f, 0.05f, 0.90f);
    style.Colors[ImGuiCol_FrameBgHovered] = ImVec4(0.04f, 0.08f, 0.16f, 0.90f);
    style.Colors[ImGuiCol_FrameBgActive] = ImVec4(0.06f, 0.12f, 0.22f, 0.95f);

    // タイトルバーとメニュー
    style.Colors[ImGuiCol_TitleBg] = ImVec4(0.02f, 0.02f, 0.02f, 1.00f);
    style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.04f, 0.07f, 0.14f, 1.00f);
    style.Colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.02f, 0.02f, 0.02f, 0.75f);
    style.Colors[ImGuiCol_MenuBarBg] = ImVec4(0.04f, 0.04f, 0.04f, 1.00f);

    // ボタン
    style.Colors[ImGuiCol_Button] = navyBase;
    style.Colors[ImGuiCol_ButtonHovered] = navyHover;
    style.Colors[ImGuiCol_ButtonActive] = navyActive;

    // ヘッダー
    style.Colors[ImGuiCol_Header] = ImVec4(0.04f, 0.08f, 0.16f, 0.75f);
    style.Colors[ImGuiCol_HeaderHovered] = navyHover;
    style.Colors[ImGuiCol_HeaderActive] = navyActive;

    // タブ
    style.Colors[ImGuiCol_Tab] = ImVec4(0.04f, 0.04f, 0.04f, 1.00f);
    style.Colors[ImGuiCol_TabHovered] = navyHover;
    style.Colors[ImGuiCol_TabActive] = ImVec4(0.05f, 0.10f, 0.20f, 1.00f);
    style.Colors[ImGuiCol_TabUnfocused] = ImVec4(0.03f, 0.03f, 0.03f, 1.00f);
    style.Colors[ImGuiCol_TabUnfocusedActive] = ImVec4(0.03f, 0.06f, 0.12f, 1.00f);

    // スライダーと区切り線、チェックマーク
    style.Colors[ImGuiCol_SliderGrab] = navyBase;
    style.Colors[ImGuiCol_SliderGrabActive] = navyActive;
    style.Colors[ImGuiCol_CheckMark] = navyActive;
    style.Colors[ImGuiCol_Separator] = navyBorder;
    style.Colors[ImGuiCol_SeparatorHovered] = navyHover;
    style.Colors[ImGuiCol_SeparatorActive] = navyActive;
    style.Colors[ImGuiCol_ResizeGrip] = ImVec4(0.04f, 0.08f, 0.16f, 0.50f);
    style.Colors[ImGuiCol_ResizeGripHovered] = navyHover;
    style.Colors[ImGuiCol_ResizeGripActive] = navyActive;

    // スクロールバー
    style.Colors[ImGuiCol_ScrollbarBg] = ImVec4(0.02f, 0.02f, 0.02f, 0.60f);
    style.Colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.04f, 0.08f, 0.15f, 0.80f);
    style.Colors[ImGuiCol_ScrollbarGrabHovered] = navyHover;
    style.Colors[ImGuiCol_ScrollbarGrabActive] = navyActive;

    // テキスト
    style.Colors[ImGuiCol_Text] = textParchment;
    style.Colors[ImGuiCol_TextDisabled] = textDisabled;

    // ドッキングプレビュー
    style.Colors[ImGuiCol_DockingPreview] = ImVec4(0.08f, 0.14f, 0.26f, 0.40f);

    // 表とグラフも、ImGuiの灰色と明るい青を使わず紺と生成りにそろえる
    style.Colors[ImGuiCol_TableHeaderBg] = ImVec4(0.04f, 0.07f, 0.14f, 1.00f);
    style.Colors[ImGuiCol_TableBorderStrong] = navyBorder;
    style.Colors[ImGuiCol_TableBorderLight] = ImVec4(0.06f, 0.10f, 0.18f, 1.00f);
    style.Colors[ImGuiCol_TableRowBg] = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    style.Colors[ImGuiCol_TableRowBgAlt] = ImVec4(0.96f, 0.94f, 0.88f, 0.03f);
    style.Colors[ImGuiCol_PlotLines] = ImVec4(0.72f, 0.70f, 0.64f, 1.00f);
    style.Colors[ImGuiCol_PlotLinesHovered] = textParchment;
    style.Colors[ImGuiCol_PlotHistogram] = ImVec4(0.16f, 0.27f, 0.45f, 0.85f);
    style.Colors[ImGuiCol_PlotHistogramHovered] = ImVec4(0.22f, 0.35f, 0.56f, 0.90f);

    // 余白と角の丸み、枠線
    style.Alpha = 1.0f;
    style.WindowPadding = ImVec2(10, 10);
    style.FramePadding = ImVec2(6, 4);
    style.ItemSpacing = ImVec2(8, 6);
    style.ItemInnerSpacing = ImVec2(6, 4);
    style.ScrollbarSize = 12.0f;
    style.GrabMinSize = 10.0f;

    style.WindowRounding = 0.0f;
    style.ChildRounding = 0.0f;
    style.FrameRounding = 2.0f;
    style.PopupRounding = 0.0f;
    style.ScrollbarRounding = 0.0f;
    style.GrabRounding = 2.0f;
    style.TabRounding = 0.0f;

    style.WindowBorderSize = 1.0f;
    style.FrameBorderSize = 1.0f;
    style.PopupBorderSize = 1.0f;

    style.WindowTitleAlign = ImVec2(0.5f, 0.5f);

    io.FontGlobalScale = 1.0f;

    // 余白やボタンの大きさも拡大率に合わせる
    style.ScaleAllSizes(dpiScale);

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX12_Init(device,
        swapChainDesc.BufferCount,
        rtvDesc.Format,
        srvDescriptorHeap,
        cpuHandle,
        gpuHandle);
#endif
}

void ImGuiManager::ToggleGui()
{
    // ImGuiのないビルドにはエディターがないので、ゲーム画面のまま
#ifdef ENABLE_IMGUI
    isGuiVisible_ = !isGuiVisible_;
    DebugDraw::SetEnabled(isGuiVisible_);
#endif
}

void ImGuiManager::BeginFrame()
{
#ifdef ENABLE_IMGUI
    ImGui_ImplDX12_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    ImGuizmo::BeginFrame();
    ImGuizmo::SetImGuiContext(ImGui::GetCurrentContext());

    // F1キーでエディター表示とゲーム画面を切り替える
    if (ImGui::IsKeyPressed(ImGuiKey_F1, false))
    {
        ToggleGui();
    }

    if (isGuiVisible_)
    {
        DrawMenuBar();
    }

    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGuiID dockspace_id = ImGui::GetID("MainDockSpace");

    ImVec2 dockPosition = viewport->Pos;
    ImVec2 dockSize = viewport->Size;

    // メニューバーが出ているときは、その下からDockSpaceを置く
    if (isGuiVisible_ && ImGui::GetItemRectSize().y > 0.0f)
    {
        dockPosition.y += ImGui::GetItemRectSize().y;
        dockSize.y -= ImGui::GetItemRectSize().y;
    }

    ImGuiIO& io = ImGui::GetIO();
    bool hasIniFile = (io.IniFilename != nullptr && std::filesystem::exists(io.IniFilename));

    // 保存したレイアウトが無いときだけ、最初の並びを作る
    if (!isDockInitialized_ && !hasIniFile)
    {
        isDockInitialized_ = true;

        ImGui::DockBuilderRemoveNode(dockspace_id);
        ImGui::DockBuilderAddNode(dockspace_id, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(dockspace_id, dockSize);

        ImGuiID dock_main_id = dockspace_id;
        ImGuiID dock_id_down, dock_id_right;

        ImGui::DockBuilderSplitNode(dock_main_id, ImGuiDir_Right, 0.35f, &dock_id_right, &dock_main_id);
        ImGui::DockBuilderSplitNode(dock_main_id, ImGuiDir_Down, 0.3f, &dock_id_down, &dock_main_id);

        ImGui::DockBuilderDockWindow(EditorWindowName::kGlobalDebug, dock_id_down);
        ImGui::DockBuilderDockWindow(EditorWindowName::kScene, dock_main_id);
        ImGui::DockBuilderDockWindow(EditorWindowName::kParticleEditor, dock_id_down);
        ImGui::DockBuilderDockWindow(EditorWindowName::kParameterStore, dock_id_down);
        ImGui::DockBuilderDockWindow(EditorWindowName::kSceneSelect, dock_id_down);
        ImGui::DockBuilderDockWindow(EditorWindowName::kLog, dock_id_down);

        ImGui::DockBuilderFinish(dockspace_id);
    }
    else if (!isDockInitialized_ && hasIniFile)
    {
        isDockInitialized_ = true;
    }

    // エディターを隠している間も、DockSpaceは作り続ける
    ImGui::SetNextWindowPos(dockPosition);
    ImGui::SetNextWindowSize(dockSize);
    ImGui::SetNextWindowViewport(viewport->ID);

    ImGuiWindowFlags window_flags =
        ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus |
        ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoBackground;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("DockSpaceWindow", nullptr, window_flags);
    ImGui::PopStyleVar(3);

    ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_PassthruCentralNode);

    ImGui::End();

    // 並んだタブはあとから出たウィンドウが選ばれるので、エディターを出してから少し待って全体のデバッグ情報を前に出す
    constexpr int kFramesBeforeSelectingTab = 3;
    if (!isGuiVisible_)
    {
        framesSinceGuiShown_ = 0;
    }
    else if (framesSinceGuiShown_ < kFramesBeforeSelectingTab)
    {
        ++framesSinceGuiShown_;
        if (framesSinceGuiShown_ == kFramesBeforeSelectingTab)
        {
            ImGui::SetWindowFocus(EditorWindowName::kGlobalDebug);
        }
    }
#endif
}

void ImGuiManager::DrawMenuBar()
{
#ifdef ENABLE_IMGUI
    if (ImGui::BeginMainMenuBar())
    {
        if (ImGui::BeginMenu("ファイル"))
        {
            if (ImGui::MenuItem("終了", "Alt+F4"))
            {
                // メッセージループがWM_QUITを受け取って終了処理に進む
                PostQuitMessage(0);
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("ビュー"))
        {
            if (ImGui::MenuItem("レイアウトの初期化"))
            {
                ImGuiIO& io = ImGui::GetIO();
                if (io.IniFilename != nullptr)
                {
                    std::filesystem::remove(io.IniFilename);
                }

                // 次のフレームで最初の並びを作り直す
                isDockInitialized_ = false;
                framesSinceGuiShown_ = 0;
            }

            if (ImGui::MenuItem("シーン表示サイズのリセット"))
            {
                isSceneResetRequested_ = true;
            }
            ImGui::EndMenu();
        }

        ImGui::EndMainMenuBar();
    }
#endif
}

void ImGuiManager::EndFrame(ID3D12GraphicsCommandList* commandList)
{
#ifdef ENABLE_IMGUI
    ImGui::Render();

    ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), commandList);
#endif
}
void ImGuiManager::Finalize()
{
#ifdef ENABLE_IMGUI
    // 初期化と逆の順に片付ける
    ImGui_ImplDX12_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
#endif
}

void ImGuiManager::UpdateGizmoOperation()
{
#ifdef ENABLE_IMGUI
    if (ImGui::IsKeyPressed(ImGuiKey_1))
    {
        gizmoOperation_ = ImGuizmo::TRANSLATE;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_2))
    {
        gizmoOperation_ = ImGuizmo::ROTATE;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_3))
    {
        gizmoOperation_ = ImGuizmo::SCALE;
    }
#endif
}

void ImGuiManager::MakeRightHandedCamera(Matrix4x4& outView, Matrix4x4& outProjection)
{
    // 左手系を右手系にするため、ビュー行列はZの列を反転する
    outView = gizmoViewMatrix_;
    outView.m[0][2] = -outView.m[0][2];
    outView.m[1][2] = -outView.m[1][2];
    outView.m[2][2] = -outView.m[2][2];
    outView.m[3][2] = -outView.m[3][2];

    // 射影行列はZの行を反転する
    outProjection = gizmoProjMatrix_;
    outProjection.m[2][0] = -outProjection.m[2][0];
    outProjection.m[2][1] = -outProjection.m[2][1];
    outProjection.m[2][2] = -outProjection.m[2][2];
    outProjection.m[2][3] = -outProjection.m[2][3];
}

void ImGuiManager::DrawGizmo(WorldTransform& transform)
{
#ifdef ENABLE_IMGUI
    UpdateGizmoOperation();

    Matrix4x4 rhViewMatrix;
    Matrix4x4 rhProjMatrix;
    MakeRightHandedCamera(rhViewMatrix, rhProjMatrix);

    Matrix4x4 worldMatrix = Matrix4x4::MakeAffine(transform.scale_, transform.rotation_, transform.translation_);

    ImGuizmo::PushID(reinterpret_cast<void*>(&transform));

    ImGui::PushID(reinterpret_cast<void*>(&transform));

    ImGuizmo::Manipulate(
        &rhViewMatrix.m[0][0],
        &rhProjMatrix.m[0][0],
        (ImGuizmo::OPERATION)gizmoOperation_,
        ImGuizmo::WORLD,
        &worldMatrix.m[0][0]
    );

    // ドラッグしている間だけ、Gizmoの結果をtransformに戻す
    if (ImGuizmo::IsUsing())
    {
        Vector3 translation, rotationDeg, scale;
        ImGuizmo::DecomposeMatrixToComponents(
            &worldMatrix.m[0][0],
            &translation.x,
            &rotationDeg.x,
            &scale.x
        );

        transform.translation_ = translation;
        transform.scale_ = scale;

        const float toRadian = Math::PI / 180.0f;
        transform.SetRotationEuler(rotationDeg * toRadian);
    }

    ImGuizmo::PopID();

    ImGui::PopID();
#endif
}

bool ImGuiManager::DrawGizmoMatrix(Matrix4x4& worldMatrix)
{
#ifdef ENABLE_IMGUI
    UpdateGizmoOperation();

    Matrix4x4 rhViewMatrix;
    Matrix4x4 rhProjMatrix;
    MakeRightHandedCamera(rhViewMatrix, rhProjMatrix);

    bool isEdited = false;
    ImGuizmo::Manipulate(
        &rhViewMatrix.m[0][0],
        &rhProjMatrix.m[0][0],
        (ImGuizmo::OPERATION)gizmoOperation_,
        ImGuizmo::WORLD,
        &worldMatrix.m[0][0]
    );

    if (ImGuizmo::IsUsing())
    {
        isEdited = true;
    }
    return isEdited;
#endif
    return false;
}

void ImGuiManager::SetGizmoCamera(const Matrix4x4& view, const Matrix4x4& proj)
{
#ifdef ENABLE_IMGUI
    gizmoViewMatrix_ = view;
    gizmoProjMatrix_ = proj;
#endif
}

void ImGuiManager::SetSceneViewRect(const Vector2& min, const Vector2& size, bool isHovered)
{
#ifdef ENABLE_IMGUI
    sceneRectMin_ = min;
    sceneRectSize_ = size;
    isSceneHovered_ = isHovered;
#endif
}

}
