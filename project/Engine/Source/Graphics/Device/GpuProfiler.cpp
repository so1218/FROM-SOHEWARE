#include "pch.h"
#include "GpuProfiler.h"
#include <numeric>
#include <cstdio>
#include "EditorWindowName.h"
#include "EditorTable.h"

namespace FS
{

GpuProfiler::GpuProfiler() = default;
GpuProfiler::~GpuProfiler() = default;

void GpuProfiler::Initialize(ID3D12Device* device, ID3D12CommandQueue* commandQueue)
{
    // タイムスタンプを測れないキューでは、何もしないまま動かす
    if (FAILED(commandQueue->GetTimestampFrequency(&timestampFrequency_)) || timestampFrequency_ == 0)
    {
        return;
    }

    D3D12_QUERY_HEAP_DESC heapDesc{};
    heapDesc.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
    heapDesc.Count = kFrameSlotCount * kMaxScopes * 2;
    if (FAILED(device->CreateQueryHeap(&heapDesc, IID_PPV_ARGS(&queryHeap_))))
    {
        return;
    }
    queryHeap_->SetName(L"GpuProfilerQueryHeap");

    CD3DX12_HEAP_PROPERTIES readbackHeapProperties(D3D12_HEAP_TYPE_READBACK);
    CD3DX12_RESOURCE_DESC bufferDesc = CD3DX12_RESOURCE_DESC::Buffer(sizeof(uint64_t) * heapDesc.Count);
    if (FAILED(device->CreateCommittedResource(&readbackHeapProperties, D3D12_HEAP_FLAG_NONE, &bufferDesc,
        D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&readbackBuffer_))))
    {
        queryHeap_.Reset();
        return;
    }
    readbackBuffer_->SetName(L"GpuProfilerReadback");
}

uint32_t GpuProfiler::CalculateQueryIndex(uint32_t slotIndex, uint32_t scopeIndex, bool isEnd)
{
    return (slotIndex * kMaxScopes + scopeIndex) * 2 + (isEnd ? 1 : 0);
}

void GpuProfiler::BeginFrame(uint64_t completedFenceValue)
{
    if (!queryHeap_) return;

    // 古いフレームから読み、最後に読んだものが一番新しくなるようにする
    std::array<uint32_t, kFrameSlotCount> readOrder{};
    std::iota(readOrder.begin(), readOrder.end(), 0u);
    std::sort(readOrder.begin(), readOrder.end(),
        [this](uint32_t left, uint32_t right) { return slots_[left].frameNumber < slots_[right].frameNumber; });

    for (uint32_t slotIndex : readOrder)
    {
        FrameSlot& slot = slots_[slotIndex];
        if (slot.state == SlotState::Submitted && slot.fenceValue <= completedFenceValue)
        {
            if (!isPaused_)
            {
                ReadSlot(slot, slotIndex);
            }
            slot.state = SlotState::Free;
        }
        else if (slot.state == SlotState::Recording)
        {
            // 前のフレームが途中で終わり、送られなかった
            slot.state = SlotState::Free;
        }
    }

    currentSlot_ = static_cast<uint32_t>(frameNumber_ % kFrameSlotCount);
    FrameSlot& slot = slots_[currentSlot_];
    // GPUがまだ使っている枠には書けないので、このフレームは測らない
    isRecording_ = slot.state == SlotState::Free;
    if (isRecording_)
    {
        slot.scopeCount = 0;
        slot.frameNumber = frameNumber_;
        slot.state = SlotState::Recording;
    }
    currentDepth_ = 0;
    ++frameNumber_;
}

uint32_t GpuProfiler::BeginScope(ID3D12GraphicsCommandList* commandList, const char* name)
{
    if (!isRecording_) return kInvalidScope;

    FrameSlot& slot = slots_[currentSlot_];
    if (slot.scopeCount >= kMaxScopes) return kInvalidScope;

    const uint32_t scopeIndex = slot.scopeCount++;
    slot.scopes[scopeIndex] = { name, currentDepth_, false };
    ++currentDepth_;
    commandList->EndQuery(queryHeap_.Get(), D3D12_QUERY_TYPE_TIMESTAMP, CalculateQueryIndex(currentSlot_, scopeIndex, false));
    return scopeIndex;
}

void GpuProfiler::EndScope(ID3D12GraphicsCommandList* commandList, uint32_t scopeIndex)
{
    if (!isRecording_ || scopeIndex == kInvalidScope) return;

    FrameSlot& slot = slots_[currentSlot_];
    if (scopeIndex >= slot.scopeCount) return;

    slot.scopes[scopeIndex].isEnded = true;
    if (currentDepth_ > 0)
    {
        --currentDepth_;
    }
    commandList->EndQuery(queryHeap_.Get(), D3D12_QUERY_TYPE_TIMESTAMP, CalculateQueryIndex(currentSlot_, scopeIndex, true));
}

void GpuProfiler::ResolveFrame(ID3D12GraphicsCommandList* commandList)
{
    if (!isRecording_) return;

    FrameSlot& slot = slots_[currentSlot_];
    if (slot.scopeCount > 0)
    {
        const uint32_t firstQuery = CalculateQueryIndex(currentSlot_, 0, false);
        commandList->ResolveQueryData(queryHeap_.Get(), D3D12_QUERY_TYPE_TIMESTAMP, firstQuery, slot.scopeCount * 2,
            readbackBuffer_.Get(), sizeof(uint64_t) * firstQuery);
    }
    slot.state = SlotState::Resolved;
    isRecording_ = false;
}

void GpuProfiler::OnFrameSubmitted(uint64_t fenceValue)
{
    FrameSlot& slot = slots_[currentSlot_];
    if (slot.state != SlotState::Resolved) return;

    slot.fenceValue = fenceValue;
    slot.state = SlotState::Submitted;
}

void GpuProfiler::ReadSlot(const FrameSlot& slot, uint32_t slotIndex)
{
    if (slot.scopeCount == 0) return;

    const uint32_t firstQuery = CalculateQueryIndex(slotIndex, 0, false);
    const D3D12_RANGE readRange{ sizeof(uint64_t) * firstQuery, sizeof(uint64_t) * (firstQuery + slot.scopeCount * 2) };
    uint64_t* mapped = nullptr;
    if (FAILED(readbackBuffer_->Map(0, &readRange, reinterpret_cast<void**>(&mapped))))
    {
        return;
    }
    const uint64_t* timestamps = mapped + firstQuery;

    std::vector<ScopeResult> newResults;
    newResults.reserve(slot.scopeCount);
    for (uint32_t scopeIndex = 0; scopeIndex < slot.scopeCount; ++scopeIndex)
    {
        const Scope& scope = slot.scopes[scopeIndex];
        if (!scope.isEnded || !scope.name) continue;

        const uint64_t beginTime = timestamps[scopeIndex * 2];
        const uint64_t endTime = timestamps[scopeIndex * 2 + 1];
        const float milliseconds = endTime > beginTime
            ? static_cast<float>(static_cast<double>(endTime - beginTime) * 1000.0 / static_cast<double>(timestampFrequency_))
            : 0.0f;

        // 同じ名前と深さの前の値があれば、平均を引き継ぐ
        const auto previous = std::find_if(results_.begin(), results_.end(),
            [&scope](const ScopeResult& result) { return result.depth == scope.depth && result.name == scope.name; });
        const float average = previous != results_.end()
            ? previous->averageMilliseconds + (milliseconds - previous->averageMilliseconds) * kAverageBlend
            : milliseconds;

        newResults.push_back({ scope.name, scope.depth, milliseconds, average });
    }

    const D3D12_RANGE writtenRange{ 0, 0 };
    readbackBuffer_->Unmap(0, &writtenRange);

    results_ = std::move(newResults);
    if (!results_.empty() && results_.front().depth == 0)
    {
        PushFrameHistory(results_.front().lastMilliseconds);
    }
}

float GpuProfiler::GetFrameMilliseconds() const
{
    return (!results_.empty() && results_.front().depth == 0) ? results_.front().averageMilliseconds : 0.0f;
}

void GpuProfiler::PushFrameHistory(float milliseconds)
{
    frameHistory_[historyOffset_] = milliseconds;
    historyOffset_ = (historyOffset_ + 1) % kHistoryCount;
    historyCount_ = (std::min)(historyCount_ + 1, kHistoryCount);
}

void GpuProfiler::DebugGui(bool* isOpen)
{
    if (!isOpen || !*isOpen) return;

    if (!ImGui::Begin(EditorWindowName::kGpuProfiler, isOpen))
    {
        ImGui::End();
        return;
    }

    if (!queryHeap_)
    {
        ImGui::TextWrapped("この GPU ではタイムスタンプを計測できない");
        ImGui::End();
        return;
    }

    ImGui::Checkbox("一時停止", &isPaused_);

    // 一番上の範囲を1フレーム全体として扱う
    const float frameMilliseconds = (!results_.empty() && results_.front().depth == 0) ? results_.front().averageMilliseconds : 0.0f;
    ImGui::Text("GPU %.2f ms", frameMilliseconds);
    ImGui::SetItemTooltip("ImGuiの描画は含み、CPUがGPUを待つ時間は含まない");

    float maxHistory = 0.0f;
    for (uint32_t i = 0; i < historyCount_; ++i)
    {
        maxHistory = (std::max)(maxHistory, frameHistory_[i]);
    }
    // 埋まるまでは先頭から、埋まったら一番古い所から並べる
    const int plotOffset = historyCount_ < kHistoryCount ? 0 : static_cast<int>(historyOffset_);
    ImGui::PlotLines("##GpuFrameHistory", frameHistory_.data(), static_cast<int>(historyCount_), plotOffset,
        nullptr, 0.0f, (std::max)(maxHistory * 1.2f, 1.0f), ImVec2(-FLT_MIN, 60.0f));

    if (ImGui::BeginTable("GpuScopes", 3, EditorTable::kFlags))
    {
        ImGui::TableSetupColumn("処理", ImGuiTableColumnFlags_WidthStretch, 2.0f);
        ImGui::TableSetupColumn("ms", ImGuiTableColumnFlags_WidthFixed, EditorTable::NumberColumnWidth("00.00"));
        ImGui::TableSetupColumn("割合", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableHeadersRow();

        char text[16];
        for (const ScopeResult& result : results_)
        {
            ImGui::TableNextRow();

            ImGui::TableSetColumnIndex(0);
            ImGui::Indent(ImGui::GetStyle().IndentSpacing * static_cast<float>(result.depth));
            ImGui::TextUnformatted(result.name.c_str());
            ImGui::Unindent(ImGui::GetStyle().IndentSpacing * static_cast<float>(result.depth));

            ImGui::TableSetColumnIndex(1);
            std::snprintf(text, sizeof(text), "%.2f", result.averageMilliseconds);
            EditorTable::TextRight(text);

            ImGui::TableSetColumnIndex(2);
            const float ratio = frameMilliseconds > 0.0f ? std::clamp(result.averageMilliseconds / frameMilliseconds, 0.0f, 1.0f) : 0.0f;
            std::snprintf(text, sizeof(text), "%.0f%%", ratio * 100.0f);
            EditorTable::RatioCell(ratio, text, EditorTable::BarColor());
        }
        ImGui::EndTable();
    }

    ImGui::End();
}

GpuProfileScope::GpuProfileScope(GpuProfiler* profiler, ID3D12GraphicsCommandList* commandList, const char* name)
    : profiler_(profiler), commandList_(commandList)
{
    if (profiler_)
    {
        scopeIndex_ = profiler_->BeginScope(commandList_, name);
    }
}

GpuProfileScope::~GpuProfileScope()
{
    if (profiler_)
    {
        profiler_->EndScope(commandList_, scopeIndex_);
    }
}

}
