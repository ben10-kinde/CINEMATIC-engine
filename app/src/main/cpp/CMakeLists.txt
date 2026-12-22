cmake_minimum_required(VERSION 3.22.1)
project(cinematic_android LANGUAGES CXX)
add_library(cinematic_android SHARED
    native_bridge.cpp
    ../../../../platform/android/gles_renderer.cpp
    ../../../../engine/src/camera.cpp
    ../../../../engine/src/viewport_controller.cpp
    ../../../../engine/src/animation.cpp
    ../../../../engine/src/mesh.cpp
)
target_include_directories(cinematic_android PRIVATE
    ../../../../engine/include
    ../../../../platform/android
)
target_compile_features(cinematic_android PRIVATE cxx_std_20)
target_compile_options(cinematic_android PRIVATE -O2 -Wall -Wextra)
find_library(log-lib log)
find_library(gles-lib GLESv3)
target_link_libraries(cinematic_android PRIVATE ${gles-lib} ${log-lib} android)
