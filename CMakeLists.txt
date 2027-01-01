cmake_minimum_required(VERSION 3.21)

if(POLICY CMP0141)
  cmake_policy(SET CMP0141 NEW)
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<IF:$<AND:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>,$<$<CONFIG:Debug,RelWithDebInfo>:EditAndContinue>,$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>>")
endif()

project("DirectX12Learning" LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<CONFIG>")

include(FetchContent)

# 1. Download Agility SDK 1.621.0 NuGet package first (headers + D3D12Core.dll)
set(AGILITY_VERSION "1.621.0")
set(AGILITY_DIR "${CMAKE_BINARY_DIR}/_deps/agility-sdk")
set(AGILITY_NUPKG "${AGILITY_DIR}/Microsoft.Direct3D.D3D12.${AGILITY_VERSION}.nupkg")

if(NOT EXISTS "${AGILITY_DIR}/build/native/bin/x64/D3D12Core.dll")
  file(MAKE_DIRECTORY "${AGILITY_DIR}")
  file(DOWNLOAD
    "https://www.nuget.org/api/v2/package/Microsoft.Direct3D.D3D12/${AGILITY_VERSION}"
    "${AGILITY_NUPKG}"
    SHOW_PROGRESS
  )
  file(ARCHIVE_EXTRACT INPUT "${AGILITY_NUPKG}" DESTINATION "${AGILITY_DIR}")
endif()

# 2. DirectX-Headers v1.621.0
FetchContent_Declare(
  DirectX-Headers
  GIT_REPOSITORY https://github.com/microsoft/DirectX-Headers.git
  GIT_TAG        v1.621.0
  GIT_SHALLOW    TRUE
)

# 3. AMD D3D12 Memory Allocator (pointed at Agility SDK 1.621.0)
FetchContent_Declare(
  D3D12MA
  GIT_REPOSITORY https://github.com/GPUOpen-LibrariesAndSDKs/D3D12MemoryAllocator.git
  GIT_TAG        v3.3.0
  GIT_SHALLOW    TRUE
)

# 4. Microsoft DirectXTK12
FetchContent_Declare(
  DirectXTK12
  GIT_REPOSITORY https://github.com/microsoft/DirectXTK12.git
  GIT_TAG        main
  GIT_SHALLOW    TRUE
)

# 5. WinPixEventRuntime NuGet package (pix3.h + WinPixEventRuntime.lib/.dll)
set(PIX_VERSION "1.0.240308001")
set(PIX_DIR "${CMAKE_BINARY_DIR}/_deps/winpixeventruntime")
set(PIX_NUPKG "${PIX_DIR}/WinPixEventRuntime.${PIX_VERSION}.nupkg")

if(NOT EXISTS "${PIX_DIR}/bin/x64/WinPixEventRuntime.dll")
  file(MAKE_DIRECTORY "${PIX_DIR}")
  file(DOWNLOAD
    "https://www.nuget.org/api/v2/package/WinPixEventRuntime/${PIX_VERSION}"
    "${PIX_NUPKG}"
    SHOW_PROGRESS
  )
  file(ARCHIVE_EXTRACT INPUT "${PIX_NUPKG}" DESTINATION "${PIX_DIR}")
endif()

set(D3D12MA_BUILD_SAMPLE OFF CACHE BOOL "" FORCE)
set(D3D12MA_AGILITY_SDK_DIRECTORY "${AGILITY_DIR}" CACHE PATH "" FORCE)

# DirectXTK12 options: disable XAudio2 if you only want math/texture helpers, and use DirectX-Headers
set(BUILD_XAUDIO_WIN10 OFF CACHE BOOL "" FORCE)
set(BUILD_TOOLS OFF CACHE BOOL "" FORCE)
set(DIRECTX_ARCH "x64" CACHE STRING "" FORCE)

FetchContent_MakeAvailable(DirectX-Headers D3D12MA DirectXTK12)

add_subdirectory("DirectX12Learning")