#pragma once
#include "D3D12Context.h"

using Microsoft::WRL::ComPtr;

void DirectXContext::Initialize(HWND hwnd, uint32_t width, uint32_t height)	{

	m_width = width;
	m_height = height;

	UINT dxgiFactoryFlags = 0;
#if defined(_DEBUG)
	ComPtr<ID3D12Debug7> debugController;
	if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debugController)))) {
		debugController->EnableDebugLayer();
		debugController->SetEnableGPUBasedValidation(TRUE);
		dxgiFactoryFlags |= DXGI_CREATE_FACTORY_DEBUG;
	}

	ComPtr<ID3D12DeviceRemovedExtendedDataSettings2> dredSettings;
	if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&dredSettings)))) {
		dredSettings->SetAutoBreadcrumbsEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);
		dredSettings->SetPageFaultEnablement(D3D12_DRED_ENABLEMENT_FORCED_ON);
	}

#endif

	ThrowIfFailed(CreateDXGIFactory2(dxgiFactoryFlags, IID_PPV_ARGS(&m_factory)));
	ThrowIfFailed(m_factory->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&m_adapter)));
	ThrowIfFailed(D3D12CreateDevice(m_adapter.Get(), D3D_FEATURE_LEVEL_12_2, IID_PPV_ARGS(&m_device)));

	char dllPath[MAX_PATH] = {};
	if (HMODULE hCore = GetModuleHandleA("D3D12Core.dll")) {
		GetModuleFileNameA(hCore, dllPath, MAX_PATH);
		std::printf("Loaded D3D12Core.dll: %s\n", dllPath);
	}

	D3D12MA::ALLOCATOR_DESC allocDesc = {};
	allocDesc.pDevice = m_device.Get();
	allocDesc.pAdapter = m_adapter.Get();
	ThrowIfFailed(D3D12MA::CreateAllocator(&allocDesc,&m_allocator));

	D3D12_COMMAND_QUEUE_DESC queueDesc = {};
	queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
	ThrowIfFailed(m_device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&m_commandQueue)));

	DXGI_SWAP_CHAIN_DESC1 scDesc = {};
	scDesc.Width = m_width;
	scDesc.Height = m_height;
	scDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	scDesc.SampleDesc.Count = 1;
	scDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	scDesc.BufferCount = FrameCount;
	scDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

	ComPtr<IDXGISwapChain1> swapChain1;
	ThrowIfFailed(m_factory->CreateSwapChainForHwnd(m_commandQueue.Get(), hwnd, &scDesc, nullptr, nullptr, &swapChain1));
	ThrowIfFailed(m_factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER));
	ThrowIfFailed(swapChain1.As(&m_swapChain));

	D3D12_DESCRIPTOR_HEAP_DESC rtvHeapDesc = {};
	rtvHeapDesc.NumDescriptors = FrameCount;
	rtvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
	ThrowIfFailed(m_device->CreateDescriptorHeap(&rtvHeapDesc,IID_PPV_ARGS(&m_rtvHeap)));
	m_rtvDescriptorSize = m_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

	CreateBackBufferRTVs();

	for (uint32_t i = 0; i < FrameCount; ++i) {
		ThrowIfFailed(m_device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&m_commandAllocators[i])));
	}
	ThrowIfFailed(m_device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, m_commandAllocators[m_frameIndex].Get(), nullptr, IID_PPV_ARGS(&m_commandList)));
	ThrowIfFailed(m_commandList->Close());

	ThrowIfFailed(m_device->CreateFence(0,D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_fence)));
	m_fenceEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
}

void DirectXContext::CreateBackBufferRTVs() {

	CD3DX12_CPU_DESCRIPTOR_HANDLE rtvHandle(m_rtvHeap->GetCPUDescriptorHandleForHeapStart());
	for (uint32_t i = 0; i < FrameCount; ++i) {
		ThrowIfFailed(m_swapChain->GetBuffer(i, IID_PPV_ARGS(&m_backBuffers[i])));
		m_device->CreateRenderTargetView(m_backBuffers[i].Get(), nullptr, rtvHandle);
		rtvHandle.Offset(1, m_rtvDescriptorSize);
	}
}


void DirectXContext::Shutdown() {
	
	if (m_commandQueue && m_fence) {
		WaitForGPU();
	}
	if (m_fenceEvent) {
		CloseHandle(m_fenceEvent);
		m_fenceEvent = nullptr;
	}
}

void DirectXContext::Resize(uint32_t width, uint32_t height) {
	
	if (width == 0 || height == 0 || (width == m_width && height == m_height)) return;
	WaitForGPU();

	for (uint32_t i = 0; i < FrameCount; ++i) {
		m_backBuffers[i].Reset();
		m_fenceValues[i] = m_fenceValues[m_frameIndex];
	}

	ThrowIfFailed(m_swapChain->ResizeBuffers(FrameCount, width, height, DXGI_FORMAT_R8G8B8A8_UNORM, 0));
	m_width = width;
	m_height = height;
	m_frameIndex = m_swapChain->GetCurrentBackBufferIndex();
	CreateBackBufferRTVs();
}

void DirectXContext::RenderClear(const float clearColor[4]) {
	
	if (m_fence->GetCompletedValue() < m_fenceValues[m_frameIndex]) {
		ThrowIfFailed(m_fence->SetEventOnCompletion(m_fenceValues[m_frameIndex], m_fenceEvent));
		WaitForSingleObject(m_fenceEvent, INFINITE);
	}

	ThrowIfFailed(m_commandAllocators[m_frameIndex]->Reset());
	ThrowIfFailed(m_commandList->Reset(m_commandAllocators[m_frameIndex].Get(), nullptr));

	// Enhanced Barrier from Present to Render target.
	D3D12_TEXTURE_BARRIER toRenderTarget = {};
	toRenderTarget.SyncBefore = D3D12_BARRIER_SYNC_NONE;
	toRenderTarget.SyncAfter = D3D12_BARRIER_SYNC_RENDER_TARGET;
	toRenderTarget.AccessBefore = D3D12_BARRIER_ACCESS_NO_ACCESS;
	toRenderTarget.AccessAfter = D3D12_BARRIER_ACCESS_RENDER_TARGET;
	toRenderTarget.LayoutBefore = D3D12_BARRIER_LAYOUT_PRESENT;
	toRenderTarget.LayoutAfter = D3D12_BARRIER_LAYOUT_RENDER_TARGET;
	toRenderTarget.pResource = m_backBuffers[m_frameIndex].Get();
	toRenderTarget.Subresources = CD3DX12_BARRIER_SUBRESOURCE_RANGE(0xffffffff);

	D3D12_BARRIER_GROUP barrierGroup = {};
	barrierGroup.Type = D3D12_BARRIER_TYPE_TEXTURE;
	barrierGroup.NumBarriers = 1;
	barrierGroup.pTextureBarriers = &toRenderTarget;
	m_commandList->Barrier(1, &barrierGroup);

	CD3DX12_CPU_DESCRIPTOR_HANDLE rtvHandle(
		m_rtvHeap->GetCPUDescriptorHandleForHeapStart(), m_frameIndex, m_rtvDescriptorSize);
	m_commandList->ClearRenderTargetView(rtvHandle, clearColor, 0, nullptr);

	// Enhanced Barrier from Render target to Present.
	D3D12_TEXTURE_BARRIER toPresent = {};
	toPresent.SyncBefore = D3D12_BARRIER_SYNC_RENDER_TARGET;
	toPresent.SyncAfter = D3D12_BARRIER_SYNC_NONE;
	toPresent.AccessBefore = D3D12_BARRIER_ACCESS_RENDER_TARGET;
	toPresent.AccessAfter = D3D12_BARRIER_ACCESS_NO_ACCESS;
	toPresent.LayoutBefore = D3D12_BARRIER_LAYOUT_RENDER_TARGET;
	toPresent.LayoutAfter = D3D12_BARRIER_LAYOUT_PRESENT;
	toPresent.pResource = m_backBuffers[m_frameIndex].Get();
	toPresent.Subresources = CD3DX12_BARRIER_SUBRESOURCE_RANGE(0xffffffff);

	barrierGroup.pTextureBarriers = &toPresent;
	m_commandList->Barrier(1, &barrierGroup);

	ThrowIfFailed(m_commandList->Close());

	ID3D12CommandList* lists[] = { m_commandList.Get() };
	m_commandQueue->ExecuteCommandLists(1, lists);
	ThrowIfFailed(m_swapChain->Present(1, 0));

	// Signal timeline fence for this frame slot
	const uint64_t signalValue = m_nextFenceValue++;
	ThrowIfFailed(m_commandQueue->Signal(m_fence.Get(), signalValue));
	m_fenceValues[m_frameIndex] = signalValue;
	m_frameIndex = m_swapChain->GetCurrentBackBufferIndex();

}


void DirectXContext::WaitForGPU() {
	
	const uint64_t signalValue = m_nextFenceValue++;
	ThrowIfFailed(m_commandQueue->Signal(m_fence.Get(), signalValue));
	ThrowIfFailed(m_fence->SetEventOnCompletion(signalValue, m_fenceEvent));
	WaitForSingleObject(m_fenceEvent, INFINITE);
}
