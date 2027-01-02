#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <wrl/client.h>
#include <directx/d3d12.h>

#include <cstdint>
#include <vector>

struct DescriptorHandle
{
	D3D12_CPU_DESCRIPTOR_HANDLE cpu = {};
	D3D12_GPU_DESCRIPTOR_HANDLE gpu = {};
	uint32_t index = UINT32_MAX; // Slot number inside the Descriptor heap, in HLSL needed for ResourceDescriptorHeap[index].

	bool IsValid() const { return index != UINT32_MAX; }
	bool IsShaderVisible() const { return gpu.ptr != 0; }
};

class DescriptorHeap
{
public:
	class Builder
	{
	public:
		Builder& SetType(D3D12_DESCRIPTOR_HEAP_TYPE type)
		{
			m_type = type;
			return *this;
		}
		
		Builder& SetCapacity(uint32_t capacity)
		{
			m_capacity = capacity;
			return *this;
		}

		Builder& SetShaderVisible(bool shaderVisible)
		{
			m_shaderVisible = shaderVisible;
			return *this;
		}

		Builder& SetDebugName(const wchar_t* name)
		{
			m_debugName = name;
			return *this;
		}

		DescriptorHeap Build(ID3D12Device* device) const;

	private:
		D3D12_DESCRIPTOR_HEAP_TYPE m_type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
		uint32_t m_capacity = 0;
		bool m_shaderVisible = false;
		const wchar_t* m_debugName = nullptr;
	};


	DescriptorHeap() = default;

	DescriptorHandle Allocate();
	void Free(DescriptorHandle& handle);

	ID3D12DescriptorHeap* GetHeap() const { return m_heap.Get(); }
	D3D12_DESCRIPTOR_HEAP_TYPE GetType() const { return m_type; }
	uint32_t GetCapacity() const { return m_capacity; }
	uint32_t GetAllocatedCount() const { return m_nextIndex - static_cast<uint32_t>(m_freeList.size()); }
	bool IsShaderVisible() const { return m_shaderVisible; }

private:
	Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> m_heap;
	D3D12_DESCRIPTOR_HEAP_TYPE m_type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
	D3D12_CPU_DESCRIPTOR_HANDLE m_cpuStart = {};
	D3D12_GPU_DESCRIPTOR_HANDLE m_gpuStart = {};
	uint32_t m_descriptorSize = 0;
	uint32_t m_capacity = 0;
	uint32_t m_nextIndex = 0;
	bool m_shaderVisible = false;
	std::vector<uint32_t> m_freeList;
};