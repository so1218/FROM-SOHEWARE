#pragma once

namespace FS
{

/// 画面に出すバックバッファを持ち、Presentで表と裏を入れかえる
class SwapChain
{
public:
	static constexpr uint32_t kBufferCount = 2;

	void Initialize(
		HWND hwnd,
		ID3D12CommandQueue* commandQueue,
		uint32_t width,
		uint32_t height,
		Microsoft::WRL::ComPtr <IDXGIFactory7> dxgiFactory);
	void Present();

	/// VSyncを何回待ってから出すか
	/// 0なら待たない
	void SetSyncInterval(uint32_t syncInterval) { syncInterval_ = syncInterval; }

	IDXGISwapChain4* GetSwapChain() const { return dxgiSwapChain_.Get(); }
	const DXGI_SWAP_CHAIN_DESC1& GetSwapChainDesc() const { return swapChainDesc_; }

private:
	Microsoft::WRL::ComPtr <IDXGISwapChain4> dxgiSwapChain_ = nullptr;
	DXGI_SWAP_CHAIN_DESC1 swapChainDesc_{};
	uint32_t syncInterval_ = 1;
};

}