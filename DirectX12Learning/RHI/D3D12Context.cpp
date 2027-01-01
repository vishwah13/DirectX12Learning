#include "D3D12Context.h"

#include <cstdio>
#include<cstring>
#include <filesystem>
#include <vector>

#include <pix3.h>

using Microsoft::WRL::ComPtr;

void DirectXContext::Initialize(HWND hwnd, uint32_t width, uint32_t height) {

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

	ComPtr<IDXGIAdapter1> adapter1;
	ComPtr<IDXGIFactory2> factory2;

	ThrowIfFailed(CreateDXGIFactory2(dxgiFactoryFlags, IID_PPV_ARGS(&factory2)));

	const D3D_FEATURE_LEVEL featureLevels[] = {
		D3D_FEATURE_LEVEL_12_2,
		D3D_FEATURE_LEVEL_12_1,
		D3D_FEATURE_LEVEL_12_0
	};

	D3D_FEATURE_LEVEL selectedFeatureLevel = D3D_FEATURE_LEVEL_12_0;

	auto tryCreateDeviceOnHardwareAdapter = [&](IDXGIAdapter1* adaptor) -> bool {
		DXGI_ADAPTER_DESC1 desc;
		adaptor->GetDesc1(&desc);

		if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) {
			return false;
		}

		for (D3D_FEATURE_LEVEL level : featureLevels) {
			if (SUCCEEDED(D3D12CreateDevice(adaptor, level, IID_PPV_ARGS(&m_device)))) {
				selectedFeatureLevel = level;
				return true;
			}
		}
		return false;
	};

	ComPtr<IDXGIFactory6> factory6;
	if (SUCCEEDED(factory2.As(&factory6))) {
		for (UINT adapterIndex = 0; SUCCEEDED(factory6->EnumAdapterByGpuPreference(adapterIndex, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter1))) ; ++adapterIndex)
		{
			if (tryCreateDeviceOnHardwareAdapter(adapter1.Get())) {
				break;
			}
			
		}
	}

	if (!m_device) {
		for (UINT adapterIndex = 0; SUCCEEDED(factory2->EnumAdapters1(adapterIndex, &adapter1)); adapterIndex++)
		{
			if (tryCreateDeviceOnHardwareAdapter(adapter1.Get())) {
				break;
			}
		}
	}

	if (!m_device) {
		throw std::runtime_error("No D3D12 hardware adapter supporting feature level 12_0 found");
	}

	// Print the selected GPU name and feature level right here:
	DXGI_ADAPTER_DESC1 selectedDesc = {};
	adapter1->GetDesc1(&selectedDesc);

	const char* featureLevelStr = "Unknown";
	switch (selectedFeatureLevel) {
	case D3D_FEATURE_LEVEL_12_2: featureLevelStr = "12_2"; break;
	case D3D_FEATURE_LEVEL_12_1: featureLevelStr = "12_1"; break;
	case D3D_FEATURE_LEVEL_12_0: featureLevelStr = "12_0"; break;
	default: break;
	}

	std::printf("Created D3D12 Device on: %ls (Feature Level: %s)\n",
		selectedDesc.Description,
		featureLevelStr);

#if defined(_DEBUG)
	// The debugger then stops on the exact API call that caused the error.
	ComPtr<ID3D12InfoQueue> infoQueue;
	if (SUCCEEDED(m_device.As(&infoQueue))) {
		infoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_CORRUPTION, TRUE);
		infoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_ERROR, TRUE);
	}
#endif // defined(_DEBUG)


	char dllPath[MAX_PATH] = {};
	if (HMODULE hCore = GetModuleHandleA("D3D12Core.dll")) {
		GetModuleFileNameA(hCore, dllPath, MAX_PATH);
		std::printf("Loaded D3D12Core.dll: %s\n", dllPath);
	}

	D3D12MA::ALLOCATOR_DESC allocDesc = {};
	allocDesc.pDevice = m_device.Get();
	allocDesc.pAdapter = adapter1.Get();
	ThrowIfFailed(D3D12MA::CreateAllocator(&allocDesc, &m_allocator));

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
	ThrowIfFailed(factory2->CreateSwapChainForHwnd(m_commandQueue.Get(), hwnd, &scDesc, nullptr, nullptr, &swapChain1));
	ThrowIfFailed(factory2->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER));
	ThrowIfFailed(swapChain1.As(&m_swapChain));

	D3D12_DESCRIPTOR_HEAP_DESC rtvHeapDesc = {};
	rtvHeapDesc.NumDescriptors = FrameCount;
	rtvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
	ThrowIfFailed(m_device->CreateDescriptorHeap(&rtvHeapDesc, IID_PPV_ARGS(&m_rtvHeap)));
	m_rtvDescriptorSize = m_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

	CreateBackBufferRTVs();

	D3D12_DESCRIPTOR_HEAP_DESC dsvHeapDesc = {};
	dsvHeapDesc.NumDescriptors = 1;
	dsvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
	ThrowIfFailed(m_device->CreateDescriptorHeap(&dsvHeapDesc, IID_PPV_ARGS(&m_dsvHeap)));

	CreateDepthBuffer();

	for (uint32_t i = 0; i < FrameCount; ++i) {
		ThrowIfFailed(m_device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&m_commandAllocators[i])));
	}
	ThrowIfFailed(m_device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, m_commandAllocators[m_frameIndex].Get(), nullptr, IID_PPV_ARGS(&m_commandList)));
	ThrowIfFailed(m_commandList->Close());

	ThrowIfFailed(m_device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_fence)));
	m_fenceEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);

	CreateRootSignature();
	CreateTrianglePipeline();
	CreateGeometryBuffers();
	CreateTexture();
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

	if (!m_device) return;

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
	CreateDepthBuffer();
}

void DirectXContext::RenderFrame(const float clearColor[4]) {
	if (m_fence->GetCompletedValue() < m_fenceValues[m_frameIndex]) {
		ThrowIfFailed(m_fence->SetEventOnCompletion(m_fenceValues[m_frameIndex], m_fenceEvent));
		WaitForSingleObject(m_fenceEvent, INFINITE);
	}
	ThrowIfFailed(m_commandAllocators[m_frameIndex]->Reset());
	ThrowIfFailed(m_commandList->Reset(m_commandAllocators[m_frameIndex].Get(), m_trianglePSO.Get()));

	// Enhanced Barrier PRESENT to RENDER_TARGET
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

	// Clear back buffer
	CD3DX12_CPU_DESCRIPTOR_HANDLE rtvHandle(
		m_rtvHeap->GetCPUDescriptorHandleForHeapStart(), m_frameIndex, m_rtvDescriptorSize);
	const D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle = m_dsvHeap->GetCPUDescriptorHandleForHeapStart();

	{
		PIXScopedEvent(m_commandList.Get(), PIX_COLOR(80, 180, 255), "Main Pass - Rotating Cube");
		m_commandList->ClearRenderTargetView(rtvHandle, clearColor, 0, nullptr);
		m_commandList->ClearDepthStencilView(dsvHandle, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);



		const D3D12_VIEWPORT viewport = {
			0.0f, 0.0f,
			static_cast<float>(m_width),
			static_cast<float>(m_height),
			0.0f, 1.0f
		};
		const D3D12_RECT scissorRect = {
			0, 0,
			static_cast<LONG>(m_width),
			static_cast<LONG>(m_height)
		};

		m_commandList->RSSetViewports(1, &viewport);
		m_commandList->RSSetScissorRects(1, &scissorRect);

		m_commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

		m_commandList->IASetVertexBuffers(0, 1, &m_vertexBufferView);
		m_commandList->IASetIndexBuffer(&m_indexBufferView);

		const float t = std::chrono::duration<float>(
			std::chrono::steady_clock::now() - m_startTime).count();
		const float aspect = static_cast<float>(m_width) / static_cast<float>(m_height);

		using DirectX::SimpleMath::Matrix;
		using DirectX::SimpleMath::Vector3;


		const Matrix world = Matrix::CreateRotationY(t) * Matrix::CreateRotationX(t * 0.6f);
		const Matrix view = Matrix::CreateLookAt(Vector3(0.0f, 1.5f, 3.0f), Vector3::Zero, Vector3::Up);
		const Matrix proj = Matrix::CreatePerspectiveFieldOfView(DirectX::XM_PIDIV4, aspect, 0.1f, 100.0f);
		ID3D12DescriptorHeap* heaps[] = { m_srvHeap.Get() };
		m_commandList->SetDescriptorHeaps(1, heaps);

		// Bind render target + pipeline + dynamic state + draw
		m_commandList->OMSetRenderTargets(1, &rtvHandle, FALSE, &dsvHandle);
		m_commandList->SetGraphicsRootSignature(m_rootSignature.Get());
		m_commandList->SetPipelineState(m_trianglePSO.Get());

		const DrawConstants constants = { world * view * proj, static_cast<uint32_t>(t / 2.0f) % 2 };
		m_commandList->SetGraphicsRoot32BitConstants(0, kDrawConstantsDwords, &constants, 0);
		//m_commandList->SetGraphicsRootDescriptorTable(1, m_srvHeap->GetGPUDescriptorHandleForHeapStart());
		m_commandList->DrawIndexedInstanced(m_indexCount, 1, 0, 0, 0);

	}

	// Enhanced Barrier RENDER_TARGET to PRESENT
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

void DirectXContext::CreateRootSignature() {

	// srv = Shader Resource View(read-only descriptor (view) that tells a shader how to read a GPU resource usually a texture).
	CD3DX12_DESCRIPTOR_RANGE1 srvRange = {};

	srvRange.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0, 0, D3D12_DESCRIPTOR_RANGE_FLAG_DATA_STATIC);

	CD3DX12_ROOT_PARAMETER1 rootParams[1] = {};
	rootParams[0].InitAsConstants(kDrawConstantsDwords, 0, 0, D3D12_SHADER_VISIBILITY_ALL);

	const CD3DX12_STATIC_SAMPLER_DESC staticSampler(
		0, // ShaderRegister (s0)
		D3D12_FILTER_MIN_MAG_MIP_LINEAR,
		D3D12_TEXTURE_ADDRESS_MODE_WRAP,
		D3D12_TEXTURE_ADDRESS_MODE_WRAP,
		D3D12_TEXTURE_ADDRESS_MODE_WRAP,
		0.0f, 16,
		D3D12_COMPARISON_FUNC_LESS_EQUAL,
		D3D12_STATIC_BORDER_COLOR_OPAQUE_WHITE,
		0.0f, D3D12_FLOAT32_MAX,
		D3D12_SHADER_VISIBILITY_PIXEL);

	const D3D12_ROOT_SIGNATURE_FLAGS flags =
		D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT |
		D3D12_ROOT_SIGNATURE_FLAG_CBV_SRV_UAV_HEAP_DIRECTLY_INDEXED |
		D3D12_ROOT_SIGNATURE_FLAG_DENY_HULL_SHADER_ROOT_ACCESS |
		D3D12_ROOT_SIGNATURE_FLAG_DENY_DOMAIN_SHADER_ROOT_ACCESS |
		D3D12_ROOT_SIGNATURE_FLAG_DENY_GEOMETRY_SHADER_ROOT_ACCESS |
		D3D12_ROOT_SIGNATURE_FLAG_DENY_AMPLIFICATION_SHADER_ROOT_ACCESS |
		D3D12_ROOT_SIGNATURE_FLAG_DENY_MESH_SHADER_ROOT_ACCESS;

	CD3DX12_VERSIONED_ROOT_SIGNATURE_DESC rsDesc;
	rsDesc.Init_1_1(_countof(rootParams), rootParams, 1, &staticSampler, flags);

	ComPtr<ID3DBlob> serializedRS;
	ComPtr<ID3DBlob> errorBlob;
	const HRESULT hr = D3D12SerializeVersionedRootSignature(&rsDesc, &serializedRS, &errorBlob);
	if (FAILED(hr))
	{
		if (errorBlob)
		{
			std::printf("RootSignature error:\n%s\n",
				static_cast<const char*>(errorBlob->GetBufferPointer()));
		}
		ThrowIfFailed(hr);
	}

	ThrowIfFailed(m_device->CreateRootSignature(
		0,
		serializedRS->GetBufferPointer(),
		serializedRS->GetBufferSize(),
		IID_PPV_ARGS(&m_rootSignature)));
}

void DirectXContext::CreateTrianglePipeline() {
	ComPtr<IDxcBlob> vsBlob = CompileShader(L"Shaders/Triangle.hlsl", L"VSMain", L"vs_6_6");
	ComPtr<IDxcBlob> psBlob = CompileShader(L"Shaders/Triangle.hlsl", L"PSMain", L"ps_6_6");

	CD3DX12_DEPTH_STENCIL_DESC depthDesc(D3D12_DEFAULT);

	D3D12_RT_FORMAT_ARRAY rtvFormats = {};
	rtvFormats.NumRenderTargets = 1;
	rtvFormats.RTFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;

	const D3D12_INPUT_ELEMENT_DESC inputElements[] = {
			{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0,
			  D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD",    0, DXGI_FORMAT_R32G32_FLOAT, 0, D3D12_APPEND_ALIGNED_ELEMENT,
			  D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
	};

	struct TrianglePiplineStateStream
	{
		CD3DX12_PIPELINE_STATE_STREAM_ROOT_SIGNATURE        pRootSignature;
		CD3DX12_PIPELINE_STATE_STREAM_INPUT_LAYOUT          InputLayout;
		CD3DX12_PIPELINE_STATE_STREAM_PRIMITIVE_TOPOLOGY    PrimitiveTopologyType;
		CD3DX12_PIPELINE_STATE_STREAM_VS                    VS;
		CD3DX12_PIPELINE_STATE_STREAM_PS                    PS;
		CD3DX12_PIPELINE_STATE_STREAM_RASTERIZER            RasterizerState;
		CD3DX12_PIPELINE_STATE_STREAM_BLEND_DESC            BlendState;
		CD3DX12_PIPELINE_STATE_STREAM_DEPTH_STENCIL         DepthStencilState;
		CD3DX12_PIPELINE_STATE_STREAM_DEPTH_STENCIL_FORMAT DSVFormat;
		CD3DX12_PIPELINE_STATE_STREAM_RENDER_TARGET_FORMATS RTVFormats;
		CD3DX12_PIPELINE_STATE_STREAM_SAMPLE_DESC           SampleDesc;
	}psoStream;

	psoStream.pRootSignature = m_rootSignature.Get();
	psoStream.InputLayout = { inputElements, _countof(inputElements) };
	psoStream.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
	psoStream.VS = D3D12_SHADER_BYTECODE{ vsBlob->GetBufferPointer(), vsBlob->GetBufferSize() };
	psoStream.PS = D3D12_SHADER_BYTECODE{ psBlob->GetBufferPointer(), psBlob->GetBufferSize() };
	psoStream.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
	psoStream.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
	psoStream.DepthStencilState = depthDesc;
	psoStream.DSVFormat = DXGI_FORMAT_D32_FLOAT;
	psoStream.RTVFormats = rtvFormats;
	psoStream.SampleDesc = DXGI_SAMPLE_DESC{ 1, 0 };

	D3D12_PIPELINE_STATE_STREAM_DESC streamDesc = {};
	streamDesc.SizeInBytes = sizeof(psoStream);
	streamDesc.pPipelineStateSubobjectStream = &psoStream;

	ThrowIfFailed(m_device->CreatePipelineState(&streamDesc, IID_PPV_ARGS(&m_trianglePSO)));
}

void DirectXContext::CreateGeometryBuffers() {

	const Vertex vertices[] = {
		// Front (+Z)
		{ { -0.5f,  0.5f,  0.5f },{ 0.0f, 0.0f } },
		{ { 0.5f,  0.5f,  0.5f },{ 1.0f, 0.0f } },
		{ { 0.5f, -0.5f,  0.5f },{ 1.0f, 1.0f } },
		{ { -0.5f, -0.5f,  0.5f },{ 0.0f, 1.0f } },
		// Back (-Z)
		{ { 0.5f,  0.5f, -0.5f },{ 0.0f, 0.0f } },
		{ { -0.5f,  0.5f, -0.5f },{ 1.0f, 0.0f } },
		{ { -0.5f, -0.5f, -0.5f },{ 1.0f, 1.0f } },
		{ { 0.5f, -0.5f, -0.5f },{ 0.0f, 1.0f } },
		// Right (+X)
		{ { 0.5f,  0.5f,  0.5f },{ 0.0f, 0.0f } },
		{ { 0.5f,  0.5f, -0.5f },{ 1.0f, 0.0f } },
		{ { 0.5f, -0.5f, -0.5f },{ 1.0f, 1.0f } },
		{ { 0.5f, -0.5f,  0.5f },{ 0.0f, 1.0f } },
		// Left (-X)
		{ { -0.5f,  0.5f, -0.5f },{ 0.0f, 0.0f } },
		{ { -0.5f,  0.5f,  0.5f },{ 1.0f, 0.0f } },
		{ { -0.5f, -0.5f,  0.5f },{ 1.0f, 1.0f } },
		{ { -0.5f, -0.5f, -0.5f },{ 0.0f, 1.0f } },
		// Top (+Y)
		{ { -0.5f,  0.5f, -0.5f },{ 0.0f, 0.0f } },
		{ { 0.5f,  0.5f, -0.5f },{ 1.0f, 0.0f } },
		{ { 0.5f,  0.5f,  0.5f },{ 1.0f, 1.0f } },
		{ { -0.5f,  0.5f,  0.5f },{ 0.0f, 1.0f } },
		// Bottom (-Y)
		{ { -0.5f, -0.5f,  0.5f },{ 0.0f, 0.0f } },
		{ { 0.5f, -0.5f,  0.5f },{ 1.0f, 0.0f } },
		{ { 0.5f, -0.5f, -0.5f },{ 1.0f, 1.0f } },
		{ { -0.5f, -0.5f, -0.5f },{ 0.0f, 1.0f } },
	};

	const uint32_t indices[] = {
		 0,  1,  2,   0,  2,  3, // Front
		 4,  5,  6,   4,  6,  7, // Back
		 8,  9, 10,   8, 10, 11, // Right
		12, 13, 14,  12, 14, 15, // Left
		16, 17, 18,  16, 18, 19, // Top
		20, 21, 22,  20, 22, 23, // Bottom
	};

	m_indexCount = static_cast<uint32_t>(_countof(indices));

	const UINT64 vbSize = sizeof(vertices);
	const UINT64 ibSize = sizeof(indices);

	D3D12MA::ALLOCATION_DESC defaultAllocDesc = {};
	defaultAllocDesc.HeapType = D3D12_HEAP_TYPE_DEFAULT;

	D3D12MA::ALLOCATION_DESC uploadAllocDesc = {};
	uploadAllocDesc.HeapType = D3D12_HEAP_TYPE_UPLOAD;

	const CD3DX12_RESOURCE_DESC1 vbDesc = CD3DX12_RESOURCE_DESC1::Buffer(vbSize);
	const CD3DX12_RESOURCE_DESC1 ibDesc = CD3DX12_RESOURCE_DESC1::Buffer(ibSize);

	ThrowIfFailed(m_allocator->CreateResource3(
		&defaultAllocDesc, &vbDesc, D3D12_BARRIER_LAYOUT_UNDEFINED,
		nullptr, 0, nullptr, &m_vertexAllocation, IID_PPV_ARGS(&m_vertexBuffer)));

	ThrowIfFailed(m_allocator->CreateResource3(
		&defaultAllocDesc, &ibDesc, D3D12_BARRIER_LAYOUT_UNDEFINED,
		nullptr, 0, nullptr, &m_indexAllocation, IID_PPV_ARGS(&m_indexBuffer)));

	// 2. Allocate temporary CPU-writable (UPLOAD) staging buffers
	ComPtr<D3D12MA::Allocation> vbUploadAlloc;
	ComPtr<ID3D12Resource> vbUploadBuffer;
	ThrowIfFailed(m_allocator->CreateResource3(
		&uploadAllocDesc, &vbDesc, D3D12_BARRIER_LAYOUT_UNDEFINED,
		nullptr, 0, nullptr, &vbUploadAlloc, IID_PPV_ARGS(&vbUploadBuffer)));

	ComPtr<D3D12MA::Allocation> ibUploadAlloc;
	ComPtr<ID3D12Resource> ibUploadBuffer;
	ThrowIfFailed(m_allocator->CreateResource3(
		&uploadAllocDesc, &ibDesc, D3D12_BARRIER_LAYOUT_UNDEFINED,
		nullptr, 0, nullptr, &ibUploadAlloc, IID_PPV_ARGS(&ibUploadBuffer)));

	const D3D12_RANGE noReadRange = { 0,0 };
	void* mapped = nullptr;

	ThrowIfFailed(vbUploadBuffer->Map(0, &noReadRange, &mapped));
	std::memcpy(mapped, vertices, static_cast<size_t>(vbSize));
	vbUploadBuffer->Unmap(0, nullptr);

	ThrowIfFailed(ibUploadBuffer->Map(0, &noReadRange, &mapped));
	std::memcpy(mapped, indices, static_cast<size_t>(ibSize));
	ibUploadBuffer->Unmap(0, nullptr);

	ThrowIfFailed(m_commandAllocators[m_frameIndex]->Reset());
	ThrowIfFailed(m_commandList->Reset(m_commandAllocators[m_frameIndex].Get(), nullptr));

	//Copying from staging buffer to GPU memory.
	m_commandList->CopyBufferRegion(m_vertexBuffer.Get(), 0, vbUploadBuffer.Get(), 0, vbSize);
	m_commandList->CopyBufferRegion(m_indexBuffer.Get(), 0, ibUploadBuffer.Get(), 0, ibSize);

	const CD3DX12_BUFFER_BARRIER bufferBarriers[] = {
		CD3DX12_BUFFER_BARRIER(
			D3D12_BARRIER_SYNC_COPY,
			D3D12_BARRIER_SYNC_VERTEX_SHADING,
			D3D12_BARRIER_ACCESS_COPY_DEST,
			D3D12_BARRIER_ACCESS_VERTEX_BUFFER,
			m_vertexBuffer.Get()),
		CD3DX12_BUFFER_BARRIER(
			D3D12_BARRIER_SYNC_COPY,
			D3D12_BARRIER_SYNC_INDEX_INPUT,
			D3D12_BARRIER_ACCESS_COPY_DEST,
			D3D12_BARRIER_ACCESS_INDEX_BUFFER,
			m_indexBuffer.Get()),
	};

	const CD3DX12_BARRIER_GROUP barrierGroup(_countof(bufferBarriers), bufferBarriers);
	m_commandList->Barrier(1, &barrierGroup);

	ThrowIfFailed(m_commandList->Close());
	ID3D12CommandList* lists[] = { m_commandList.Get() };
	m_commandQueue->ExecuteCommandLists(1, lists);

	WaitForGPU();

	m_vertexBufferView.BufferLocation = m_vertexBuffer->GetGPUVirtualAddress();
	m_vertexBufferView.SizeInBytes = static_cast<UINT>(vbSize);
	m_vertexBufferView.StrideInBytes = sizeof(Vertex);

	m_indexBufferView.BufferLocation = m_indexBuffer->GetGPUVirtualAddress();
	m_indexBufferView.SizeInBytes = static_cast<UINT>(ibSize);
	m_indexBufferView.Format = DXGI_FORMAT_R32_UINT;

}

void DirectXContext::CreateDepthBuffer() {

	m_depthBuffer.Reset();
	m_depthAllocation.Reset();

	D3D12MA::ALLOCATION_DESC allocDesc = {};
	allocDesc.HeapType = D3D12_HEAP_TYPE_DEFAULT;

	const CD3DX12_RESOURCE_DESC1 depthDesc = CD3DX12_RESOURCE_DESC1::Tex2D(
		DXGI_FORMAT_D32_FLOAT,
		m_width,
		m_height,
		1, // arraySize
		1, // mipLevels
		1, // sampleCount
		0, // sampleQuality
		D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL);

	D3D12_CLEAR_VALUE clearValue = {};
	clearValue.Format = DXGI_FORMAT_D32_FLOAT;
	clearValue.DepthStencil.Depth = 1.0f;
	clearValue.DepthStencil.Stencil = 0;

	ThrowIfFailed(m_allocator->CreateResource3(&allocDesc, &depthDesc, D3D12_BARRIER_LAYOUT_DEPTH_STENCIL_WRITE, &clearValue, 0, nullptr, &m_depthAllocation, IID_PPV_ARGS(&m_depthBuffer)));

	m_device->CreateDepthStencilView(m_depthBuffer.Get(), nullptr, m_dsvHeap->GetCPUDescriptorHandleForHeapStart());
}

void DirectXContext::CreateTexture() {
	D3D12_DESCRIPTOR_HEAP_DESC srvHeapDesc = {};
	srvHeapDesc.NumDescriptors = 2;
	srvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
	srvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
	ThrowIfFailed(m_device->CreateDescriptorHeap(&srvHeapDesc, IID_PPV_ARGS(&m_srvHeap)));

	m_srvDescriptorSize = m_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

	// Generating a procedural 256x256 RGBA8 checkerboard texture on the CPU
	constexpr UINT texWidth = 256;
	constexpr UINT texHeight = 256;
	constexpr UINT bytesPerPixel = 4;
	std::vector<uint8_t> pixels(texWidth * texHeight * bytesPerPixel);

	for (UINT y = 0; y < texHeight; ++y)
	{
		for (UINT x = 0; x < texWidth; ++x)
		{
			const bool isLight = ((x / 32) + (y / 32)) % 2 == 0;
			const size_t idx = (y * texWidth + x) * bytesPerPixel;
			pixels[idx + 0] = isLight ? 240 : 40;  // R
			pixels[idx + 1] = isLight ? 240 : 120; // G
			pixels[idx + 2] = isLight ? 245 : 220; // B
			pixels[idx + 3] = 255;                 // A
		}
	}

	std::vector<uint8_t> pixels2(texWidth * texHeight * bytesPerPixel);
	for (UINT y = 0; y < texHeight; ++y)
	{
		for (UINT x = 0; x < texWidth; ++x)
		{
			const bool isStripe = ((x + y) / 24) % 2 == 0;
			const size_t idx = (y * texWidth + x) * bytesPerPixel;
			pixels2[idx + 0] = isStripe ? 245 : 35;  // R
			pixels2[idx + 1] = isStripe ? 140 : 35;  // G
			pixels2[idx + 2] = isStripe ? 30 : 45;  // B
			pixels2[idx + 3] = 255;                  // A
		}
	}

	const CD3DX12_RESOURCE_DESC1 texDesc = CD3DX12_RESOURCE_DESC1::Tex2D(DXGI_FORMAT_R8G8B8A8_UNORM, texWidth, texHeight, 1, 1);

	D3D12MA::ALLOCATION_DESC defaultAllocaDesc = {};
	defaultAllocaDesc.HeapType = D3D12_HEAP_TYPE_DEFAULT;

	ThrowIfFailed(m_allocator->CreateResource3(&defaultAllocaDesc, &texDesc, D3D12_BARRIER_LAYOUT_COPY_DEST, nullptr, 0, nullptr, &m_textureAllocation, IID_PPV_ARGS(&m_texture)));

	ThrowIfFailed(m_allocator->CreateResource3(
		&defaultAllocaDesc, &texDesc, D3D12_BARRIER_LAYOUT_COPY_DEST,
		nullptr, 0, nullptr, &m_texture2Allocation, IID_PPV_ARGS(&m_texture2)));

	D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint = {};
	UINT numRows = 0;
	UINT64 rowSizeInBytes = 0;
	UINT64 uploadBufferSize = 0;
	m_device->GetCopyableFootprints1(
		&texDesc, 0, 1, 0,
		&footprint, &numRows, &rowSizeInBytes, &uploadBufferSize);

	D3D12MA::ALLOCATION_DESC uploadAllocDesc = {};
	uploadAllocDesc.HeapType = D3D12_HEAP_TYPE_UPLOAD;
	const CD3DX12_RESOURCE_DESC1 uploadDesc = CD3DX12_RESOURCE_DESC1::Buffer(uploadBufferSize);

	ComPtr<D3D12MA::Allocation> uploadAlloc = {};
	ComPtr<ID3D12Resource> uploadBuffer;
	ThrowIfFailed(m_allocator->CreateResource3(
		&uploadAllocDesc,
		&uploadDesc,
		D3D12_BARRIER_LAYOUT_UNDEFINED,
		nullptr, 0, nullptr,
		&uploadAlloc,
		IID_PPV_ARGS(&uploadBuffer)));

	const D3D12_RANGE noReadRange = { 0, 0 };
	uint8_t* mapped = nullptr;
	ThrowIfFailed(uploadBuffer->Map(0, &noReadRange, reinterpret_cast<void**>(&mapped)));

	const UINT srcRowPitch = texWidth * bytesPerPixel;
	for (UINT row = 0; row < numRows; ++row)
	{
		std::memcpy(
			mapped + footprint.Offset + row * footprint.Footprint.RowPitch,
			pixels.data() + row * srcRowPitch,
			static_cast<size_t>(rowSizeInBytes));
	}
	uploadBuffer->Unmap(0, nullptr);

	ComPtr<D3D12MA::Allocation> uploadAlloc2;
	ComPtr<ID3D12Resource> uploadBuffer2;
	ThrowIfFailed(m_allocator->CreateResource3(
		&uploadAllocDesc, &uploadDesc, D3D12_BARRIER_LAYOUT_UNDEFINED,
		nullptr, 0, nullptr, &uploadAlloc2, IID_PPV_ARGS(&uploadBuffer2)));

	ThrowIfFailed(uploadBuffer2->Map(0, &noReadRange, reinterpret_cast<void**>(&mapped)));
	for (UINT row = 0; row < numRows; ++row)
	{
		std::memcpy(
			mapped + footprint.Offset + row * footprint.Footprint.RowPitch,
			pixels2.data() + row * srcRowPitch,
			static_cast<size_t>(rowSizeInBytes));
	}
	uploadBuffer2->Unmap(0, nullptr);

	ThrowIfFailed(m_commandAllocators[m_frameIndex]->Reset());
	ThrowIfFailed(m_commandList->Reset(m_commandAllocators[m_frameIndex].Get(), nullptr));

	D3D12_TEXTURE_COPY_LOCATION dstLoc = {};
	dstLoc.pResource = m_texture.Get();
	dstLoc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
	dstLoc.SubresourceIndex = 0;


	D3D12_TEXTURE_COPY_LOCATION srcLoc = {};
	srcLoc.pResource = uploadBuffer.Get();
	srcLoc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
	srcLoc.PlacedFootprint = footprint;

	m_commandList->CopyTextureRegion(&dstLoc, 0, 0, 0, &srcLoc, nullptr);

	dstLoc.pResource = m_texture2.Get();
	srcLoc.pResource = uploadBuffer2.Get();
	m_commandList->CopyTextureRegion(&dstLoc, 0, 0, 0, &srcLoc, nullptr);

	const CD3DX12_TEXTURE_BARRIER toShaderResource(
		D3D12_BARRIER_SYNC_COPY,
		D3D12_BARRIER_SYNC_PIXEL_SHADING,
		D3D12_BARRIER_ACCESS_COPY_DEST,
		D3D12_BARRIER_ACCESS_SHADER_RESOURCE,
		D3D12_BARRIER_LAYOUT_COPY_DEST,
		D3D12_BARRIER_LAYOUT_SHADER_RESOURCE,
		m_texture.Get(),
		CD3DX12_BARRIER_SUBRESOURCE_RANGE(0xffffffff));

	const CD3DX12_TEXTURE_BARRIER toShaderResource2(
		D3D12_BARRIER_SYNC_COPY,
		D3D12_BARRIER_SYNC_PIXEL_SHADING,
		D3D12_BARRIER_ACCESS_COPY_DEST,
		D3D12_BARRIER_ACCESS_SHADER_RESOURCE,
		D3D12_BARRIER_LAYOUT_COPY_DEST,
		D3D12_BARRIER_LAYOUT_SHADER_RESOURCE,
		m_texture2.Get(),
		CD3DX12_BARRIER_SUBRESOURCE_RANGE(0xffffffff));

	const CD3DX12_TEXTURE_BARRIER barriers[] = { toShaderResource , toShaderResource2 };
	const CD3DX12_BARRIER_GROUP barrierGroup(_countof(barriers), barriers);
	m_commandList->Barrier(1, &barrierGroup);


	ThrowIfFailed(m_commandList->Close());
	ID3D12CommandList* lists[] = { m_commandList.Get() };
	m_commandQueue->ExecuteCommandLists(1, lists);
	WaitForGPU();

	D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
	srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	srvDesc.Texture2D.MipLevels = 1;

	m_device->CreateShaderResourceView(
		m_texture.Get(),
		&srvDesc,
		m_srvHeap->GetCPUDescriptorHandleForHeapStart());

	CD3DX12_CPU_DESCRIPTOR_HANDLE slot1Handle(
		m_srvHeap->GetCPUDescriptorHandleForHeapStart(), 1, m_srvDescriptorSize);
	m_device->CreateShaderResourceView(m_texture2.Get(), &srvDesc, slot1Handle);
}

Microsoft::WRL::ComPtr<IDxcBlob> DirectXContext::CompileShader(const std::wstring& relativePath, const wchar_t* entryPoint, const wchar_t* target) {
	wchar_t exePath[MAX_PATH] = {};
	GetModuleFileNameW(nullptr, exePath, MAX_PATH);
	const std::filesystem::path shaderPath = std::filesystem::path(exePath).parent_path() / relativePath;

	ComPtr<IDxcUtils> utils;
	ComPtr<IDxcCompiler3> compiler;
	ThrowIfFailed(DxcCreateInstance(CLSID_DxcUtils, IID_PPV_ARGS(&utils)));
	ThrowIfFailed(DxcCreateInstance(CLSID_DxcCompiler, IID_PPV_ARGS(&compiler)));

	ComPtr<IDxcIncludeHandler> includeHandler;
	ThrowIfFailed(utils->CreateDefaultIncludeHandler(&includeHandler));

	ComPtr<IDxcBlobEncoding> sourceBlob;
	ThrowIfFailed(utils->LoadFile(shaderPath.c_str(), nullptr, &sourceBlob));

	BOOL encodingKnown = FALSE;
	UINT32 codePage = DXC_CP_ACP;
	ThrowIfFailed(sourceBlob->GetEncoding(&encodingKnown, &codePage));

	DxcBuffer sourceBuffer = {};
	sourceBuffer.Ptr = sourceBlob->GetBufferPointer();
	sourceBuffer.Size = sourceBlob->GetBufferSize();
	sourceBuffer.Encoding = encodingKnown ? codePage : DXC_CP_UTF8;

	std::vector<const wchar_t*> args = {
	L"-E", entryPoint,
	L"-T", target,
	};
#if defined(_DEBUG)
	args.push_back(L"-Zi");
	args.push_back(L"-Qembed_debug");
	args.push_back(L"-Od");
#else
	args.push_back(L"-O3");
#endif

	ComPtr<IDxcResult> result;
	ThrowIfFailed(compiler->Compile(
		&sourceBuffer,
		args.data(),
		static_cast<UINT32>(args.size()),
		includeHandler.Get(),
		IID_PPV_ARGS(&result)));

	ComPtr<IDxcBlobUtf8> errors;
	result->GetOutput(DXC_OUT_ERRORS, IID_PPV_ARGS(&errors), nullptr);
	if (errors && errors->GetStringLength() > 0) {
		std::printf("DXC output (%ls):\n%s\n", entryPoint, errors->GetStringPointer());
	}

	HRESULT status = S_OK;
	ThrowIfFailed(result->GetStatus(&status));
	ThrowIfFailed(status);

	ComPtr<IDxcBlob> shaderObject;
	ThrowIfFailed(result->GetOutput(DXC_OUT_OBJECT, IID_PPV_ARGS(&shaderObject), nullptr));
	return shaderObject;
}
