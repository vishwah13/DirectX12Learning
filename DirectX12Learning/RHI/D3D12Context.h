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

#include <dxcapi.h>
#include <stdexcept>
#include <string>
#include <cstdio>
#include <chrono>


inline void ThrowIfFailed(HRESULT hr)
{
	if (FAILED(hr))
	{
		// TO-DO: Better error message right now this  msg[64] is a limitation on how char the error messsage can have.
		char msg[64] = {};
		std::snprintf(msg, sizeof(msg), "DirectX call failed: HRESULT 0x%08X", static_cast<unsigned>(hr));
		throw std::runtime_error(msg);
	}
}

struct Vertex
{
	DirectX::XMFLOAT3 Position;
	DirectX::XMFLOAT2 UV;
};

struct DrawConstants
{
	DirectX::SimpleMath::Matrix MVP;
	uint32_t textureIndex;
};

static constexpr UINT kDrawConstantsDwords = sizeof(DrawConstants) / sizeof(uint32_t);
static_assert(sizeof(DrawConstants) % sizeof(uint32_t) == 0, "Must be a multiple of 4 bytes");
static_assert(kDrawConstantsDwords <= 64, "Exceeds 64-DWORD root signature budget");

class DirectXContext
{
public:
	static constexpr uint32_t FrameCount = 2;
	void Initialize(HWND hwnd, uint32_t width, uint32_t height);
	void Shutdown();
	void Resize(uint32_t width, uint32_t height);
	void RenderFrame(const float clearColor[4]);

private:
	void CreateBackBufferRTVs();
	void WaitForGPU();

	void CreateRootSignature();
	void CreateTrianglePipeline();
	void CreateGeometryBuffers();
	void CreateDepthBuffer();
	void CreateTexture();

	Microsoft::WRL::ComPtr<IDxcBlob> CompileShader(
	const std::wstring& relativePath,
		const wchar_t* entryPoint,
		const wchar_t* target);

	uint32_t m_width = 0;
	uint32_t m_height = 0;
	uint32_t m_rtvDescriptorSize = 0;

	Microsoft::WRL::ComPtr<IDXGIFactory7> m_factory;
	Microsoft::WRL::ComPtr<IDXGIAdapter4> m_adapter;
	Microsoft::WRL::ComPtr<ID3D12Device17> m_device;
	Microsoft::WRL::ComPtr<D3D12MA::Allocator> m_allocator;

	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> m_dsvHeap;
	Microsoft::WRL::ComPtr<D3D12MA::Allocation> m_depthAllocation;
	Microsoft::WRL::ComPtr<ID3D12Resource> m_depthBuffer;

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
	uint32_t m_frameIndex = 0;

	Microsoft::WRL::ComPtr<ID3D12RootSignature> m_rootSignature;
	Microsoft::WRL::ComPtr<ID3D12PipelineState> m_trianglePSO;

	Microsoft::WRL::ComPtr<D3D12MA::Allocation> m_vertexAllocation;
	Microsoft::WRL::ComPtr<ID3D12Resource> m_vertexBuffer;
	Microsoft::WRL::ComPtr<D3D12MA::Allocation> m_indexAllocation;
	Microsoft::WRL::ComPtr<ID3D12Resource> m_indexBuffer;
	D3D12_VERTEX_BUFFER_VIEW m_vertexBufferView = {};
	D3D12_INDEX_BUFFER_VIEW m_indexBufferView = {};
	uint32_t m_indexCount = 0;

	std::chrono::steady_clock::time_point m_startTime = std::chrono::steady_clock::now();

	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> m_srvHeap;
	Microsoft::WRL::ComPtr<D3D12MA::Allocation> m_textureAllocation;
	Microsoft::WRL::ComPtr<ID3D12Resource> m_texture;

	uint32_t m_srvDescriptorSize = 0;
	Microsoft::WRL::ComPtr<D3D12MA::Allocation> m_texture2Allocation;
	Microsoft::WRL::ComPtr<ID3D12Resource> m_texture2;
};