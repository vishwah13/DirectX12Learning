#include "DescriptorHeap.h"

#include <cstdio>
#include <stdexcept>

DescriptorHeap DescriptorHeap::Builder::Build(ID3D12Device* device) const
{
	if (!device)
		throw std::runtime_error("DescriptorHeap::Builder::Build: device is null");
	if (m_capacity == 0)
		throw std::runtime_error("DescriptorHeap::Builder::Build: capacity must be > 0");
	if (m_shaderVisible && !(m_type == D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV || m_type == D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER))
	{
		throw std::runtime_error("Only CBV_SRV_UAV and SAMPLER heaps can be shader-visible");
	}

	D3D12_DESCRIPTOR_HEAP_DESC desc = {};
	desc.Type = m_type;
	desc.NumDescriptors = m_capacity;
	desc.Flags = m_shaderVisible
		? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE
		: D3D12_DESCRIPTOR_HEAP_FLAG_NONE;

	DescriptorHeap result;
	result.m_type = m_type;
	result.m_capacity = m_capacity;
	result.m_shaderVisible = m_shaderVisible;

	HRESULT hr = device->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&result.m_heap));
	if (FAILED(hr))
	{
		char msg[96] = {};
		std::snprintf(msg, sizeof(msg), "CreateDescriptorHeap failed: HRESULT 0x%08X", static_cast<unsigned>(hr));
		throw std::runtime_error(msg);
	}

	if (m_debugName)
		result.m_heap->SetName(m_debugName);

	result.m_descriptorSize = device->GetDescriptorHandleIncrementSize(m_type);
	result.m_cpuStart = result.m_heap->GetCPUDescriptorHandleForHeapStart();
	if (m_shaderVisible)
		result.m_gpuStart = result.m_heap->GetGPUDescriptorHandleForHeapStart();

	return result;
}

DescriptorHandle DescriptorHeap::Allocate()
{
	uint32_t index = UINT32_MAX;

	if (!m_freeList.empty())
	{
		index = m_freeList.back();
		m_freeList.pop_back();
	}
	else
	{
		if (m_nextIndex >= m_capacity)
			throw std::runtime_error("DescriptorHeap is full!");
		index = m_nextIndex++;
	}

	DescriptorHandle handle;
	handle.index = index;
	handle.cpu.ptr = m_cpuStart.ptr + static_cast<SIZE_T>(index) * m_descriptorSize;
	if (m_shaderVisible)
		handle.gpu.ptr = m_gpuStart.ptr + static_cast<UINT64>(index) * m_descriptorSize;

	return handle;
}

void DescriptorHeap::Free(DescriptorHandle& handle)
{
	if (!handle.IsValid())
		return;

	m_freeList.push_back(handle.index);
	handle = {};
}
