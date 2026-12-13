#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <wrl/client.h>

// Include DirectX-Headers BEFORE Windows SDK headers so Agility 1.621 interfaces are used
#include <directx/d3d12.h>
#include <directx/d3dx12.h>
#include <dxgi1_6.h>
#include <D3D12MemAlloc.h>

// 1. Agility SDK headers first
#include <directx/d3d12.h>
#include <directx/d3dx12.h>

// 2. DirectXTK12 helpers (SimpleMath + Texture Loaders)
#include <SimpleMath.h>
#include <ResourceUploadBatch.h>
#include <DDSTextureLoader.h>
#include <WICTextureLoader.h>

using namespace DirectX::SimpleMath;

#include <cstdio>

using Microsoft::WRL::ComPtr;

// Required exports so d3d12.dll loads .\D3D12\D3D12Core.dll (SDK 621)
extern "C" {
    __declspec(dllexport) extern const UINT D3D12SDKVersion = 621;
    __declspec(dllexport) extern const char* D3D12SDKPath = ".\\D3D12\\";
}

int main() {
    // 1. Enable Debug Layer + GPU-Based Validation
    ComPtr<ID3D12Debug6> debugController;
    if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debugController)))) {
        debugController->EnableDebugLayer();
        debugController->SetEnableGPUBasedValidation(TRUE);
    }

    // 2. Create DXGI Factory & Hardware Adapter
    ComPtr<IDXGIFactory7> factory;
    CreateDXGIFactory2(DXGI_CREATE_FACTORY_DEBUG, IID_PPV_ARGS(&factory));

    ComPtr<IDXGIAdapter4> adapter;
    factory->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter));

    // 3. Create D3D12 Device (ID3D12Device14 requires Agility SDK)
    ComPtr<ID3D12Device14> device;
    if (FAILED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_12_2, IID_PPV_ARGS(&device)))) {
        std::printf("Failed to load Agility SDK 1.621 D3D12Core.dll!\n");
        return -1;
    }

    // 4. Verify Enhanced Barriers & Shader Model 6.10 support
    D3D12_FEATURE_DATA_D3D12_OPTIONS12 options12 = {};
    device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS12, &options12, sizeof(options12));

    D3D12_FEATURE_DATA_SHADER_MODEL shaderModel = { D3D_SHADER_MODEL_6_10 };
    device->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL, &shaderModel, sizeof(shaderModel));

    std::printf("Agility SDK 1.621 Loaded!\n");
    std::printf("Enhanced Barriers Supported: %s\n", options12.EnhancedBarriersSupported ? "YES" : "NO");
    std::printf("Highest Shader Model: 0x%X\n", shaderModel.HighestShaderModel);

    // 5. Initialize D3D12MA
    D3D12MA::ALLOCATOR_DESC allocDesc = {};
    allocDesc.pDevice = device.Get();
    allocDesc.pAdapter = adapter.Get();
    ComPtr<D3D12MA::Allocator> allocator;
    D3D12MA::CreateAllocator(&allocDesc, &allocator);

    std::printf("D3D12MA Initialized!\n");
    return 0;
}