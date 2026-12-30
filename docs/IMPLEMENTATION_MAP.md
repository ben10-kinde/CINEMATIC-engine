# CINEMATIC architecture implementation map

This document is the source-of-truth map between the requested product architecture, the current repository, and the work still required. A directory, header, demo, or successful compile is not by itself proof of a finished user-facing feature.

## Current repository layout

The repository currently uses a consolidated C++ layout:

- Public C++ interfaces: `engine/include/cinematic/`
- C++ implementations: `engine/src/`
- Portable demos and regression executables: `examples/`
- Android application: `app/`
- Android GLES renderer: `platform/android/`
- Architecture documentation: `docs/`

The requested `engine/<module>`, `editor/<module>`, `animation/<module>`, and other directories are logical product modules, not yet a fully materialized source-tree hierarchy. Do not create duplicate source copies just to make the tree look complete. Move files only with corresponding CMake, include, Android NDK, test, and documentation updates.

## Module inventory

Status meanings:
- **Foundation**: code exists and has a portable interface/implementation or demo; feature scope may be limited.
- **Partial**: some underlying code exists, but important capabilities or UI integration are missing.
- **Missing**: no verified implementation was found in the current repository snapshot.
- **Validation required**: source exists but needs platform/runtime verification.

| Requested area | Existing implementation evidence | Status | Completion work |
|---|---|---|---|
| engine/core | math, scene, project, camera, transform | Foundation | Define lifecycle, diagnostics, allocators, serialization/versioning and stable core contracts |
| engine/renderer/opengl | platform/android/gles_renderer.* | Validation required | Capability tiers, resource lifetime/context-loss handling, render-state tests |
| engine/renderer/render_graph | render_graph.* | Foundation | Dependency validation, pass execution, transient resources and frame-graph tests |
| engine/renderer/render_queue | render_queue.* | Foundation | Sorting/batching policies, lifetime/fence handling and stress tests |
| engine/shaders | renderer shader code | Partial | Shader library, variants, validation, hot reload and material integration |
| engine/materials | material.* | Foundation | Material instances, texture slots, persistence and editor controls |
| engine/lighting | lighting.hpp and renderer lighting | Partial | Light components, shadow maps, multiple-light support and UI |
| engine/physics | physics.* | Foundation | Collision coverage, joints, deterministic stepping and runtime controls |
| engine/geometry | geometry_system.*, mesh.* and mesh_operations.* | Foundation | Robust topology operations, validation and editor workflows |
| engine/gpu_resources | gpu_resources.* | Foundation | Backend implementations, resource handles, context loss and leak tests |
| engine/input | input_system.* and Android touch input | Partial | Action maps, keyboard/gamepad support and rebinding UI |
| engine/audio | audio_system.* | Partial | Android backend, asset decoding, spatial audio and mixer UI |
| engine/scripting | scripting_system.* | Partial | Real script runtime, sandbox, diagnostics, lifecycle and editor console |
| editor/viewport | viewport_controller, scene renderer, Android view | Foundation | Selection overlays, navigation modes, snapping and device UX validation |
| editor/timeline | timeline.* and timeline_system.* | Partial | Resolve duplicate Timeline API design; complete tracks, clips, curves and key editing |
| editor/scene_hierarchy | scene_hierarchy.* and scene editor bridge | Foundation | Parenting UX, filtering, drag/drop and undo coverage |
| editor/properties | properties_inspector.* | Partial | Complete typed inspectors and property validation |
| editor/transform_gizmos | transform_gizmo.* and constraints | Partial | Screen-space handles, snapping, axis constraints and touch precision |
| editor/node_editor | node_graph.* and node_graph_editor.*; typed connections, cycle checks, positioned nodes, selection, pan/zoom, typed evaluation runtime and bounded versioned graph topology serialization | Partial | Build interactive Android/desktop canvas UI, persist editor node positions/view state, and add graph asset browser integration |
| editor/asset_browser | asset_pipeline/resource_manager and Android asset list | Partial | Thumbnails, filtering, metadata, drag/drop and import status |
| editor/workspace | workspace.* and Android panels | Partial | Docking/layout persistence and responsive panel management |
| editor/console | no verified interactive console | Missing | Log routing, filters, command execution and scripting diagnostics |
| editor/project_settings | project/package APIs | Partial | Settings schema, validation, persistence and UI |
| animation/rigging | character rig and skinning foundations | Partial | Bone authoring, hierarchy editing, bind pose and rig UI |
| animation/skeletons | skinning and character rig foundations | Partial | Skeleton asset format, editing, validation and persistence |
| animation/keyframes | timeline and transform keyframes | Partial | Multi-property tracks, interpolation, curves and clip editing |
| animation/facial_animation | facial_rig.* provides named blendshape channels, vertex deltas, bounded weights, control bindings and CPU pose evaluation | Partial | Add visual sculpting, timeline-driven channels, rig persistence and runtime playback |
| animation/inverse_kinematics | two-bone IK foundation | Partial | Solver options, chains, pole targets and authoring UI |
| animation/retargeting | no verified retargeting system | Missing | Skeleton mapping, pose conversion and validation |
| animation/constraints | transform/physics constraints plus ordered weighted pose-constraint stack | Partial | Add constraint authoring UI, target references, persistence and quaternion-safe rotation handling |
| animation/animation_blending | animation blending foundation | Partial | Blend trees, state machines and editor graph |
| characters/modeling | procedural character creation | Partial | Editable topology and modeling tools |
| characters/deformation | mesh deformation/skinning | Partial | Deformer stack and GPU path |
| characters/skinning | skinning.* | Foundation | GPU skinning, weight editing and quality tests |
| characters/facial_rigs | facial_rig.* supports blendshape creation, rename/remove, per-vertex deltas, control drivers and validation | Partial | Add visual facial-rig editor, reusable asset serialization, timeline binding and GPU deformation path |
| characters/character_controller | no verified full controller | Missing | Movement states, collision integration and configurable controls |
| environments/terrain | world_fx and procedural terrain foundation | Partial | Sculpting, LOD, streaming and terrain editor |
| environments/vegetation | no verified vegetation system | Missing | Instancing, placement, wind and performance controls |
| environments/procedural_generation | AI creation and world FX foundations | Partial | Reproducible generators, seeds, graph interface and persistence |
| environments/atmosphere | no verified complete atmosphere renderer | Missing | Sky, fog, sun and atmosphere integration |
| environments/world_building | scene/project foundations | Partial | Environment authoring tools and reusable presets |
| camera/controls | camera and camera_system | Foundation | Camera rigs, touch presets and editor controls |
| camera/animation | transform timeline foundations | Partial | Camera tracks, cuts and path animation |
| camera/cinematography | no verified cinematography toolset | Missing | Lens, framing guides, shot list and camera sequencing |
| camera/camera_effects | no verified complete effects stack | Missing | Shake, focus, exposure and effect controls |
| vfx/particles | world_fx particle simulation | Partial | GPU rendering, emitters, collision and editor controls |
| vfx/fluids | no verified fluid solver | Missing | Choose mobile-feasible 2D/3D scope and implement solver |
| vfx/volumetrics | no verified volumetric renderer | Missing | Quality tiers and mobile performance budget |
| vfx/weather | no verified weather system | Missing | Weather states, transitions and environment integration |
| vfx/post_processing | renderer shader foundations | Partial | Composable post stack, color grading and render targets |
| ai/scene_generation | ai_creation.* plus typed generation provider/router and bounded output validation | Partial | Connect production scene-generation models and import generated editable scene assets |
| ai/asset_recognition | no verified recognition model/runtime | Missing | On-device model strategy, metadata and fallback behavior |
| ai/animation_assistance | AI provider interface only; no specialized animation model connected | Partial | Connect animation generation/pose models, validate clips and provide preview/retarget workflows |
| ai/procedural_assistance | Offline allow-listed editor command planner and HTTPS cloud planning UI; typed asset-generation provider seam | Partial | Add actual on-device LLM inference, cloud plan decoder in native orchestration, and production mesh/texture/rig/clip providers |
| ai/task_system | no verified AI job orchestration; general task-system foundation exists | Partial | Add cancellable AI jobs, progress, memory budgets and provider lifecycle management |
| assets/models | OBJ and bounded ASCII/binary STL import/export | Partial | Add glTF/GLB, materials/skin/animation import, thumbnails and round-trip validation |
| assets/textures | bounded P3/P6 PPM RGB import/export codec | Partial | Add PNG/JPEG decoding, mipmaps, GPU upload, compression and texture import settings |
| assets/materials | material.* | Partial | Material asset serialization and browser integration |
| assets/animations | animation and skinning foundations | Partial | Clip format, import and retarget metadata |
| assets/audio | audio_system.* | Partial | Audio import, codecs and metadata |
| assets/fonts | no verified font pipeline | Missing | Font import, atlas generation and UI integration |
| assets/import_export | OBJ, STL and PPM codecs with bounded input and regression coverage | Partial | Add glTF/GLB, PNG/JPEG, material/animation interchange and comprehensive malformed-input tests |
| projects/scenes | scene/project persistence | Foundation | Versioned format, migrations and robust recovery |
| projects/templates | no verified template browser | Missing | Template schema, starter scenes and UI |
| projects/backups | project package foundations | Partial | Automatic snapshots, rotation and restore verification |
| projects/project_management | project/package APIs | Partial | Recent projects, metadata, relocation and recovery |
| platform/android | app, JNI bridge, GLES renderer | Validation required | Resolve integration conflicts, build, install and test on target devices |
| platform/desktop | no verified desktop application | Missing | Window/input/render backend and desktop editor shell |
| tests/unit | examples currently serve as demos/regressions | Partial | Isolated unit tests and CTest coverage |
| tests/integration | no comprehensive suite verified | Partial | Scene/editor/asset/animation integration tests |
| tests/rendering | no device image regression suite verified | Missing | Deterministic offscreen tests and visual comparisons |
| tests/performance | no automated budgets verified | Missing | Frame-time, memory, asset-load and stress benchmarks |
| documentation | docs/ARCHITECTURE.md | Partial | API docs, build guides, workflows and release docs |
| tools | no complete tool suite verified | Partial | Asset validation, conversion, profiling and packaging tools |

## Required implementation rules

1. Keep one canonical implementation per subsystem. Do not add empty placeholder directories or duplicate source files as a substitute for functionality.
2. Every subsystem must expose a documented public API, have an implementation, and be wired into the root CMake build where it is portable.
3. Android-specific code must be wired into `app/src/main/cpp/CMakeLists.txt` and tested with the supported NDK/ABI. Do not assume desktop-only libraries are available on Android.
4. Editor features are complete only when the user can operate them through the application UI and the changes persist correctly.
5. Add focused unit/integration tests; register executable regression tests with CTest. Rendering and performance need separate device-aware validation.
6. Every new asset format needs malformed-input handling, size limits, deterministic failure behavior and round-trip tests where applicable.
7. Mobile performance is a design constraint: use capability tiers, bounded memory, cancellable background jobs and graceful fallbacks.
8. Do not label the application production-ready until CI, APK installation, real-device interaction, save/load, lifecycle/context-loss and performance checks pass.

## Release gates

- [x] Node-graph authoring model and facial-rig/asset-codec/pose-constraint foundations are merged into master (PRs #44 and #45); remaining editor-facing workflows are still tracked as Partial.
- [x] Portable CMake build and registered CTest regression suite pass in GitHub Actions for the merged node-graph and facial-rig changes.
- [x] Android ARMv7 debug APK build succeeds in GitHub Actions for the merged node-graph and facial-rig changes.
- [ ] APK installs and launches on the minimum supported API and the target ARMv7 device.
- [ ] Core editor workflows are exercised on-device: create, select, transform, mesh edit, material/light edit, timeline, save and reload.
- [ ] Every module marked Partial or Missing has an implementation issue, owner, acceptance tests and documented platform scope.
- [ ] Signed release build and artifact integrity are verified separately from debug CI.
