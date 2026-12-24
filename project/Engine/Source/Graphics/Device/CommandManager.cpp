#include "pch.h"
#include "CommandManager.h"
#include "DevError.h"

namespace FS
{

CommandManager::~CommandManager()
{
    if (fenceEvent_)
    {
        CloseHandle(fenceEvent_);
        fenceEvent_ = nullptr;
    }
}

void CommandManager::Initialize(ID3D12Device* device)
{
    HRESULT hr;

    commandQueue_ = nullptr;
    D3D12_COMMAND_QUEUE_DESC commandQueueDesc{};
    hr = device->CreateCommandQueue(
        &commandQueueDesc,
        IID_PPV_ARGS(&commandQueue_)
    );
    DevError::FatalIfFailed(hr, "CreateCommandQueue");

    commandAllocator_ = nullptr;
    hr = device->CreateCommandAllocator(
        D3D12_COMMAND_LIST_TYPE_DIRECT,
        IID_PPV_ARGS(&commandAllocator_)
    );
    DevError::FatalIfFailed(hr, "CreateCommandAllocator");

    commandList_ = nullptr;
    hr = device->CreateCommandList(
        0,
        D3D12_COMMAND_LIST_TYPE_DIRECT,
        commandAllocator_.Get(),
        nullptr,
        IID_PPV_ARGS(&commandList_)
    );
    DevError::FatalIfFailed(hr, "CreateCommandList");

    hr = device->CreateFence(fenceValue_, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence_));
    DevError::FatalIfFailed(hr, "CreateFence");

    fenceEvent_ = CreateEvent(nullptr, FALSE, FALSE, nullptr);
    assert(fenceEvent_ != nullptr);
}

uint64_t CommandManager::Signal()
{
    fenceValue_++;
    commandQueue_->Signal(fence_.Get(), fenceValue_);
    return fenceValue_;
}

void CommandManager::WaitForFenceValue(uint64_t fenceValue)
{
    if (fence_->GetCompletedValue() < fenceValue)
    {
        fence_->SetEventOnCompletion(fenceValue, fenceEvent_);
        WaitForSingleObject(fenceEvent_, INFINITE);
    }
}

void CommandManager::WaitForGPU()
{
    WaitForFenceValue(Signal());
}

}
