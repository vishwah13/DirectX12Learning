add_executable(DirectX12Learning
  "Main.cpp"
 "Application.cpp" "Application.h" "RHI/D3D12Context.cpp" "RHI/D3D12Context.h"  "RHI/DescriptorHeap.h" "RHI/DescriptorHeap.cpp" "RHI/GpuBuffer.h" "RHI/GpuBuffer.cpp" "RHI/GpuTexture.h" "RHI/GpuTexture.cpp")

target_include_directories(DirectX12Learning PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}"
  "${PIX_DIR}/Include/WinPixEventRuntime"
)

target_link_libraries(DirectX12Learning PRIVATE
  Microsoft::DirectX-Headers
  Microsoft::DirectX-Guids
  D3D12MemoryAllocator
  DirectXTK12
  d3d12.lib
  dxgi.lib
  dxguid.lib
  dxcompiler.lib
  "${PIX_DIR}/bin/x64/WinPixEventRuntime.lib"
)

target_compile_definitions(DirectX12Learning PRIVATE
  $<$<CONFIG:Debug,RelWithDebInfo>:USE_PIX>
)

# Resolve Windows SDK version (VS 2026 sets ENV{WindowsSDKVersion} = "10.0.26100.0\")
if(DEFINED ENV{WindowsSDKVersion})
  string(REGEX REPLACE "[\\\\/]+$" "" WINSDK_VER "$ENV{WindowsSDKVersion}")
elseif(CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION)
  set(WINSDK_VER "${CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION}")
else()
  set(WINSDK_VER "10.0.26100.0")
endif()

get_filename_component(WINSDK_BIN_DIR
  "[HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows Kits\\Installed Roots;KitsRoot10]bin/${WINSDK_VER}/x64"
  REALPATH
)

add_custom_command(TARGET DirectX12Learning POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:DirectX12Learning>/D3D12"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${AGILITY_DIR}/build/native/bin/x64/D3D12Core.dll"
    "${AGILITY_DIR}/build/native/bin/x64/d3d12SDKLayers.dll"
    "$<TARGET_FILE_DIR:DirectX12Learning>/D3D12/"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${WINSDK_BIN_DIR}/dxcompiler.dll"
    "${WINSDK_BIN_DIR}/dxil.dll"
    "$<TARGET_FILE_DIR:DirectX12Learning>/"
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_CURRENT_SOURCE_DIR}/Shaders"
    "$<TARGET_FILE_DIR:DirectX12Learning>/Shaders"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${PIX_DIR}/bin/x64/WinPixEventRuntime.dll"
    "$<TARGET_FILE_DIR:DirectX12Learning>/"
)