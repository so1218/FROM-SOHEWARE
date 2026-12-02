#pragma once

namespace FS
{

class CommandManager
{
public:
    ~CommandManager();

    void Initialize(ID3D12Device* device);

    // ゲッター
    ID3D12CommandQueue* GetCommandQueue() const { return commandQueue_.Get(); }
    ID3D12CommandAllocator* GetCommandAllocator() const { return commandAllocator_.Get(); }
    ID3D12GraphicsCommandList* GetCommandList() const { return commandList_.Get(); }

    // フェンスの値はここだけで数える
    uint64_t Signal();
    // GPU が指定した値まで終わるのを待つ
    void WaitForFenceValue(uint64_t fenceValue);
    // コマンドキューに積まれた全ての処理が終わるまで待つ
    void WaitForGPU();

    // 最後に積んだフェンスの値
    uint64_t GetLastSignaledFenceValue() const { return fenceValue_; }
    // GPU が終わっているフェンスの値
    uint64_t GetCompletedFenceValue() const { return fence_->GetCompletedValue(); }

private:
    Microsoft::WRL::ComPtr<ID3D12CommandQueue> commandQueue_;
    Microsoft::WRL::ComPtr<ID3D12CommandAllocator> commandAllocator_;
    Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> commandList_;

    // フェンス関連変数
    Microsoft::WRL::ComPtr<ID3D12Fence> fence_;
    HANDLE fenceEvent_ = nullptr;
    uint64_t fenceValue_ = 0;
};

}