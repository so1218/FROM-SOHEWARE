#include "pch.h"
#include "RenderStatistics.h"
#include "EditorTable.h"
#include <numeric>
#include <cstdio>

namespace FS
{

namespace
{
constexpr const char* kCategoryNames[] = { "モデル", "木", "草", "植物" };

// 桁が多いので3桁ごとに区切る
std::string FormatCount(uint64_t count)
{
    std::string digits = std::to_string(count);
    for (int insertPosition = static_cast<int>(digits.size()) - 3; insertPosition > 0; insertPosition -= 3)
    {
        digits.insert(static_cast<size_t>(insertPosition), ",");
    }
    return digits;
}
}

void RenderStatistics::Counts::Add(Category category, CountKind kind, uint64_t count)
{
    const uint32_t categoryIndex = static_cast<uint32_t>(category);
    const uint32_t kindIndex = static_cast<uint32_t>(kind);
    values[categoryIndex][kindIndex] += count;
    hasValue[categoryIndex][kindIndex] = true;
}

RenderStatistics::RenderStatistics() = default;
RenderStatistics::~RenderStatistics() = default;

void RenderStatistics::Initialize(ID3D12Device* device)
{
    D3D12_QUERY_HEAP_DESC heapDesc{};
    heapDesc.Type = D3D12_QUERY_HEAP_TYPE_PIPELINE_STATISTICS;
    heapDesc.Count = kFrameSlotCount;
    if (FAILED(device->CreateQueryHeap(&heapDesc, IID_PPV_ARGS(&pipelineQueryHeap_))))
    {
        pipelineQueryHeap_.Reset();
    }
    else
    {
        pipelineQueryHeap_->SetName(L"RenderStatisticsQueryHeap");
    }

    const uint64_t bufferSize = CalculatePipelineStatisticsOffset(kFrameSlotCount);
    CD3DX12_HEAP_PROPERTIES readbackHeapProperties(D3D12_HEAP_TYPE_READBACK);
    CD3DX12_RESOURCE_DESC bufferDesc = CD3DX12_RESOURCE_DESC::Buffer(bufferSize);
    if (FAILED(device->CreateCommittedResource(&readbackHeapProperties, D3D12_HEAP_FLAG_NONE, &bufferDesc,
        D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&readbackBuffer_))))
    {
        readbackBuffer_.Reset();
        return;
    }
    readbackBuffer_->SetName(L"RenderStatisticsReadback");
}

uint64_t RenderStatistics::CalculateCounterOffset(uint32_t slotIndex) const
{
    return static_cast<uint64_t>(slotIndex) * kCounterBytesPerSlot;
}

uint64_t RenderStatistics::CalculatePipelineStatisticsOffset(uint32_t slotIndex) const
{
    // 数を写す所のあとに枠ごとの統計を並べ、どちらも8の倍数になる
    return CalculateCounterOffset(kFrameSlotCount) + static_cast<uint64_t>(slotIndex) * sizeof(D3D12_QUERY_DATA_PIPELINE_STATISTICS);
}

void RenderStatistics::BeginFrame(uint64_t completedFenceValue)
{
    if (!readbackBuffer_) return;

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
            ReadSlot(slot, slotIndex);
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
    // 止めている間と、GPUがまだ使っている枠しか無いときは、このフレームは数えない
    isRecording_ = isEnabled_ && slot.state == SlotState::Free;
    if (isRecording_)
    {
        slot.cpuCounts = {};
        slot.copyCount = 0;
        slot.writtenBytes = 0;
        slot.hasPipelineStatistics = false;
        slot.frameNumber = frameNumber_;
        slot.state = SlotState::Recording;
    }
    isPipelineQueryActive_ = false;
    ++frameNumber_;
}

void RenderStatistics::AddCpuCount(Category category, CountKind kind, uint64_t count)
{
    if (!isRecording_) return;
    slots_[currentSlot_].cpuCounts.Add(category, kind, count);
}

void RenderStatistics::CopyGpuCount(ID3D12GraphicsCommandList* commandList, Category category, CountKind kind,
    ID3D12Resource* source, uint64_t sourceOffset, uint32_t elementCount, uint32_t stride, uint32_t fieldOffset,
    D3D12_RESOURCE_STATES stateBefore)
{
    if (!isRecording_ || !source || elementCount == 0 || fieldOffset + sizeof(uint32_t) > stride) return;

    FrameSlot& slot = slots_[currentSlot_];
    const uint32_t byteSize = elementCount * stride;
    if (slot.copyCount >= kMaxCopiesPerSlot || slot.writtenBytes + byteSize > kCounterBytesPerSlot) return;

    const D3D12_RESOURCE_BARRIER toCopy = CD3DX12_RESOURCE_BARRIER::Transition(source, stateBefore, D3D12_RESOURCE_STATE_COPY_SOURCE);
    commandList->ResourceBarrier(1, &toCopy);
    commandList->CopyBufferRegion(readbackBuffer_.Get(), CalculateCounterOffset(currentSlot_) + slot.writtenBytes, source, sourceOffset, byteSize);
    const D3D12_RESOURCE_BARRIER toBefore = CD3DX12_RESOURCE_BARRIER::Transition(source, D3D12_RESOURCE_STATE_COPY_SOURCE, stateBefore);
    commandList->ResourceBarrier(1, &toBefore);

    slot.copies[slot.copyCount++] = { category, kind, slot.writtenBytes, elementCount, stride, fieldOffset };
    slot.writtenBytes += byteSize;
}

void RenderStatistics::BeginPipelineStatistics(ID3D12GraphicsCommandList* commandList)
{
    if (!isRecording_ || !pipelineQueryHeap_ || isPipelineQueryActive_ || slots_[currentSlot_].hasPipelineStatistics) return;

    commandList->BeginQuery(pipelineQueryHeap_.Get(), D3D12_QUERY_TYPE_PIPELINE_STATISTICS, currentSlot_);
    isPipelineQueryActive_ = true;
}

void RenderStatistics::EndPipelineStatistics(ID3D12GraphicsCommandList* commandList)
{
    if (!isPipelineQueryActive_) return;

    commandList->EndQuery(pipelineQueryHeap_.Get(), D3D12_QUERY_TYPE_PIPELINE_STATISTICS, currentSlot_);
    isPipelineQueryActive_ = false;
    slots_[currentSlot_].hasPipelineStatistics = true;
}

void RenderStatistics::ResolveFrame(ID3D12GraphicsCommandList* commandList)
{
    if (!isRecording_) return;

    // 閉じ忘れた測定は使わない
    if (isPipelineQueryActive_)
    {
        EndPipelineStatistics(commandList);
        slots_[currentSlot_].hasPipelineStatistics = false;
    }

    FrameSlot& slot = slots_[currentSlot_];
    if (slot.hasPipelineStatistics)
    {
        commandList->ResolveQueryData(pipelineQueryHeap_.Get(), D3D12_QUERY_TYPE_PIPELINE_STATISTICS, currentSlot_, 1,
            readbackBuffer_.Get(), CalculatePipelineStatisticsOffset(currentSlot_));
    }
    slot.state = SlotState::Resolved;
    isRecording_ = false;
}

void RenderStatistics::OnFrameSubmitted(uint64_t fenceValue)
{
    FrameSlot& slot = slots_[currentSlot_];
    if (slot.state != SlotState::Resolved) return;

    slot.fenceValue = fenceValue;
    slot.state = SlotState::Submitted;
}

void RenderStatistics::ReadSlot(const FrameSlot& slot, uint32_t slotIndex)
{
    Counts counts = slot.cpuCounts;

    const uint64_t counterOffset = CalculateCounterOffset(slotIndex);
    const uint64_t statisticsOffset = CalculatePipelineStatisticsOffset(slotIndex);
    const D3D12_RANGE readRange{ static_cast<SIZE_T>(counterOffset), static_cast<SIZE_T>(statisticsOffset + sizeof(D3D12_QUERY_DATA_PIPELINE_STATISTICS)) };
    uint8_t* mapped = nullptr;
    if (FAILED(readbackBuffer_->Map(0, &readRange, reinterpret_cast<void**>(&mapped))))
    {
        return;
    }

    const uint8_t* counterBytes = mapped + counterOffset;
    for (uint32_t copyIndex = 0; copyIndex < slot.copyCount; ++copyIndex)
    {
        const GpuCopy& copy = slot.copies[copyIndex];
        uint64_t total = 0;
        for (uint32_t elementIndex = 0; elementIndex < copy.elementCount; ++elementIndex)
        {
            uint32_t value = 0;
            std::memcpy(&value, counterBytes + copy.readbackOffset + elementIndex * copy.stride + copy.fieldOffset, sizeof(uint32_t));
            total += value;
        }
        counts.Add(copy.category, copy.kind, total);
    }

    if (slot.hasPipelineStatistics)
    {
        std::memcpy(&latestPipelineStatistics_, mapped + statisticsOffset, sizeof(D3D12_QUERY_DATA_PIPELINE_STATISTICS));
        hasLatestPipelineStatistics_ = true;
    }

    const D3D12_RANGE writtenRange{ 0, 0 };
    readbackBuffer_->Unmap(0, &writtenRange);

    latestCounts_ = counts;
}

void RenderStatistics::DrawGui(uint32_t screenWidth, uint32_t screenHeight) const
{
    if (!readbackBuffer_)
    {
        ImGui::TextWrapped("統計を読み取るバッファを作れなかったので、表示できない");
        return;
    }

    if (ImGui::BeginTable("CullingCounts", 4, EditorTable::kFlags))
    {
        const float countWidth = EditorTable::NumberColumnWidth("0,000,000");
        ImGui::TableSetupColumn("種類", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("候補", ImGuiTableColumnFlags_WidthFixed, countWidth);
        ImGui::TableSetupColumn("描画", ImGuiTableColumnFlags_WidthFixed, countWidth);
        ImGui::TableSetupColumn("削減", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableHeadersRow();

        const uint32_t candidateIndex = static_cast<uint32_t>(CountKind::Candidate);
        const uint32_t drawnIndex = static_cast<uint32_t>(CountKind::Drawn);
        for (uint32_t categoryIndex = 0; categoryIndex < kCategoryCount; ++categoryIndex)
        {
            const bool hasCandidate = latestCounts_.hasValue[categoryIndex][candidateIndex];
            const bool hasDrawn = latestCounts_.hasValue[categoryIndex][drawnIndex];
            const uint64_t candidateCount = latestCounts_.values[categoryIndex][candidateIndex];
            const uint64_t drawnCount = latestCounts_.values[categoryIndex][drawnIndex];

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(kCategoryNames[categoryIndex]);

            ImGui::TableSetColumnIndex(1);
            EditorTable::TextRight(hasCandidate ? FormatCount(candidateCount).c_str() : "-");

            ImGui::TableSetColumnIndex(2);
            EditorTable::TextRight(hasDrawn ? FormatCount(drawnCount).c_str() : "-");

            ImGui::TableSetColumnIndex(3);
            char removedText[16] = "-";
            float removedRatio = 0.0f;
            if (hasCandidate && hasDrawn && candidateCount > 0)
            {
                removedRatio = static_cast<float>(std::clamp(1.0 - static_cast<double>(drawnCount) / static_cast<double>(candidateCount), 0.0, 1.0));
                std::snprintf(removedText, sizeof(removedText), "%.0f%%", removedRatio * 100.0f);
            }
            EditorTable::RatioCell(removedRatio, removedText, EditorTable::BarColor());
        }
        ImGui::EndTable();
    }
    ImGui::TextUnformatted("影にだけ映るモデルは数えない");

    ImGui::SeparatorText("GPU の統計");
    ImGui::SetItemTooltip("シーンを描いた間だけを数え、影とポストエフェクトの分は含まない\n数フレーム前の値");
    if (!pipelineQueryHeap_ || !hasLatestPipelineStatistics_)
    {
        ImGui::TextUnformatted("計測中");
        return;
    }

    const D3D12_QUERY_DATA_PIPELINE_STATISTICS& statistics = latestPipelineStatistics_;
    // 1ピクセルを何回塗ったか
    const double pixelCount = static_cast<double>(screenWidth) * static_cast<double>(screenHeight);
    char overdrawText[32] = "-";
    if (pixelCount > 0.0)
    {
        std::snprintf(overdrawText, sizeof(overdrawText), "%.2f", static_cast<double>(statistics.PSInvocations) / pixelCount);
    }
    const std::pair<const char*, std::string> rows[] = {
        { "入力した三角形", FormatCount(statistics.IAPrimitives) },
        { "クリップ後の三角形", FormatCount(statistics.CPrimitives) },
        { "頂点シェーダーの実行", FormatCount(statistics.VSInvocations) },
        { "ピクセルシェーダーの実行", FormatCount(statistics.PSInvocations) },
        { "1ピクセルあたりの塗り回数", overdrawText },
    };
    if (ImGui::BeginTable("PipelineStatistics", 2, EditorTable::kFlags))
    {
        for (const auto& [label, value] : rows)
        {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(label);
            ImGui::TableSetColumnIndex(1);
            EditorTable::TextRight(value.c_str());
        }
        ImGui::EndTable();
    }
}

}
