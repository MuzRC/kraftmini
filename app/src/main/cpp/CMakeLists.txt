cmake_minimum_required(VERSION 3.22.1)
project(kraftmini LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(kraftmini SHARED
    jni/NativeEntry.cpp
    core/Engine.cpp
    render/Camera.cpp
    render/SkyRenderer.cpp
    render/MobRenderer.cpp
    render/GlRenderer.cpp
    world/BlockRegistry.cpp
    world/Chunk.cpp
    world/Lighting.cpp
    world/ChunkMesher.cpp
    world/WorldGen.cpp
    world/World.cpp
    storage/ChunkStorage.cpp
    gameplay/MobManager.cpp
    physics/Raycast.cpp
    physics/PlayerController.cpp
)

target_include_directories(kraftmini PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_options(kraftmini PRIVATE
    -O3
    -ffast-math
    -fvisibility=hidden
    -Wall
    -Wextra
)

# Penjajaran halaman 16KB untuk peranti 64-bit moden sambil kekal serasi Android 8
if(ANDROID_ABI STREQUAL "arm64-v8a")
    target_link_options(kraftmini PRIVATE "-Wl,-z,max-page-size=16384")
endif()

find_library(log-lib log)
find_library(gles2-lib GLESv2)
find_library(android-lib android)
find_library(z-lib z)

target_link_libraries(kraftmini
    ${gles2-lib}
    ${log-lib}
    ${android-lib}
    ${z-lib}
)
