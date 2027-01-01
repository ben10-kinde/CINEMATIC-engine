cmake_minimum_required(VERSION 3.22.1)
project(cinematic_android LANGUAGES CXX)

set(CINEMATIC_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../..")

# Compile every subsystem used by the Android editor. timeline_system.cpp is
# intentionally excluded: it currently declares a second cinematic::Timeline
# class beside timeline.cpp, causing an ODR/linker collision. The Android
# bridge uses the transform timeline implemented in timeline.cpp.
add_library(cinematic_android SHARED
    native_bridge.cpp
    ${CINEMATIC_ROOT}/platform/android/gles_renderer.cpp
    ${CINEMATIC_ROOT}/engine/src/advanced_simulation.cpp
    ${CINEMATIC_ROOT}/engine/src/ai_creation.cpp
    ${CINEMATIC_ROOT}/engine/src/ai_engine.cpp
    ${CINEMATIC_ROOT}/engine/src/ai_generation.cpp
    ${CINEMATIC_ROOT}/engine/src/procedural_generation.cpp
    ${CINEMATIC_ROOT}/engine/src/animation.cpp
    ${CINEMATIC_ROOT}/engine/src/animation_scene_runtime.cpp
    ${CINEMATIC_ROOT}/engine/src/facial_rig.cpp
    ${CINEMATIC_ROOT}/engine/src/fluid_vfx.cpp
    ${CINEMATIC_ROOT}/engine/src/asset.cpp
    ${CINEMATIC_ROOT}/engine/src/asset_pipeline.cpp
    ${CINEMATIC_ROOT}/engine/src/asset_formats.cpp
    ${CINEMATIC_ROOT}/engine/src/audio_system.cpp
    ${CINEMATIC_ROOT}/engine/src/camera.cpp
    ${CINEMATIC_ROOT}/engine/src/camera_system.cpp
    ${CINEMATIC_ROOT}/engine/src/editor_action_batch.cpp
    ${CINEMATIC_ROOT}/engine/src/editor_batch.cpp
    ${CINEMATIC_ROOT}/engine/src/editor_group_transform.cpp
    ${CINEMATIC_ROOT}/engine/src/editor_history.cpp
    ${CINEMATIC_ROOT}/engine/src/editor_selection.cpp
    ${CINEMATIC_ROOT}/engine/src/editor_session.cpp
    ${CINEMATIC_ROOT}/engine/src/geometry_system.cpp
    ${CINEMATIC_ROOT}/engine/src/gpu_resources.cpp
    ${CINEMATIC_ROOT}/engine/src/graphics_foundation.cpp
    ${CINEMATIC_ROOT}/engine/src/input_system.cpp
    ${CINEMATIC_ROOT}/engine/src/material.cpp
    ${CINEMATIC_ROOT}/engine/src/mesh.cpp
    ${CINEMATIC_ROOT}/engine/src/mesh_operations.cpp
    ${CINEMATIC_ROOT}/engine/src/node_graph.cpp
    ${CINEMATIC_ROOT}/engine/src/node_graph_editor.cpp
    ${CINEMATIC_ROOT}/engine/src/node_graph_runtime.cpp
    ${CINEMATIC_ROOT}/engine/src/physics.cpp
    ${CINEMATIC_ROOT}/engine/src/project.cpp
    ${CINEMATIC_ROOT}/engine/src/project_package.cpp
    ${CINEMATIC_ROOT}/engine/src/properties_inspector.cpp
    ${CINEMATIC_ROOT}/engine/src/raycast.cpp
    ${CINEMATIC_ROOT}/engine/src/render_graph.cpp
    ${CINEMATIC_ROOT}/engine/src/render_queue.cpp
    ${CINEMATIC_ROOT}/engine/src/resource_manager.cpp
    ${CINEMATIC_ROOT}/engine/src/task_system.cpp
    ${CINEMATIC_ROOT}/engine/src/diagnostics.cpp
    ${CINEMATIC_ROOT}/engine/src/retargeting.cpp
    ${CINEMATIC_ROOT}/engine/src/obj_importer.cpp
    ${CINEMATIC_ROOT}/engine/src/scene.cpp
    ${CINEMATIC_ROOT}/engine/src/scene_editor.cpp
    ${CINEMATIC_ROOT}/engine/src/scene_editor_bridge.cpp
    ${CINEMATIC_ROOT}/engine/src/scene_hierarchy.cpp
    ${CINEMATIC_ROOT}/engine/src/scene_renderer.cpp
    ${CINEMATIC_ROOT}/engine/src/scripting_system.cpp
    ${CINEMATIC_ROOT}/engine/src/skinning.cpp
    ${CINEMATIC_ROOT}/engine/src/timeline.cpp
    ${CINEMATIC_ROOT}/engine/src/transform_constraints.cpp
    ${CINEMATIC_ROOT}/engine/src/transform_gizmo.cpp
    ${CINEMATIC_ROOT}/engine/src/ui_system.cpp
    ${CINEMATIC_ROOT}/engine/src/viewport_controller.cpp
    ${CINEMATIC_ROOT}/engine/src/workspace.cpp
    ${CINEMATIC_ROOT}/engine/src/world_fx.cpp
)

target_include_directories(cinematic_android PRIVATE
    ${CINEMATIC_ROOT}/engine/include
    ${CINEMATIC_ROOT}/platform/android
)
target_compile_features(cinematic_android PRIVATE cxx_std_20)
target_compile_options(cinematic_android PRIVATE -O2 -Wall -Wextra)

find_library(log-lib log REQUIRED)
find_library(gles-lib GLESv3 REQUIRED)
target_link_libraries(cinematic_android PRIVATE ${gles-lib} ${log-lib} android)
