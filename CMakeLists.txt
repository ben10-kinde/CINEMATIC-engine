cmake_minimum_required(VERSION 3.22)
project(CinematicEngine VERSION 0.13.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_library(cinematic_engine STATIC engine/src/scene.cpp engine/src/camera.cpp engine/src/viewport_controller.cpp engine/src/material.cpp engine/src/asset.cpp engine/src/animation.cpp engine/src/skinning.cpp engine/src/project.cpp
    engine/src/physics.cpp
    engine/src/timeline.cpp
    engine/src/properties_inspector.cpp)
target_sources(cinematic_engine PRIVATE engine/src/asset_formats.cpp engine/src/render_queue.cpp engine/src/scene_renderer.cpp
    engine/src/raycast.cpp
    engine/src/transform_gizmo.cpp)
target_include_directories(cinematic_engine PUBLIC engine/include)
option(CINEMATIC_ENABLE_ANDROID_RENDERER
 "Enable Android OpenGL ES renderer" OFF)

if(ANDROID AND CINEMATIC_ENABLE_ANDROID_RENDERER)
target_sources(cinematic_engine PRIVATE platform/android/gles_renderer.cpp)
 target_link_libraries(cinematic_engine PUBLIC GLESv3 android log)
endif()
option(CINEMATIC_BUILD_EXAMPLE "Build portable viewport example" ON)
if(CINEMATIC_BUILD_EXAMPLE)
 add_executable(cinematic_camera_projection_demo
    examples/camera_projection_demo.cpp
)
target_link_libraries(cinematic_camera_projection_demo PRIVATE cinematic_engine)

add_executable(cinematic_viewport_demo examples/viewport_demo.cpp)
 target_link_libraries(cinematic_viewport_demo PRIVATE cinematic_engine)
endif()
add_executable(cinematic_scene_demo examples/scene_editor_demo.cpp)
target_link_libraries(cinematic_scene_demo PRIVATE cinematic_engine)

add_executable(cinematic_animation_demo examples/animation_demo.cpp)
target_link_libraries(cinematic_animation_demo PRIVATE cinematic_engine)

add_executable(cinematic_skinning_demo examples/skinning_demo.cpp)
target_link_libraries(cinematic_skinning_demo PRIVATE cinematic_engine)

# 0.10.0 editable mesh and character construction core
target_sources(cinematic_engine PRIVATE engine/src/mesh.cpp engine/src/facial_rig.cpp)
add_executable(cinematic_mesh_demo examples/mesh_editor_demo.cpp)
target_link_libraries(cinematic_mesh_demo PRIVATE cinematic_engine)

add_executable(cinematic_facial_rig_demo examples/facial_rig_demo.cpp)
target_link_libraries(cinematic_facial_rig_demo PRIVATE cinematic_engine)

add_executable(cinematic_character_rig_demo examples/character_rig_demo.cpp)
target_link_libraries(cinematic_character_rig_demo PRIVATE cinematic_engine cinematic_advanced_simulation)

add_executable(cinematic_asset_scene_demo examples/asset_scene_demo.cpp)
target_link_libraries(cinematic_asset_scene_demo PRIVATE cinematic_engine)

add_executable(cinematic_asset_persistence_demo examples/asset_persistence_demo.cpp)
target_link_libraries(cinematic_asset_persistence_demo PRIVATE cinematic_engine)

# 0.13.2 stable asset and material identity restoration
add_executable(cinematic_identity_restore_demo
    examples/identity_restore_demo.cpp)
target_link_libraries(cinematic_identity_restore_demo
    PRIVATE cinematic_engine)


# 0.14.0 unified project persistence test
add_executable(cinematic_project_roundtrip_demo
    examples/project_roundtrip_demo.cpp)
target_link_libraries(cinematic_project_roundtrip_demo
    PRIVATE cinematic_engine)

# 0.15.0 backend-independent render submission
add_executable(cinematic_render_queue_demo
    examples/render_queue_demo.cpp)
target_link_libraries(cinematic_render_queue_demo
    PRIVATE cinematic_engine)

add_executable(cinematic_scene_render_frame_demo
    examples/scene_render_frame_demo.cpp)
target_link_libraries(cinematic_scene_render_frame_demo
    PRIVATE cinematic_engine)

# 0.17.0 normal-matrix mathematics regression
add_executable(cinematic_normal_matrix_demo
    examples/normal_matrix_demo.cpp)
target_link_libraries(cinematic_normal_matrix_demo
    PRIVATE cinematic_engine)


add_executable(cinematic_raycast_demo
    examples/raycast_demo.cpp
)
target_link_libraries(cinematic_raycast_demo PRIVATE cinematic_engine)


add_executable(cinematic_transform_gizmo_demo
    examples/transform_gizmo_demo.cpp
)
target_link_libraries(cinematic_transform_gizmo_demo PRIVATE cinematic_engine)


# Transform constraints integration
target_sources(cinematic_engine PRIVATE
    engine/src/transform_constraints.cpp
)


add_executable(cinematic_transform_constraints_demo
    examples/transform_constraints_demo.cpp
)
target_link_libraries(cinematic_transform_constraints_demo
    PRIVATE cinematic_engine
)


# Editor command history
target_sources(cinematic_engine PRIVATE
    engine/src/editor_history.cpp
)


add_executable(cinematic_editor_history_demo
    examples/editor_history_demo.cpp
)
target_link_libraries(cinematic_editor_history_demo
    PRIVATE cinematic_engine
)


# Multi-object editor selection
target_sources(cinematic_engine PRIVATE
    engine/src/editor_selection.cpp
)


add_executable(cinematic_editor_selection_demo
    examples/editor_selection_demo.cpp
)
target_link_libraries(cinematic_editor_selection_demo
    PRIVATE cinematic_engine
)


# Undoable multi-object transform operations
target_sources(cinematic_engine PRIVATE
    engine/src/editor_batch.cpp
)


add_executable(cinematic_editor_batch_demo
    examples/editor_batch_demo.cpp
)
target_link_libraries(cinematic_editor_batch_demo
    PRIVATE cinematic_engine
)


# Shared-pivot group transforms
target_sources(cinematic_engine PRIVATE
    engine/src/editor_group_transform.cpp
)


add_executable(cinematic_editor_group_transform_demo
    examples/editor_group_transform_demo.cpp
)
target_link_libraries(cinematic_editor_group_transform_demo
    PRIVATE cinematic_engine
)


# Scene hierarchy and outliner data model
target_sources(cinematic_engine PRIVATE
    engine/src/scene_hierarchy.cpp
)


add_executable(cinematic_scene_hierarchy_demo
    examples/scene_hierarchy_demo.cpp
)
target_link_libraries(cinematic_scene_hierarchy_demo
    PRIVATE cinematic_engine
)


target_sources(cinematic_engine PRIVATE engine/src/scene_editor.cpp)
target_sources(cinematic_engine PRIVATE engine/src/editor_session.cpp engine/src/editor_mcp_session.cpp)

add_executable(cinematic_editor_mcp_session_demo examples/editor_mcp_session_demo.cpp)
target_link_libraries(cinematic_editor_mcp_session_demo PRIVATE cinematic_engine)

add_executable(cinematic_scene_editor_demo examples/scene_editor_demo.cpp)
target_link_libraries(cinematic_scene_editor_demo PRIVATE cinematic_engine)

add_executable(cinematic_scene_editor_transaction_demo examples/scene_editor_transaction_demo.cpp)
target_link_libraries(cinematic_scene_editor_transaction_demo PRIVATE cinematic_engine)

target_sources(cinematic_engine PRIVATE engine/src/editor_action_batch.cpp)

add_executable(cinematic_editor_action_batch_demo examples/editor_action_batch_demo.cpp)
target_link_libraries(cinematic_editor_action_batch_demo PRIVATE cinematic_engine)

add_executable(cinematic_editor_guarded_command_demo examples/editor_guarded_command_demo.cpp)
target_link_libraries(cinematic_editor_guarded_command_demo PRIVATE cinematic_engine)

add_executable(cinematic_editor_guarded_recovery_demo examples/editor_guarded_recovery_demo.cpp)
target_link_libraries(cinematic_editor_guarded_recovery_demo PRIVATE cinematic_engine)

add_executable(cinematic_editor_transaction_recovery_demo examples/editor_transaction_recovery_demo.cpp)
target_link_libraries(cinematic_editor_transaction_recovery_demo PRIVATE cinematic_engine)

add_executable(cinematic_editor_session_demo
    examples/editor_session_demo.cpp
)
target_link_libraries(cinematic_editor_session_demo PRIVATE cinematic_engine)

# 0.33.0 - Live scene editor bridge
target_sources(cinematic_engine PRIVATE
    engine/src/scene_editor_bridge.cpp
)

add_executable(cinematic_scene_editor_bridge_demo
    examples/scene_editor_bridge_demo.cpp
)

target_link_libraries(cinematic_scene_editor_bridge_demo
    PRIVATE cinematic_engine
)

# 0.34.0 - Unified undoable scene operations
add_executable(cinematic_scene_editor_operations_demo
    examples/scene_editor_operations_demo.cpp
)
target_link_libraries(cinematic_scene_editor_operations_demo
    PRIVATE cinematic_engine
)

add_executable(cinematic_physics_demo examples/physics_demo.cpp)
target_link_libraries(cinematic_physics_demo PRIVATE cinematic_engine)

add_executable(cinematic_timeline_demo examples/timeline_demo.cpp)
target_link_libraries(cinematic_timeline_demo PRIVATE cinematic_engine)

add_executable(cinematic_properties_inspector_demo
    examples/properties_inspector_demo.cpp)
target_link_libraries(cinematic_properties_inspector_demo
    PRIVATE cinematic_engine)


add_library(cinematic_graphics_foundation
    engine/src/graphics_foundation.cpp
)
target_include_directories(cinematic_graphics_foundation
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/engine/include
)
target_compile_features(cinematic_graphics_foundation PUBLIC cxx_std_17)

add_executable(cinematic_graphics_foundation_demo
    examples/graphics_foundation_demo.cpp
)
target_link_libraries(cinematic_graphics_foundation_demo
    PRIVATE cinematic_graphics_foundation
)


add_library(cinematic_advanced_simulation
    engine/src/advanced_simulation.cpp
)
target_include_directories(cinematic_advanced_simulation
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/engine/include
)
target_compile_features(cinematic_advanced_simulation PUBLIC cxx_std_17)

add_executable(cinematic_advanced_simulation_demo
    examples/advanced_simulation_demo.cpp
)
target_link_libraries(cinematic_advanced_simulation_demo
    PRIVATE cinematic_advanced_simulation
)

# Independent VFX and procedural environment foundation
add_library(cinematic_world_fx
    engine/src/world_fx.cpp
)

target_include_directories(cinematic_world_fx
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/engine/include
)

target_compile_features(cinematic_world_fx PUBLIC cxx_std_17)

add_executable(cinematic_world_fx_demo
    examples/world_fx_demo.cpp
)

target_link_libraries(cinematic_world_fx_demo
    PRIVATE cinematic_world_fx
)

target_compile_options(cinematic_world_fx_demo PRIVATE -UNDEBUG)

# Independent advanced camera and cinematic foundation
add_library(cinematic_camera_system
    engine/src/camera_system.cpp
)

target_include_directories(cinematic_camera_system
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/engine/include
)

target_compile_features(cinematic_camera_system PUBLIC cxx_std_17)

add_executable(cinematic_camera_system_demo
    examples/camera_system_demo.cpp
)

target_link_libraries(cinematic_camera_system_demo
    PRIVATE cinematic_camera_system
)

target_compile_options(cinematic_camera_system_demo PRIVATE -UNDEBUG)

# Independent asset pipeline foundation
add_library(cinematic_asset_pipeline
    engine/src/asset_pipeline.cpp
)

target_include_directories(cinematic_asset_pipeline
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/engine/include
)

target_compile_features(cinematic_asset_pipeline PUBLIC cxx_std_17)

add_executable(cinematic_asset_pipeline_demo
    examples/asset_pipeline_demo.cpp
)

target_link_libraries(cinematic_asset_pipeline_demo
    PRIVATE cinematic_asset_pipeline
)

target_compile_options(cinematic_asset_pipeline_demo PRIVATE -UNDEBUG)

# Independent AI creation foundation
add_library(cinematic_ai_creation
    engine/src/ai_creation.cpp
)

# AI provider orchestration and validated editor action plans
add_library(cinematic_ai_engine STATIC engine/src/ai_engine.cpp)
target_include_directories(cinematic_ai_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/engine/include)
target_compile_features(cinematic_ai_engine PUBLIC cxx_std_17)
add_executable(cinematic_ai_engine_demo examples/ai_engine_demo.cpp)
add_library(cinematic_ai_generation STATIC engine/src/ai_generation.cpp engine/src/procedural_generation.cpp)
target_include_directories(cinematic_ai_generation PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/engine/include)
target_link_libraries(cinematic_ai_generation PUBLIC cinematic_engine)
target_compile_features(cinematic_ai_generation PUBLIC cxx_std_17)
add_executable(cinematic_ai_generation_demo examples/ai_generation_demo.cpp)
target_link_libraries(cinematic_ai_generation_demo PRIVATE cinematic_ai_generation)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(cinematic_ai_generation_demo PRIVATE -UNDEBUG)
endif()
target_link_libraries(cinematic_ai_engine_demo PRIVATE cinematic_ai_engine)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(cinematic_ai_engine_demo PRIVATE -UNDEBUG)
endif()

target_include_directories(cinematic_ai_creation
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/engine/include
)

target_compile_features(cinematic_ai_creation PUBLIC cxx_std_17)

add_executable(cinematic_ai_creation_demo
    examples/ai_creation_demo.cpp
)

target_link_libraries(cinematic_ai_creation_demo
    PRIVATE cinematic_ai_creation
)

target_compile_options(cinematic_ai_creation_demo PRIVATE -UNDEBUG)

# Independent audio and sound design foundation
add_library(cinematic_audio_system
    engine/src/audio_system.cpp
)

target_include_directories(cinematic_audio_system
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/engine/include
)

target_compile_features(cinematic_audio_system PUBLIC cxx_std_17)

add_executable(cinematic_audio_system_demo
    examples/audio_system_demo.cpp
)

target_link_libraries(cinematic_audio_system_demo
    PRIVATE cinematic_audio_system
)

target_compile_options(cinematic_audio_system_demo PRIVATE -UNDEBUG)


# CINEMATIC 0.44.0 - Independent input and interaction foundation
target_sources(cinematic_engine PRIVATE
    engine/src/input_system.cpp
)

add_executable(cinematic_input_system_demo
    examples/input_system_demo.cpp
)

target_link_libraries(cinematic_input_system_demo PRIVATE cinematic_engine)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(cinematic_input_system_demo PRIVATE -UNDEBUG)
endif()


# CINEMATIC 0.45.0 - Independent UI and widget foundation
target_sources(cinematic_engine PRIVATE
    engine/src/ui_system.cpp
)

add_executable(cinematic_ui_system_demo
    examples/ui_system_demo.cpp
)

target_link_libraries(cinematic_ui_system_demo PRIVATE cinematic_engine)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(cinematic_ui_system_demo PRIVATE -UNDEBUG)
endif()


# CINEMATIC 0.46.0 - Independent editor workspace and docking system
target_sources(cinematic_engine PRIVATE
    engine/src/workspace.cpp
)

add_executable(cinematic_workspace_demo
    examples/workspace_demo.cpp
)

target_link_libraries(cinematic_workspace_demo PRIVATE cinematic_engine)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(cinematic_workspace_demo PRIVATE -UNDEBUG)
endif()


# CINEMATIC 0.47.0 - Independent procedural node graph foundation
target_sources(cinematic_engine PRIVATE
    engine/src/node_graph.cpp
    engine/src/node_graph_editor.cpp
    engine/src/node_graph_runtime.cpp
)

add_executable(cinematic_node_graph_demo
    examples/node_graph_demo.cpp
)

target_link_libraries(cinematic_node_graph_demo PRIVATE cinematic_engine)

add_executable(cinematic_node_graph_runtime_demo
    examples/node_graph_runtime_demo.cpp
)
target_link_libraries(cinematic_node_graph_runtime_demo PRIVATE cinematic_engine)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(cinematic_node_graph_runtime_demo PRIVATE -UNDEBUG)
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(cinematic_node_graph_demo PRIVATE -UNDEBUG)
endif()


# CINEMATIC 0.48.0 - Independent timeline and sequencing foundation
add_library(cinematic_timeline_foundation STATIC
    engine/src/timeline_system.cpp
)
target_include_directories(cinematic_timeline_foundation PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/engine/include
)
add_executable(cinematic_timeline_system_demo
    examples/timeline_system_demo.cpp
)
target_link_libraries(cinematic_timeline_system_demo PRIVATE
    cinematic_timeline_foundation
)


# CINEMATIC 0.49.0 - Scripting and extension foundation
add_library(cinematic_scripting_foundation STATIC
    engine/src/scripting_system.cpp
)
target_include_directories(cinematic_scripting_foundation PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/engine/include
)
add_executable(cinematic_scripting_system_demo
    examples/scripting_system_demo.cpp
)
target_link_libraries(cinematic_scripting_system_demo PRIVATE
    cinematic_scripting_foundation
)


# CINEMATIC 0.50.0 - Project packaging and serialization
add_library(cinematic_project_package_foundation STATIC
    engine/src/project_package.cpp
)
target_include_directories(cinematic_project_package_foundation PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/engine/include
)
add_executable(cinematic_project_package_demo
    examples/project_package_demo.cpp
)
target_link_libraries(cinematic_project_package_demo PRIVATE
    cinematic_project_package_foundation
)


# CINEMATIC 0.51.0 - Resource management and memory foundation
add_library(cinematic_resource_manager_foundation STATIC
    engine/src/resource_manager.cpp
)
target_include_directories(cinematic_resource_manager_foundation PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/engine/include
)
add_executable(cinematic_resource_manager_demo
    examples/resource_manager_demo.cpp
)
target_link_libraries(cinematic_resource_manager_demo PRIVATE
    cinematic_resource_manager_foundation
)


# CINEMATIC 0.52 - Geometry and mesh creation foundation
add_library(cinematic_geometry_foundation
    engine/src/geometry_system.cpp
)
target_include_directories(cinematic_geometry_foundation
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/engine/include
)
target_compile_features(cinematic_geometry_foundation PUBLIC cxx_std_17)

add_executable(cinematic_geometry_system_demo
    examples/geometry_system_demo.cpp
)
target_link_libraries(cinematic_geometry_system_demo
    PRIVATE cinematic_geometry_foundation
)


# CINEMATIC 0.53 - Render graph and frame scheduling
add_library(cinematic_render_graph_foundation
    engine/src/render_graph.cpp
)
target_include_directories(cinematic_render_graph_foundation
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/engine/include
)
target_compile_features(cinematic_render_graph_foundation
    PUBLIC cxx_std_17
)

add_executable(cinematic_render_graph_demo
    examples/render_graph_demo.cpp
)
target_link_libraries(cinematic_render_graph_demo
    PRIVATE cinematic_render_graph_foundation
)


# CINEMATIC 0.54 - Procedural geometry and mesh operations
add_library(cinematic_mesh_operations_foundation
    engine/src/mesh_operations.cpp
)
target_include_directories(cinematic_mesh_operations_foundation
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/engine/include
)
target_compile_features(cinematic_mesh_operations_foundation PUBLIC cxx_std_17)


target_link_libraries(cinematic_mesh_operations_foundation
    PUBLIC cinematic_geometry_foundation
)

add_executable(cinematic_mesh_operations_demo
    examples/mesh_operations_demo.cpp
)
target_link_libraries(cinematic_mesh_operations_demo
    PRIVATE cinematic_mesh_operations_foundation
)


# CINEMATIC 0.55 - GPU resource abstraction
add_library(cinematic_gpu_resources_foundation
    engine/src/gpu_resources.cpp
)

target_include_directories(cinematic_gpu_resources_foundation
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/engine/include
)

add_executable(cinematic_gpu_resources_demo
    examples/gpu_resources_demo.cpp
)

target_link_libraries(cinematic_gpu_resources_demo
    PRIVATE cinematic_gpu_resources_foundation
)


# CINEMATIC 0.56.0 - Bounded asynchronous task orchestration
find_package(Threads REQUIRED)
add_library(cinematic_task_system_foundation STATIC
    engine/src/task_system.cpp
)
target_include_directories(cinematic_task_system_foundation PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/engine/include
)
target_compile_features(cinematic_task_system_foundation PUBLIC cxx_std_20)
target_link_libraries(cinematic_task_system_foundation PUBLIC Threads::Threads)
add_executable(cinematic_task_system_demo examples/task_system_demo.cpp)
target_link_libraries(cinematic_task_system_demo PRIVATE cinematic_task_system_foundation)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(cinematic_task_system_demo PRIVATE -UNDEBUG)
endif()


# CINEMATIC 0.57 - Bounded thread-safe diagnostics and console data source
add_library(cinematic_diagnostics_foundation STATIC
    engine/src/diagnostics.cpp
)
target_include_directories(cinematic_diagnostics_foundation PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/engine/include
)
target_compile_features(cinematic_diagnostics_foundation PUBLIC cxx_std_17)
target_link_libraries(cinematic_diagnostics_foundation PUBLIC Threads::Threads)

add_executable(cinematic_diagnostics_demo examples/diagnostics_demo.cpp)
target_link_libraries(cinematic_diagnostics_demo PRIVATE cinematic_diagnostics_foundation)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(cinematic_diagnostics_demo PRIVATE -UNDEBUG)
endif()




# CINEMATIC 0.58 - Name-mapped skeleton animation retargeting
add_library(cinematic_retargeting_foundation STATIC
    engine/src/retargeting.cpp
)
target_include_directories(cinematic_retargeting_foundation PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/engine/include
)
target_compile_features(cinematic_retargeting_foundation PUBLIC cxx_std_17)
target_link_libraries(cinematic_retargeting_foundation PUBLIC cinematic_engine)
add_executable(cinematic_retargeting_demo examples/retargeting_demo.cpp)
target_link_libraries(cinematic_retargeting_demo PRIVATE cinematic_retargeting_foundation)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(cinematic_retargeting_demo PRIVATE -UNDEBUG)
endif()

# CINEMATIC 0.59 - Validated Wavefront OBJ mesh import/export
add_library(cinematic_obj_io_foundation STATIC engine/src/obj_importer.cpp)
target_link_libraries(cinematic_ai_generation_demo PRIVATE cinematic_obj_io_foundation)
target_include_directories(cinematic_obj_io_foundation PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/engine/include
)
target_compile_features(cinematic_obj_io_foundation PUBLIC cxx_std_17)
target_link_libraries(cinematic_obj_io_foundation PUBLIC cinematic_engine)
add_executable(cinematic_obj_importer_demo examples/obj_importer_demo.cpp)
target_link_libraries(cinematic_obj_importer_demo PRIVATE cinematic_obj_io_foundation)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(cinematic_obj_importer_demo PRIVATE -UNDEBUG)
endif()

# CINEMATIC mobile VFX: stable-fluid field, volumetric density and weather transitions
add_library(cinematic_fluid_vfx STATIC engine/src/fluid_vfx.cpp)
target_include_directories(cinematic_fluid_vfx PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/engine/include)
target_compile_features(cinematic_fluid_vfx PUBLIC cxx_std_17)
add_executable(cinematic_fluid_vfx_demo examples/fluid_vfx_demo.cpp)
target_link_libraries(cinematic_fluid_vfx_demo PRIVATE cinematic_fluid_vfx)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(cinematic_fluid_vfx_demo PRIVATE -UNDEBUG)
endif()

# Run the portable regression demos through CTest instead of reporting an empty suite.
include(CTest)
if(BUILD_TESTING)
    set(CINEMATIC_DEMO_TESTS
        cinematic_camera_projection_demo
        cinematic_viewport_demo
        cinematic_scene_demo
        cinematic_animation_demo
        cinematic_skinning_demo
        cinematic_mesh_demo
        cinematic_character_rig_demo
        cinematic_facial_rig_demo
        cinematic_asset_scene_demo
        cinematic_asset_persistence_demo
        cinematic_identity_restore_demo
        cinematic_project_roundtrip_demo
        cinematic_render_queue_demo
        cinematic_scene_render_frame_demo
        cinematic_normal_matrix_demo
        cinematic_raycast_demo
        cinematic_transform_gizmo_demo
        cinematic_transform_constraints_demo
        cinematic_editor_history_demo
        cinematic_editor_selection_demo
        cinematic_editor_batch_demo
        cinematic_editor_group_transform_demo
        cinematic_scene_hierarchy_demo
        cinematic_scene_editor_demo
        cinematic_scene_editor_transaction_demo
        cinematic_editor_action_batch_demo
        cinematic_editor_guarded_command_demo
        cinematic_editor_guarded_recovery_demo
        cinematic_editor_transaction_recovery_demo
        cinematic_editor_session_demo
        cinematic_editor_mcp_session_demo
        cinematic_scene_editor_bridge_demo
        cinematic_scene_editor_operations_demo
        cinematic_physics_demo
        cinematic_timeline_demo
        cinematic_properties_inspector_demo
        cinematic_graphics_foundation_demo
        cinematic_advanced_simulation_demo
        cinematic_world_fx_demo
        cinematic_camera_system_demo
        cinematic_asset_pipeline_demo
        cinematic_ai_creation_demo
        cinematic_ai_engine_demo
        cinematic_ai_generation_demo
        cinematic_audio_system_demo
        cinematic_input_system_demo
        cinematic_ui_system_demo
        cinematic_workspace_demo
        cinematic_node_graph_demo
        cinematic_node_graph_runtime_demo
        cinematic_node_graph_editor_demo
        cinematic_timeline_system_demo
        cinematic_scripting_system_demo
        cinematic_project_package_demo
        cinematic_resource_manager_demo
        cinematic_geometry_system_demo
        cinematic_render_graph_demo
        cinematic_mesh_operations_demo
        cinematic_gpu_resources_demo
        cinematic_task_system_demo
        cinematic_diagnostics_demo
        cinematic_retargeting_demo
        cinematic_obj_importer_demo
        cinematic_fluid_vfx_demo
    )

    foreach(test_target IN LISTS CINEMATIC_DEMO_TESTS)
        if(TARGET ${test_target})
            if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
                target_compile_options(${test_target} PRIVATE -UNDEBUG)
            endif()
            add_test(NAME ${test_target} COMMAND ${test_target})
        endif()
    endforeach()
endif()

# Bounded STL geometry and PPM texture interchange regression
add_executable(cinematic_asset_formats_demo examples/asset_formats_demo.cpp)
target_link_libraries(cinematic_asset_formats_demo PRIVATE cinematic_engine)

# Ordered weighted animation pose constraints regression
add_executable(cinematic_pose_constraint_stack_demo examples/pose_constraint_stack_demo.cpp)
target_link_libraries(cinematic_pose_constraint_stack_demo PRIVATE cinematic_advanced_simulation)

# Execute new subsystem regression demos under CTest, including Release builds.
enable_testing()
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(cinematic_asset_formats_demo PRIVATE -UNDEBUG)
    target_compile_options(cinematic_pose_constraint_stack_demo PRIVATE -UNDEBUG)
    target_compile_options(cinematic_facial_rig_demo PRIVATE -UNDEBUG)
    target_compile_options(cinematic_node_graph_demo PRIVATE -UNDEBUG)
endif()
add_test(NAME asset_formats_roundtrip COMMAND cinematic_asset_formats_demo)
add_test(NAME pose_constraint_stack COMMAND cinematic_pose_constraint_stack_demo)
add_test(NAME facial_rig_authoring COMMAND cinematic_facial_rig_demo)
add_test(NAME node_graph_authoring COMMAND cinematic_node_graph_demo)

option(CINEMATIC_BUILD_DESKTOP "Build the SDL2 desktop editor shell" OFF)
if(CINEMATIC_BUILD_DESKTOP)
    find_package(SDL2 REQUIRED)
    find_package(OpenSSL REQUIRED COMPONENTS Crypto)
    find_package(nlohmann_json 3.10 REQUIRED)
    add_executable(cinematic_desktop_editor
        platform/desktop/main.cpp
        platform/desktop/desktop_mcp_bridge.cpp
    )
    target_link_libraries(cinematic_desktop_editor PRIVATE
        cinematic_engine SDL2::SDL2 OpenSSL::Crypto nlohmann_json::nlohmann_json
    )
    target_compile_features(cinematic_desktop_editor PRIVATE cxx_std_20)
    if(UNIX AND NOT APPLE)
        target_link_libraries(cinematic_desktop_editor PRIVATE pthread)
    endif()

    add_executable(cinematic_desktop_mcp_transport_test
        examples/desktop_mcp_transport_test.cpp
        platform/desktop/desktop_mcp_bridge.cpp
    )
    target_link_libraries(cinematic_desktop_mcp_transport_test PRIVATE
        OpenSSL::Crypto nlohmann_json::nlohmann_json
    )
    target_compile_features(cinematic_desktop_mcp_transport_test PRIVATE cxx_std_20)
    if(UNIX AND NOT APPLE)
        target_link_libraries(cinematic_desktop_mcp_transport_test PRIVATE pthread)
    endif()
endif()
