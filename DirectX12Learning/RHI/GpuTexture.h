#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <wrl/client.h>
#include <directx/d3d12.h>
#include <directx/d3dx12.h>
#include <D3D12MemAlloc.h>

#include <cstdint>

#include "DescriptorHeap.h"
#include "GpuBuffer.h"

class GpuTexture
{
public:
	class Builder
	{
	public:
		Builder& SetDimensions(uint32_t width, uint32_t height, uint16_t mipLevels = 1)
		{
			m_width = width;
			m_height = height;
			m_mipLevels = mipLevels;
			return *this;
		}

		Builder& SetFormat(DXGI_FORMAT format)
		{
			m_format = format;
			return *this;
		}

		Builder& SetInitialLayout(D3D12_BARRIER_LAYOUT layout)
		{
			m_initialLayout = layout;
			return *this;
		}

		Builder& SetResourceFlags(D3D12_RESOURCE_FLAGS flags)
		{
			m_flags = flags;
			return *this;
		}

		Builder& SetClearColor(float r, float g, float b, float a)
		{
			m_hasClearValue = true;
			m_clearValue = {};
			m_clearValue.Format = m_format;
			m_clearValue.Color[0] = r;
			m_clearValue.Color[1] = g;
			m_clearValue.Color[2] = b;
			m_clearValue.Color[3] = a;
			return *this;
		}

		Builder& SetClearDepth(float depth = 1.0f, uint8_t stencil = 0)
		{
			m_hasClearValue = true;
			m_clearValue = {};
			m_clearValue.Format = m_format;
			m_clearValue.DepthStencil.Depth = depth;
			m_clearValue.DepthStencil.Stencil = stencil;
			return *this;
		}

		Builder& SetDebugName(const wchar_t* name)
		{
			m_debugName = name;
			return *this;
		}

		GpuTexture Build(D3D12MA::Allocator* allocator) const;

	private:
		uint32_t m_width = 0;
		uint32_t m_height = 0;
		uint16_t m_mipLevels = 1;
		DXGI_FORMAT m_format = DXGI_FORMAT_R8G8B8A8_UNORM;
		D3D12_BARRIER_LAYOUT m_initialLayout = D3D12_BARRIER_LAYOUT_COMMON;
		D3D12_RESOURCE_FLAGS m_flags = D3D12_RESOURCE_FLAG_NONE;
		bool m_hasClearValue = false;
		D3D12_CLEAR_VALUE m_clearValue = {};
		const wchar_t* m_debugName = nullptr;
	};

	GpuTexture() = default;

	static GpuTexture CreateColorTexture(
		D3D12MA::Allocator* allocator,
		uint32_t width, uint32_t height,
		DXGI_FORMAT format = DXGI_FORMAT_R8G8B8A8_UNORM,
		const wchar_t* debugName = nullptr);

	static GpuTexture CreateDepthBuffer(
		ID3D12Device* device,
		D3D12MA::Allocator* allocator,
		DescriptorHeap& dsvHeap,
		uint32_t width, uint32_t height,
		DXGI_FORMAT format = DXGI_FORMAT_D32_FLOAT,
		const wchar_t* debugName = nullptr);

	static GpuTexture CreateRenderTarget(
		ID3D12Device* device,
		D3D12MA::Allocator* allocator,
		DescriptorHeap& rtvHeap,
		DescriptorHeap* srvHeap, // pass nullptr if you don't need to sample it
		uint32_t width, uint32_t height,
		DXGI_FORMAT format = DXGI_FORMAT_R8G8B8A8_UNORM,
		const float clearColor[4] = nullptr,
		const wchar_t* debugName = nullptr);

	void CreateSRV(ID3D12Device* device, DescriptorHeap& srvHeap);
	void CreateRTV(ID3D12Device* device, DescriptorHeap& rtvHeap);
	void CreateDSV(ID3D12Device* device, DescriptorHeap& dsvHeap);

	// Return allocated descriptor slots to their heaps (call before destroying/resizing)
	void FreeDescriptors(DescriptorHeap* srvHeap, DescriptorHeap* rtvHeap, DescriptorHeap* dsvHeap);

	[[nodiscard]] GpuBuffer RecordUpload(
		ID3D12Device10* device,
		D3D12MA::Allocator* allocator,
		ID3D12GraphicsCommandList7* cmdList,
		const void* pixelData,
		uint32_t bytesPerPixel);

	// Builds an Enhanced Texture Barrier from m_currentLayout -> layoutAfter and updates m_currentLayout
	CD3DX12_TEXTURE_BARRIER MakeBarrier(
		D3D12_BARRIER_SYNC syncBefore,
		D3D12_BARRIER_SYNC syncAfter,
		D3D12_BARRIER_ACCESS accessBefore,
		D3D12_BARRIER_ACCESS accessAfter,
		D3D12_BARRIER_LAYOUT layoutAfter);

	void Reset();

	bool IsValid() const { return m_resource != nullptr; }
	ID3D12Resource* GetResource() const { return m_resource.Get(); }
	uint32_t GetWidth() const { return m_width; }
	uint32_t GetHeight() const { return m_height; }
	DXGI_FORMAT GetFormat() const { return m_format; }
	D3D12_BARRIER_LAYOUT GetCurrentLayout() const { return m_currentLayout; }

	const DescriptorHandle& GetSRV() const { return m_srv; }
	const DescriptorHandle& GetRTV() const { return m_rtv; }
	const DescriptorHandle& GetDSV() const { return m_dsv; }
	uint32_t GetSRVIndex() const { return m_srv.index; }

private:
	Microsoft::WRL::ComPtr<D3D12MA::Allocation> m_allocation;
	Microsoft::WRL::ComPtr<ID3D12Resource> m_resource;

	uint32_t m_width = 0;
	uint32_t m_height = 0;
	uint16_t m_mipLevels = 1;
	DXGI_FORMAT m_format = DXGI_FORMAT_UNKNOWN;
	D3D12_BARRIER_LAYOUT m_currentLayout = D3D12_BARRIER_LAYOUT_UNDEFINED;

	DescriptorHandle m_srv;
	DescriptorHandle m_rtv;
	DescriptorHandle m_dsv;
};
