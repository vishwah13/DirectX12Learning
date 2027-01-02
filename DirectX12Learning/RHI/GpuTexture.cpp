#include "GpuTexture.h"

#include <cstdio>
#include <cstring>
#include <stdexcept>

GpuTexture GpuTexture::Builder::Build(D3D12MA::Allocator* allocator) const 
{
	if (!allocator)
		throw std::runtime_error("GpuTexture::Builder::Build: allocator is null");
	if (m_width == 0 || m_height == 0)
		throw std::runtime_error("GpuTexture::Builder::Build: width and height must be > 0");

	D3D12MA::ALLOCATION_DESC allocDesc = {};
	allocDesc.HeapType = D3D12_HEAP_TYPE_DEFAULT;

	const CD3DX12_RESOURCE_DESC1 texDesc = CD3DX12_RESOURCE_DESC1::Tex2D(
		m_format,
		m_width,
		m_height,
		1, // arraySize
		m_mipLevels,
		1, // sampleCount
		0, // sampleQuality
		m_flags);

	D3D12_CLEAR_VALUE clearValue = m_clearValue;
	if (m_hasClearValue)
		clearValue.Format = m_format;

	GpuTexture result;
	result.m_width = m_width;
	result.m_height = m_height;
	result.m_mipLevels = m_mipLevels;
	result.m_format = m_format;
	result.m_currentLayout = m_initialLayout;

	HRESULT hr = allocator->CreateResource3(
		&allocDesc,
		&texDesc,
		m_initialLayout,
		m_hasClearValue ? &clearValue : nullptr,
		0,
		nullptr,
		&result.m_allocation,
		IID_PPV_ARGS(&result.m_resource));

	if (FAILED(hr))
	{
		char msg[96] = {};
		std::snprintf(msg, sizeof(msg), "GpuTexture CreateResource3 failed: HRESULT 0x%08X", static_cast<unsigned>(hr));
		throw std::runtime_error(msg);
	}

	if (m_debugName)
		result.m_resource->SetName(m_debugName);

	return result;
}

GpuTexture GpuTexture::CreateColorTexture(D3D12MA::Allocator* allocator, uint32_t width, uint32_t height, DXGI_FORMAT format, const wchar_t* debugName)
{
	return Builder()
		.SetDimensions(width, height, 1)
		.SetFormat(format)
		.SetInitialLayout(D3D12_BARRIER_LAYOUT_COPY_DEST)
		.SetDebugName(debugName)
		.Build(allocator);
}

GpuTexture GpuTexture::CreateDepthBuffer(ID3D12Device* device, D3D12MA::Allocator* allocator, DescriptorHeap& dsvHeap, uint32_t width, uint32_t height, DXGI_FORMAT format, const wchar_t* debugName)
{
	GpuTexture tex = Builder()
		.SetDimensions(width, height, 1)
		.SetFormat(format)
		.SetResourceFlags(D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL)
		.SetInitialLayout(D3D12_BARRIER_LAYOUT_DEPTH_STENCIL_WRITE)
		.SetClearDepth(1.0f, 0)
		.SetDebugName(debugName)
		.Build(allocator);

	tex.CreateDSV(device, dsvHeap);
	return tex;
}

GpuTexture GpuTexture::CreateRenderTarget(
	ID3D12Device* device,
	D3D12MA::Allocator* allocator,
	DescriptorHeap& rtvHeap,
	DescriptorHeap* srvHeap,
	uint32_t width, uint32_t height,
	DXGI_FORMAT format,
	const float clearColor[4],
	const wchar_t* debugName)
{
	Builder b;
	b.SetDimensions(width, height, 1)
		.SetFormat(format)
		.SetResourceFlags(D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET)
		.SetInitialLayout(D3D12_BARRIER_LAYOUT_RENDER_TARGET)
		.SetDebugName(debugName);

	if (clearColor)
		b.SetClearColor(clearColor[0], clearColor[1], clearColor[2], clearColor[3]);
	else
		b.SetClearColor(0.0f, 0.0f, 0.0f, 1.0f);

	GpuTexture tex = b.Build(allocator);
	tex.CreateRTV(device, rtvHeap);
	if (srvHeap)
		tex.CreateSRV(device, *srvHeap);
	return tex;
}

void GpuTexture::CreateSRV(ID3D12Device* device, DescriptorHeap& srvHeap)
{
	if (!m_srv.IsValid())
		m_srv = srvHeap.Allocate();

	D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
	srvDesc.Format = m_format;
	srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	srvDesc.Texture2D.MipLevels = m_mipLevels;

	device->CreateShaderResourceView(m_resource.Get(), &srvDesc, m_srv.cpu);
}

void GpuTexture::CreateRTV(ID3D12Device* device, DescriptorHeap& rtvHeap)
{
	if (!m_rtv.IsValid())
		m_rtv = rtvHeap.Allocate();

	device->CreateRenderTargetView(m_resource.Get(), nullptr, m_rtv.cpu);
}

void GpuTexture::CreateDSV(ID3D12Device* device, DescriptorHeap& dsvHeap)
{
	if (!m_dsv.IsValid())
		m_dsv = dsvHeap.Allocate();

	device->CreateDepthStencilView(m_resource.Get(), nullptr, m_dsv.cpu);
}

void GpuTexture::FreeDescriptors(DescriptorHeap* srvHeap, DescriptorHeap* rtvHeap, DescriptorHeap* dsvHeap)
{
	if (srvHeap && m_srv.IsValid()) srvHeap->Free(m_srv);
	if (rtvHeap && m_rtv.IsValid()) rtvHeap->Free(m_rtv);
	if (dsvHeap && m_dsv.IsValid()) dsvHeap->Free(m_dsv);
}

GpuBuffer GpuTexture::RecordUpload(
	ID3D12Device10* device,
	D3D12MA::Allocator* allocator,
	ID3D12GraphicsCommandList7* cmdList,
	const void* pixelData,
	uint32_t bytesPerPixel)
{
	if (!m_resource || !pixelData)
		throw std::runtime_error("GpuTexture::RecordUpload: invalid texture or pixelData");

	const CD3DX12_RESOURCE_DESC1 texDesc = CD3DX12_RESOURCE_DESC1::Tex2D(
		m_format, m_width, m_height, 1, m_mipLevels);

	D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint = {};
	UINT numRows = 0;
	UINT64 rowSizeInBytes = 0;
	UINT64 uploadBufferSize = 0;
	device->GetCopyableFootprints1(
		&texDesc, 0, 1, 0,
		&footprint, &numRows, &rowSizeInBytes, &uploadBufferSize);

	GpuBuffer staging = GpuBuffer::Builder()
		.SetSize(uploadBufferSize)
		.SetHeapType(D3D12_HEAP_TYPE_UPLOAD)
		.SetDebugName(L"Texture Staging Buffer")
		.Build(allocator);

	const D3D12_RANGE noReadRange = { 0, 0 };
	uint8_t* mapped = nullptr;
	HRESULT hr = staging.GetResource()->Map(0, &noReadRange, reinterpret_cast<void**>(&mapped));
	if (FAILED(hr))
		throw std::runtime_error("GpuTexture::RecordUpload: staging Map failed");

	const uint8_t* srcBytes = static_cast<const uint8_t*>(pixelData);
	const UINT srcRowPitch = m_width * bytesPerPixel;
	for (UINT row = 0; row < numRows; ++row)
	{
		std::memcpy(
			mapped + footprint.Offset + row * footprint.Footprint.RowPitch,
			srcBytes + row * srcRowPitch,
			static_cast<size_t>(rowSizeInBytes));
	}
	staging.GetResource()->Unmap(0, nullptr);

	D3D12_TEXTURE_COPY_LOCATION dstLoc = {};
	dstLoc.pResource = m_resource.Get();
	dstLoc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
	dstLoc.SubresourceIndex = 0;

	D3D12_TEXTURE_COPY_LOCATION srcLoc = {};
	srcLoc.pResource = staging.GetResource();
	srcLoc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
	srcLoc.PlacedFootprint = footprint;

	cmdList->CopyTextureRegion(&dstLoc, 0, 0, 0, &srcLoc, nullptr);

	return staging;
}

CD3DX12_TEXTURE_BARRIER GpuTexture::MakeBarrier(
	D3D12_BARRIER_SYNC syncBefore,
	D3D12_BARRIER_SYNC syncAfter,
	D3D12_BARRIER_ACCESS accessBefore,
	D3D12_BARRIER_ACCESS accessAfter,
	D3D12_BARRIER_LAYOUT layoutAfter)
{
	CD3DX12_TEXTURE_BARRIER barrier(
		syncBefore,
		syncAfter,
		accessBefore,
		accessAfter,
		m_currentLayout,
		layoutAfter,
		m_resource.Get(),
		CD3DX12_BARRIER_SUBRESOURCE_RANGE(0xffffffff));

	m_currentLayout = layoutAfter;
	return barrier;
}

void GpuTexture::Reset()
{
	m_resource.Reset();
	m_allocation.Reset();
	m_width = 0;
	m_height = 0;
	m_mipLevels = 1;
	m_format = DXGI_FORMAT_UNKNOWN;
	m_currentLayout = D3D12_BARRIER_LAYOUT_UNDEFINED;
}