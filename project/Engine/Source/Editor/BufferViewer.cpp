#include "pch.h"
#include "BufferViewer.h"
#include "Engine.h"
#include "GraphicsDevice.h"
#include "SRVManager.h"
#include "Structures.h"
#include "RootSignatureManager.h"
#include "PSOManager.h"
#include "ShadowMap.h"
#include "VolumetricFogPass.h"
#include "ImGuiManager.h"
#include "EditorWindowName.h"
#include "PIXColors.h"

namespace FS
{

namespace
{
constexpr const char* kSourceNames[] = { "深度", "法線", "シャドウマップ", "ボリュームフォグ (フロクセル)", "体の跡 (インタラクションマップ)" };
constexpr const char* kFroxelStageNames[] = { "注入", "となりとならした後", "前のフレームと混ぜた後", "手前から積み上げた後" };
constexpr int kAccumulatedStage = 3;
}

BufferViewer::BufferViewer() = default;

BufferViewer::~BufferViewer()
{
    SRVManager* srvManager = engine_ ? engine_->GetSRVManager() : nullptr;
    if (!srvManager) return;

    if (outputSrvIndex_ != 0) srvManager->FreeSRV(outputSrvIndex_);
    if (outputUavIndex_ != 0) srvManager->FreeSRV(outputUavIndex_);
}

void BufferViewer::Initialize(Engine* engine)
{
    engine_ = engine;
    ID3D12Device* device = engine_->GetGraphicsDevice()->GetDevice();
    SRVManager* srvManager = engine_->GetSRVManager();

    // ImGui が読む状態で置いておき、書くときだけ書ける状態にする
    CD3DX12_HEAP_PROPERTIES heapProperties(D3D12_HEAP_TYPE_DEFAULT);
    CD3DX12_RESOURCE_DESC textureDesc = CD3DX12_RESOURCE_DESC::Tex2D(
        DXGI_FORMAT_R8G8B8A8_UNORM, kOutputSize, kOutputSize, 1, 1, 1, 0, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);
    if (FAILED(device->CreateCommittedResource(&heapProperties, D3D12_HEAP_FLAG_NONE, &textureDesc,
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr, IID_PPV_ARGS(&outputTexture_))))
    {
        outputTexture_.Reset();
        return;
    }
    outputTexture_->SetName(L"BufferViewerOutput");

    D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
    srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvDesc.Texture2D.MipLevels = 1;
    outputSrvIndex_ = srvManager->CreateSRV(outputTexture_.Get(), srvDesc);

    D3D12_UNORDERED_ACCESS_VIEW_DESC uavDesc{};
    uavDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    uavDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
    outputUavIndex_ = srvManager->CreateUAV(outputTexture_.Get(), uavDesc);

    // 読む元と書く先の 2 つだけを並べる
    D3D12_DESCRIPTOR_HEAP_DESC heapDesc{};
    heapDesc.NumDescriptors = 2;
    heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&passHeap_));
}

bool BufferViewer::FindTarget(const Inputs& inputs, Target& target) const
{
    switch (source_)
    {
    case Source::Depth:
        if (inputs.depthSrvIndex == 0) return false;
        // 深度はポストエフェクトの間、コンピュートからも読める状態になっている
        target.srvIndex = inputs.depthSrvIndex;
        target.psoName = "BufferView2DCS";
        target.width = Engine::GetClientWidth();
        target.height = Engine::GetClientHeight();
        target.mode = BUFFER_VIEW_MODE_LINEAR_DEPTH;
        target.rangeMax = depthWhiteDistance_;
        return true;

    case Source::Normal:
        if (inputs.normalSrvIndex == 0) return false;
        target.srvIndex = inputs.normalSrvIndex;
        target.psoName = "BufferView2DCS";
        target.width = Engine::GetClientWidth();
        target.height = Engine::GetClientHeight();
        target.mode = BUFFER_VIEW_MODE_NORMAL;
        return true;

    case Source::ShadowMap:
    {
        if (!inputs.shadowMap || !inputs.shadowMap->GetResource()) return false;
        const D3D12_RESOURCE_DESC desc = inputs.shadowMap->GetResource()->GetDesc();
        target.resource = inputs.shadowMap->GetResource();
        target.srvIndex = inputs.shadowMap->GetSRVIndex();
        target.psoName = "BufferViewArrayCS";
        // 影を描いたあとはピクセルシェーダー用の状態
        target.stateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        target.needsTransition = true;
        target.width = static_cast<uint32_t>(desc.Width);
        target.height = desc.Height;
        target.mode = BUFFER_VIEW_MODE_RANGE;
        target.sliceIndex = static_cast<uint32_t>(std::clamp(shadowCascade_, 0, static_cast<int>(desc.DepthOrArraySize) - 1));
        target.rangeMin = shadowRangeMin_;
        target.rangeMax = shadowRangeMax_;
        return true;
    }

    case Source::Froxel:
    {
        if (!inputs.isVolumetricFogEnabled || !inputs.volumetricFogPass) return false;
        const VolumetricFogPass::DebugFroxel froxel =
            inputs.volumetricFogPass->GetDebugFroxel(static_cast<VolumetricFogPass::DebugFroxelStage>(froxelStage_));
        if (!froxel.resource) return false;

        const D3D12_RESOURCE_DESC desc = froxel.resource->GetDesc();
        target.resource = froxel.resource;
        target.srvIndex = froxel.srvIndex;
        target.psoName = "BufferView3DCS";
        target.stateBefore = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
        target.needsTransition = true;
        target.width = static_cast<uint32_t>(desc.Width);
        target.height = desc.Height;
        target.sliceIndex = static_cast<uint32_t>(std::clamp(froxelSlice_, 0, static_cast<int>(desc.DepthOrArraySize) - 1));
        if (!isFroxelAlphaShown_)
        {
            target.mode = BUFFER_VIEW_MODE_COLOR;
            target.rangeMax = froxelExposure_;
        }
        else
        {
            target.mode = BUFFER_VIEW_MODE_ALPHA_RANGE;
            // 積み上げた後の a は透過率なので、はじめから 0 ~ 1
            target.rangeMax = froxelStage_ == kAccumulatedStage ? 1.0f : froxelExtinctionMax_;
        }
        return true;
    }

    case Source::InteractionMap:
        if (inputs.interactionSrvIndex == 0) return false;
        // 書いたあとはどのシェーダーからも読める状態にしてある
        target.srvIndex = inputs.interactionSrvIndex;
        target.psoName = "BufferView2DCS";
        target.width = inputs.interactionWidth;
        target.height = inputs.interactionHeight;
        target.mode = BUFFER_VIEW_MODE_RAW;
        return true;
    }
    return false;
}

void BufferViewer::Execute(ID3D12GraphicsCommandList* commandList, const Inputs& inputs)
{
    // DebugGui が毎フレーム立て直すので、閉じたら次のフレームから変換しない
    const bool isRequested = isRequested_;
    isRequested_ = false;
    lastNearClip_ = inputs.nearClip;
    lastFarClip_ = inputs.farClip;
    if (!isRequested || !outputTexture_ || !passHeap_) return;

    Target target;
    if (!FindTarget(inputs, target) || target.width == 0 || target.height == 0)
    {
        status_ = Status::Unavailable;
        return;
    }

    PIXScopedEvent(commandList, PIXColors::Compute, "Buffer Viewer");

    const float scale = (std::min)(static_cast<float>(kOutputSize) / target.width, static_cast<float>(kOutputSize) / target.height);
    outputWidth_ = std::clamp(static_cast<uint32_t>(target.width * scale), 1u, kOutputSize);
    outputHeight_ = std::clamp(static_cast<uint32_t>(target.height * scale), 1u, kOutputSize);
    sourceWidth_ = target.width;
    sourceHeight_ = target.height;

    ID3D12Device* device = engine_->GetGraphicsDevice()->GetDevice();
    SRVManager* srvManager = engine_->GetSRVManager();
    const uint32_t handleSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    const D3D12_CPU_DESCRIPTOR_HANDLE heapStartCPU = passHeap_->GetCPUDescriptorHandleForHeapStart();
    const D3D12_GPU_DESCRIPTOR_HANDLE heapStartGPU = passHeap_->GetGPUDescriptorHandleForHeapStart();
    device->CopyDescriptorsSimple(1, heapStartCPU, srvManager->GetSRVHandleCPU_ForCopying(target.srvIndex), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    device->CopyDescriptorsSimple(1, CD3DX12_CPU_DESCRIPTOR_HANDLE(heapStartCPU, 1, handleSize),
        srvManager->GetSRVHandleCPU_ForCopying(outputUavIndex_), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

    std::array<D3D12_RESOURCE_BARRIER, 2> barriers{};
    uint32_t barrierCount = 0;
    if (target.needsTransition)
    {
        barriers[barrierCount++] = CD3DX12_RESOURCE_BARRIER::Transition(target.resource, target.stateBefore, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    }
    barriers[barrierCount++] = CD3DX12_RESOURCE_BARRIER::Transition(outputTexture_.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    commandList->ResourceBarrier(barrierCount, barriers.data());

    ID3D12DescriptorHeap* passHeaps[] = { passHeap_.Get() };
    commandList->SetDescriptorHeaps(1, passHeaps);
    commandList->SetComputeRootSignature(engine_->GetRootSignatureManager()->GetRootSignature("BufferViewerCS"));
    commandList->SetPipelineState(engine_->GetPSOManager()->GetPSO(target.psoName));

    BufferViewConstants constants{};
    constants.outputWidth = outputWidth_;
    constants.outputHeight = outputHeight_;
    constants.mode = target.mode;
    constants.sliceIndex = target.sliceIndex;
    constants.rangeMin = target.rangeMin;
    constants.rangeMax = target.rangeMax;
    constants.nearClip = inputs.nearClip;
    constants.farClip = inputs.farClip;
    commandList->SetComputeRoot32BitConstants(0, sizeof(BufferViewConstants) / sizeof(uint32_t), &constants, 0);
    commandList->SetComputeRootDescriptorTable(1, heapStartGPU);
    commandList->SetComputeRootDescriptorTable(2, CD3DX12_GPU_DESCRIPTOR_HANDLE(heapStartGPU, 1, handleSize));
    commandList->Dispatch((outputWidth_ + 7) / 8, (outputHeight_ + 7) / 8, 1);

    // 読んだ元は元の状態に、出力は ImGui が読める状態に戻す
    barrierCount = 0;
    if (target.needsTransition)
    {
        barriers[barrierCount++] = CD3DX12_RESOURCE_BARRIER::Transition(target.resource, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, target.stateBefore);
    }
    barriers[barrierCount++] = CD3DX12_RESOURCE_BARRIER::Transition(outputTexture_.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    commandList->ResourceBarrier(barrierCount, barriers.data());

    // このあとの描画は共通のヒープを使う
    ID3D12DescriptorHeap* mainHeaps[] = { srvManager->GetSRVHeap() };
    commandList->SetDescriptorHeaps(1, mainHeaps);

    status_ = Status::Drawn;
}

void BufferViewer::DrawSourceSettings()
{
    switch (source_)
    {
    case Source::Depth:
        ImGui::SliderFloat("白くなる距離 (m)", &depthWhiteDistance_, 1.0f, 1000.0f, "%.0f", ImGuiSliderFlags_Logarithmic);
        ImGui::TextDisabled("near %.2f m / far %.0f m", lastNearClip_, lastFarClip_);
        ImGui::TextWrapped("深度をカメラからの距離に直して表示する。近いほど黒く、遠いほど白い");
        break;

    case Source::Normal:
        ImGui::TextWrapped("ワールド空間の法線。X を赤、Y を緑、Z を青にした (-1 ~ 1 を 0 ~ 1 に直す)。何も描いていない所は黒");
        break;

    case Source::ShadowMap:
        ImGui::SliderInt("カスケード", &shadowCascade_, 0, static_cast<int>(ShadowMap::kNumCascades) - 1);
        ImGui::DragFloatRange2("表示する深度", &shadowRangeMin_, &shadowRangeMax_, 0.001f, 0.0f, 1.0f, "%.3f", "%.3f");
        ImGui::TextWrapped("光から見た深度。黒いほど光に近い。0 番がカメラに一番近い範囲");
        break;

    case Source::Froxel:
    {
        ImGui::Combo("段階", &froxelStage_, kFroxelStageNames, IM_ARRAYSIZE(kFroxelStageNames));

        const VolumetricFogPass* fogPass = engine_->GetPostEffectManager()->GetVolumetricFogPass();
        const int maxSlice = fogPass ? static_cast<int>(fogPass->GetFroxelDepth()) - 1 : 0;
        ImGui::SliderInt("奥行き (0 が手前)", &froxelSlice_, 0, maxSlice);

        const bool isAccumulated = froxelStage_ == kAccumulatedStage;
        if (ImGui::RadioButton(isAccumulated ? "積み上げた光 (rgb)" : "散乱した光 (rgb)", !isFroxelAlphaShown_))
        {
            isFroxelAlphaShown_ = false;
        }
        ImGui::SameLine();
        if (ImGui::RadioButton(isAccumulated ? "透過率 (a)" : "減衰係数 (a)", isFroxelAlphaShown_))
        {
            isFroxelAlphaShown_ = true;
        }

        if (!isFroxelAlphaShown_)
        {
            ImGui::SliderFloat("明るさ", &froxelExposure_, 0.1f, 100.0f, "%.1f", ImGuiSliderFlags_Logarithmic);
            ImGui::TextWrapped("明るさを掛けてから x / (1 + x) で 0 ~ 1 に収める");
        }
        else if (!isAccumulated)
        {
            ImGui::SliderFloat("白くなる減衰 (1/m)", &froxelExtinctionMax_, 0.001f, 10.0f, "%.3f", ImGuiSliderFlags_Logarithmic);
        }
        else
        {
            ImGui::TextWrapped("白いほど、そこまでの霧が薄い");
        }
        ImGui::TextWrapped("フロクセルは画面を縦横に分け、奥行きを指数で分けた 3D テクスチャ。1 マスが 1 フロクセル");
        break;
    }

    case Source::InteractionMap:
        ImGui::TextWrapped("値をそのまま出す。rg は押した向き、b は今押している強さ、a は跡の強さで、a は透明度にしている。草の倒れ方と霧の押しのけに使う");
        ImGui::TextWrapped("プレイヤーを中心にした範囲を上から見た図。プレイヤーが動くと一緒に動く");
        break;
    }
}

void BufferViewer::DebugGui(bool* isOpen)
{
    if (!isOpen || !*isOpen) return;

    if (!ImGui::Begin(EditorWindowName::kBufferViewer, isOpen))
    {
        ImGui::End();
        return;
    }
    // 中身が見えているフレームだけ変換する
    isRequested_ = *isOpen && ImGuiManager::IsGuiVisible();

    // 横長の所に置いたときは、設定を左、画像を右に並べる
    const ImVec2 available = ImGui::GetContentRegionAvail();
    const float settingsWidth = ImGui::GetFontSize() * 20.0f;
    const bool isSideBySide = available.x > available.y * 1.5f && available.x > settingsWidth * 2.0f;
    if (isSideBySide)
    {
        ImGui::BeginChild("BufferViewerSettings", ImVec2(settingsWidth, 0.0f));
        DrawSettings();
        ImGui::EndChild();

        ImGui::SameLine();
        ImGui::BeginChild("BufferViewerImage", ImVec2(0.0f, 0.0f));
        DrawImage();
        ImGui::EndChild();
    }
    else
    {
        DrawSettings();
        ImGui::Separator();
        DrawImage();
    }

    ImGui::End();
}

void BufferViewer::DrawSettings()
{
    int sourceIndex = static_cast<int>(source_);
    if (ImGui::Combo("バッファ", &sourceIndex, kSourceNames, IM_ARRAYSIZE(kSourceNames)))
    {
        source_ = static_cast<Source>(sourceIndex);
        status_ = Status::Idle;
    }
    DrawSourceSettings();
}

void BufferViewer::DrawImage()
{
    if (!outputTexture_)
    {
        ImGui::TextWrapped("表示用のテクスチャを作れなかった");
    }
    else if (status_ == Status::Unavailable)
    {
        ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), "%s",
            source_ == Source::Froxel ? "ボリュームフォグが無効なので表示できない" : "このバッファは今は読めない");
    }
    else if (status_ == Status::Drawn && outputWidth_ > 0 && outputHeight_ > 0)
    {
        // 幅と高さの両方に収める
        constexpr float kMinDisplaySize = 64.0f;
        const ImVec2 available = ImGui::GetContentRegionAvail();
        const float aspect = static_cast<float>(outputHeight_) / static_cast<float>(outputWidth_);
        float displayWidth = (std::max)(available.x, kMinDisplaySize);
        float displayHeight = displayWidth * aspect;
        if (displayHeight > available.y && available.y > kMinDisplaySize)
        {
            displayHeight = available.y;
            displayWidth = displayHeight / aspect;
        }

        // 余った幅の真ん中に置く
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (std::max)((available.x - displayWidth) * 0.5f, 0.0f));

        const ImTextureID textureId = (ImTextureID)engine_->GetSRVManager()->GetSRVHandleGPU(outputSrvIndex_).ptr;
        const ImVec2 uvMax(static_cast<float>(outputWidth_) / kOutputSize, static_cast<float>(outputHeight_) / kOutputSize);
        ImGui::Image(textureId, ImVec2(displayWidth, displayHeight), ImVec2(0.0f, 0.0f), uvMax);

        // カーソルの下を拡大し、元のバッファでのピクセルの位置を出す
        if (ImGui::BeginItemTooltip())
        {
            constexpr float kZoomRegionSize = 32.0f;
            constexpr float kZoomScale = 6.0f;
            const ImVec2 imageMin = ImGui::GetItemRectMin();
            const ImVec2 mousePosition = ImGui::GetIO().MousePos;
            const float cursorX = std::clamp(mousePosition.x - imageMin.x, 0.0f, displayWidth);
            const float cursorY = std::clamp(mousePosition.y - imageMin.y, 0.0f, displayHeight);

            const uint32_t sourceX = (std::min)(static_cast<uint32_t>(cursorX / displayWidth * sourceWidth_), (std::max)(sourceWidth_, 1u) - 1);
            const uint32_t sourceY = (std::min)(static_cast<uint32_t>(cursorY / displayHeight * sourceHeight_), (std::max)(sourceHeight_, 1u) - 1);
            ImGui::Text("(%u, %u) / %u x %u", sourceX, sourceY, sourceWidth_, sourceHeight_);

            const float regionWidth = (std::min)(kZoomRegionSize, displayWidth);
            const float regionHeight = (std::min)(kZoomRegionSize, displayHeight);
            const float regionX = std::clamp(cursorX - regionWidth * 0.5f, 0.0f, displayWidth - regionWidth);
            const float regionY = std::clamp(cursorY - regionHeight * 0.5f, 0.0f, displayHeight - regionHeight);
            const ImVec2 zoomUv0(regionX / displayWidth * uvMax.x, regionY / displayHeight * uvMax.y);
            const ImVec2 zoomUv1((regionX + regionWidth) / displayWidth * uvMax.x, (regionY + regionHeight) / displayHeight * uvMax.y);
            ImGui::Image(textureId, ImVec2(regionWidth * kZoomScale, regionHeight * kZoomScale), zoomUv0, zoomUv1);
            ImGui::EndTooltip();
        }
    }
}

}
