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

class GpuBuffer
{
public:
	class Builder
	{
	public:
		Builder& SetSize(uint64_t sizeInBytes)
		{
			m_sizeInBytes = sizeInBytes;
			return *this;
		}

		Builder& SetStride(uint32_t strideInBytes)
		{
			m_strideInBytes = strideInBytes;
			return *this;
		}

		Builder& SetIndexFormat(DXGI_FORMAT format)
		{
			m_indexFormat = format;
			return *this;
		}

		Builder& SetHeapType(D3D12_HEAP_TYPE heapType)
		{
			m_heapType = heapType;
			return *this;
		}

		Builder& SetResourceFlags(D3D12_RESOURCE_FLAGS flags)
		{
			m_flags = flags;
			return *this;
		}

		Builder& SetDebugName(const wchar_t* name)
		{
			m_debugName = name;
			return *this;
		}

		GpuBuffer Build(D3D12MA::Allocator* allocator) const;

	private:
		uint64_t m_sizeInBytes = 0;
		uint32_t m_strideInBytes = 0;
		DXGI_FORMAT m_indexFormat = DXGI_FORMAT_UNKNOWN;
		D3D12_HEAP_TYPE m_heapType = D3D12_HEAP_TYPE_DEFAULT;
		D3D12_RESOURCE_FLAGS m_flags = D3D12_RESOURCE_FLAG_NONE;
		const wchar_t* m_debugName = nullptr;
	};

	GpuBuffer() = default;

	// CPU write helper (only valid for D3D12_HEAP_TYPE_UPLOAD buffers)
	void Write(const void* data, uint64_t sizeInBytes, uint64_t dstOffset = 0);

	void Reset();

	bool IsValid() const { return m_resource != nullptr; }
	ID3D12Resource* GetResource() const { return m_resource.Get(); }
	D3D12_GPU_VIRTUAL_ADDRESS GetGPUAddress() const { return m_resource ? m_resource->GetGPUVirtualAddress() : 0; }
	uint64_t GetSize() const { return m_sizeInBytes; }
	uint32_t GetStride() const { return m_strideInBytes; }
	D3D12_HEAP_TYPE GetHeapType() const { return m_heapType; }

	D3D12_VERTEX_BUFFER_VIEW VertexBufferView() const;
	D3D12_INDEX_BUFFER_VIEW IndexBufferView() const;

private:
	Microsoft::WRL::ComPtr<D3D12MA::Allocation> m_allocation;
	Microsoft::WRL::ComPtr<ID3D12Resource> m_resource;

	uint64_t m_sizeInBytes = 0;
	uint32_t m_strideInBytes = 0;
	DXGI_FORMAT m_indexFormat = DXGI_FORMAT_UNKNOWN;
	D3D12_HEAP_TYPE m_heapType = D3D12_HEAP_TYPE_DEFAULT;
};
