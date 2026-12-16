#include"RHI/D3D12Context.h"
#include "Application.h"

using namespace DirectX::SimpleMath;
using Microsoft::WRL::ComPtr;

#include <cstdio>

// Required exports so d3d12.dll loads .\D3D12\D3D12Core.dll (SDK 621)
extern "C" {
    __declspec(dllexport) extern const UINT D3D12SDKVersion = 621;
    __declspec(dllexport) extern const char* D3D12SDKPath = ".\\D3D12\\";
}

int main() {
   
    Application app(GetModuleHandleW(nullptr));

    return 0;
}