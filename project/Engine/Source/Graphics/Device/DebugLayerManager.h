#pragma once

namespace FS
{

/// Debugビルドで、D3D12のデバッグレイヤーとGPUでの検証を有効にする
/// デバイスを作る前に呼ぶ
class DebugLayerManager
{
public:
    static DebugLayerManager& GetInstance()
    {
        static DebugLayerManager instance;
        return instance;
    }

    void Initialize();

private:
    DebugLayerManager();
    ~DebugLayerManager();
    DebugLayerManager(const DebugLayerManager&) = delete;
    DebugLayerManager& operator=(const DebugLayerManager&) = delete;

#ifdef _DEBUG
    ID3D12Debug1* debugController_;
#endif
};

}
