#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <wrl/client.h>

// Include DirectX-Headers BEFORE Windows SDK headers so Agility 1.621 interfaces are used
#include <directx/d3d12.h>
#include <directx/d3dx12.h>
#include <dxgi1_6.h>
#include <D3D12MemAlloc.h>

// DirectXTK12 helpers
#include <SimpleMath.h>
#include <ResourceUploadBatch.h>
#include <DDSTextureLoader.h>
#include <WICTextureLoader.h>


inline void ThrowIfFailed(HRESULT hr)
{
	if (FAILED(hr))
	{
		// TO-DO: Better error message on why it failed.
		throw std::runtime_error("DirectX Failed !!");
	}
}

class DirectXContext
{
public:
	static constexpr uint32_t FrameCount = 2;
	void Initialize(HWND hwnd, uint32_t width, uint32_t height);
	void Shutdown();
	void Resize(uint32_t width, uint32_t height);
	void RenderClear(const float clearColor[4]);

private:
	void CreateBackBufferRTVs();
	void WaitForGPU();

	uint32_t m_width = 0;
	uint32_t m_height = 0;
	uint32_t m_frameIndex = 0;
	uint32_t m_rtvDescriptorSize = 0;

	Microsoft::WRL::ComPtr<IDXGIFactory7> m_factory;
	Microsoft::WRL::ComPtr<IDXGIAdapter4> m_adapter;
	Microsoft::WRL::ComPtr<ID3D12Device17> m_device;
	Microsoft::WRL::ComPtr<D3D12MA::Allocator> m_allocator;

	Microsoft::WRL::ComPtr<ID3D12CommandQueue> m_commandQueue;
	Microsoft::WRL::ComPtr<IDXGISwapChain4> m_swapChain;
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> m_rtvHeap;
	Microsoft::WRL::ComPtr<ID3D12Resource> m_backBuffers[FrameCount];

	Microsoft::WRL::ComPtr<ID3D12CommandAllocator> m_commandAllocators[FrameCount];
	Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList13> m_commandList;

	Microsoft::WRL::ComPtr<ID3D12Fence1> m_fence;
	uint64_t m_fenceValues[FrameCount] = {};
	uint64_t m_nextFenceValue = 1;
	HANDLE m_fenceEvent = nullptr;
};