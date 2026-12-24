#include "pch.h"
#include "GraphicsDevice.h"
#include "DevError.h"
#include "Logger.h"
#include "StringUtils.h"

namespace FS
{

void GraphicsDevice::Initialize()
{
    CreateFactory();
    SelectAdapter();
    CreateDevice();
    ConfigureInfoQueue();
}

void GraphicsDevice::CreateFactory()
{
    HRESULT hr = CreateDXGIFactory(IID_PPV_ARGS(&dxgiFactory_));
    DevError::FatalIfFailed(hr, "CreateDXGIFactory");
}
void GraphicsDevice::SelectAdapter()
{

    // 性能の高い順に並べてもらい、ソフトウェアではない最初のGPUを使う
    for (uint32_t i = 0; dxgiFactory_->EnumAdapterByGpuPreference(i, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&useAdapter_)) != DXGI_ERROR_NOT_FOUND; i++)
    {
        DXGI_ADAPTER_DESC3 adapterDesc{};
        HRESULT hr = useAdapter_->GetDesc3(&adapterDesc);
        DevError::FatalIfFailed(hr, "GetDesc3");
        if (!(adapterDesc.Flags & DXGI_ADAPTER_FLAG3_SOFTWARE))
        {
            LOG_INFO("使う GPU: {}、VRAM {} MB", StringUtils::ConvertString(adapterDesc.Description), adapterDesc.DedicatedVideoMemory / (1024 * 1024));
            break;
        }
        useAdapter_ = nullptr;
    }

    if (useAdapter_ == nullptr)
    {
        DevError::Fatal("DirectX 12で使えるGPUが見つからなかったので起動できない\nGPUのドライバーを新しくする");
    }
}
void GraphicsDevice::CreateDevice()
{

    D3D_FEATURE_LEVEL featureLevels[] =
    {
        D3D_FEATURE_LEVEL_12_2,D3D_FEATURE_LEVEL_12_1,D3D_FEATURE_LEVEL_12_0
    };
    const char* featureLevelStrings[] =
    {
        "12_2","12_1","12_0"
    };
    // 高い順に生成できるか試していく
    for (size_t i = 0; i < _countof(featureLevels); i++)
    {
        HRESULT hr = D3D12CreateDevice(
            useAdapter_.Get(),
            featureLevels[i],
            IID_PPV_ARGS(&device_)
        );
        if (SUCCEEDED(hr))
        {
            LOG_INFO("機能レベル: {}", featureLevelStrings[i]);
            break;
        }
    }
    // デバイスの生成がうまくいかなかったので起動できない
    assert(device_ != nullptr);
}
void GraphicsDevice::ConfigureInfoQueue()
{
#ifdef _DEBUG
    if (SUCCEEDED(device_->QueryInterface(IID_PPV_ARGS(&infoQueue_))))
    {
        // データが壊れるほどのエラーと、ふつうのエラーで止める
        infoQueue_->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_CORRUPTION, TRUE);
        infoQueue_->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_ERROR, TRUE);
        D3D12_MESSAGE_ID denyIds[] =
        {
            // Windows11で、DXGIとD3D12のデバッグレイヤーが食い違って出す誤りのエラー
            D3D12_MESSAGE_ID_RESOURCE_BARRIER_MISMATCHING_COMMAND_LIST_TYPE
        };
        // 情報のメッセージは出さない
        D3D12_MESSAGE_SEVERITY severities[] =
        {
            D3D12_MESSAGE_SEVERITY_INFO
        };
        D3D12_INFO_QUEUE_FILTER filter{};
        filter.DenyList.NumIDs = _countof(denyIds);
        filter.DenyList.pIDList = denyIds;
        filter.DenyList.NumSeverities = _countof(severities);
        filter.DenyList.pSeverityList = severities;
        infoQueue_->PushStorageFilter(&filter);

    }
#endif
}

}
