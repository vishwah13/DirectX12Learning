#include "GpuBuffer.h"

#include <cstdio>
#include <cstring>
#include <stdexcept>

GpuBuffer GpuBuffer::Builder::Build(D3D12MA::Allocator* allocator) const
{
	if (!allocator)
		throw std::runtime_error("GpuBuffer::Builder::Build: allocator is null");
	if (m_sizeInBytes == 0)
		throw std::runtime_error("GpuBuffer::Builder::Build: size must be > 0");

	D3D12MA::ALLOCATION_DESC allocDesc = {};
	allocDesc.HeapType = m_heapType;

	const CD3DX12_RESOURCE_DESC1 bufferDesc = CD3DX12_RESOURCE_DESC1::Buffer(m_sizeInBytes, m_flags);

	GpuBuffer result;
	result.m_sizeInBytes = m_sizeInBytes;
	result.m_strideInBytes = m_strideInBytes;
	result.m_indexFormat = m_indexFormat;
	result.m_heapType = m_heapType;

	HRESULT hr = allocator->CreateResource3(
		&allocDesc,
		&bufferDesc,
		D3D12_BARRIER_LAYOUT_UNDEFINED,
		nullptr,
		0,
		nullptr,
		&result.m_allocation,
		IID_PPV_ARGS(&result.m_resource));

	if (FAILED(hr))
	{
		char msg[96] = {};
		std::snprintf(msg, sizeof(msg), "GpuBuffer CreateResource3 failed: HRESULT 0x%08X", static_cast<unsigned>(hr));
		throw std::runtime_error(msg);
	}

	if (m_debugName)
		result.m_resource->SetName(m_debugName);

	return result;
}

void GpuBuffer::Write(const void* data, uint64_t sizeInBytes, uint64_t dstOffset)
{
	if (!m_resource)
		throw std::runtime_error("GpuBuffer::Write: buffer is not initialized");
	if (m_heapType != D3D12_HEAP_TYPE_UPLOAD)
		throw std::runtime_error("GpuBuffer::Write: only UPLOAD heap buffers can be written from CPU");
	if (dstOffset + sizeInBytes > m_sizeInBytes)
		throw std::runtime_error("GpuBuffer::Write: write exceeds buffer size");

	const D3D12_RANGE noReadRange = { 0, 0 };
	uint8_t* mapped = nullptr;
	HRESULT hr = m_resource->Map(0, &noReadRange, reinterpret_cast<void**>(&mapped));
	if (FAILED(hr))
		throw std::runtime_error("GpuBuffer::Write: Map failed");

	std::memcpy(mapped + dstOffset, data, static_cast<size_t>(sizeInBytes));
	m_resource->Unmap(0, nullptr);
}

void GpuBuffer::Reset()
{
	m_resource.Reset();
	m_allocation.Reset();
	m_sizeInBytes = 0;
	m_strideInBytes = 0;
	m_indexFormat = DXGI_FORMAT_UNKNOWN;
}

D3D12_VERTEX_BUFFER_VIEW GpuBuffer::VertexBufferView() const
{
	D3D12_VERTEX_BUFFER_VIEW view = {};
	view.BufferLocation = GetGPUAddress();
	view.SizeInBytes = static_cast<UINT>(m_sizeInBytes);
	view.StrideInBytes = m_strideInBytes;
	return view;
}

D3D12_INDEX_BUFFER_VIEW GpuBuffer::IndexBufferView() const
{
	D3D12_INDEX_BUFFER_VIEW view = {};
	view.BufferLocation = GetGPUAddress();
	view.SizeInBytes = static_cast<UINT>(m_sizeInBytes);
	view.Format = m_indexFormat;
	return view;
}
