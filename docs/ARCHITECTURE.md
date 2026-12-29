# CINEMATIC Architecture and Completion Map

This document defines the target architecture and maps it to the code that exists today. It is deliberately explicit about the difference between a compiled subsystem, an integrated engine capability, and an end-user editor workflow.

## Architecture rules

1. Keep portable engine code under `engine/include/cinematic` and `engine/src`; keep Android-specific code under `platform/android` and `app`.
2. Do not create duplicate implementations when a subsystem already exists.
3. A subsystem is **foundation** when its data model/algorithms exist and are exercised by a demo; it is **integrated** when the engine and application call it in a real workflow; it is **complete** only when the workflow, persistence, error handling, tests, and UI are all present.
4. Keep the current flat public-header/source layout stable until an intentional migration can update all CMake, JNI, include, and CI references together.
5. New platform-specific features must have a portable interface where practical and must not make the ARMv7 Android build depend on desktop-only libraries.

## Target logical structure

```text
CINEMATIC/
├── engine/
│   ├── core/                 # lifecycle, math, transforms, scene, resources
│   ├── renderer/             # backend, render graph, queues, scene renderer
│   │   └── opengl_es/        # Android GLES backend
│   ├── shaders/              # shader sources, variants, validation
│   ├── materials/            # material model, instances, texture bindings
│   ├── lighting/             # lights, shadows, environment lighting
│   ├── physics/              # collision, constraints, fixed-step simulation
│   ├── geometry/             # mesh topology and procedural geometry
│   ├── gpu_resources/        # buffers, textures, lifetime and capability checks
│   ├── input/                # normalized input events and gestures
│   ├── audio/                # audio assets, playback and spatialization
│   ├── scripting/            # runtime and bindings
│   └── task_system/          # bounded background jobs, cancellation and progress
├── editor/
│   ├── viewport/             # camera, picking, render presentation
│   ├── timeline/             # tracks, clips, keys, markers and playback
│   ├── scene_hierarchy/      # outliner, parenting, visibility and locking
│   ├── properties/           # transform, material and asset inspectors
│   ├── transform_gizmos/     # move/rotate/scale handles and constraints
│   ├── node_editor/          # graph editing and evaluation
│   ├── asset_browser/        # search, preview, import and organization
│   ├── workspace/            # panels, layouts and docking
│   ├── console/              # logs, diagnostics and bounded editor command scripting
│   └── project_settings/     # project-wide configuration
├── animation/
│   ├── rigging/              # skeleton authoring and bone hierarchy
│   ├── skeletons/            # skeleton data and validation
│   ├── keyframes/            # clips, tracks, interpolation
│   ├── facial_animation/     # expression channels and facial controls
│   ├── inverse_kinematics/   # two-bone and future general solvers
│   ├── retargeting/          # mapping between compatible rigs
│   ├── constraints/          # animation constraints
│   └── animation_blending/   # pose blending and state transitions
├── characters/
│   ├── modeling/
│   ├── deformation/
│   ├── skinning/
│   ├── facial_rigs/
│   └── character_controller/
├── environments/
│   ├── terrain/
│   ├── vegetation/
│   ├── procedural_generation/
│   ├── atmosphere/
│   └── world_building/
├── camera/
│   ├── controls/
│   ├── animation/
│   ├── cinematography/
│   └── camera_effects/
├── vfx/
│   ├── particles/
│   ├── fluids/
│   ├── volumetrics/
│   ├── weather/
│   └── post_processing/
├── ai/
│   ├── scene_generation/
│   ├── asset_recognition/
│   ├── animation_assistance/
│   ├── procedural_assistance/
│   └── task_system/
├── assets/
│   ├── models/
│   ├── textures/
│   ├── materials/
│   ├── animations/
│   ├── audio/
│   ├── fonts/
│   └── import_export/
├── projects/
│   ├── scenes/
│   ├── templates/
│   ├── backups/
│   └── project_management/
├── platform/
│   ├── android/
│   └── desktop/
├── tests/
│   ├── unit/
│   ├── integration/
│   ├── rendering/
│   └── performance/
├── documentation/
└── tools/
```

## Existing implementation map

The repository currently uses a compact C++ layout rather than the logical folders above. The following mapping avoids moving stable source files prematurely.

| Target area | Existing implementation |
|---|---|
| Engine core / scene | `scene.*`, `math.hpp`, `transform.hpp`, `project.*`, `resource_manager.*` |
| Renderer | `render_queue.*`, `render_graph.*`, `scene_renderer.*`, `platform/android/gles_renderer.*` |
| Task orchestration | `task_system.*` — bounded worker pool, cancellation, progress and failure capture |
| Materials / lighting | `material.*`, `lighting.hpp` |
| Physics | `physics.*`, `advanced_simulation.*` |
| Geometry / GPU | `mesh.*`, `mesh_operations.*`, `geometry_system.*`, `gpu_resources.*`, `graphics_foundation.*` |
| Editor viewport | `camera.*`, `viewport_controller.*`, `raycast.*`, `transform_gizmo.*`, `transform_constraints.*` |
| Editor hierarchy / properties | `scene_hierarchy.*`, `scene_editor.*`, `scene_editor_bridge.*`, `properties_inspector.*` |
| Editor workspace / graph | `workspace.*`, `node_graph.*`, `ui_system.*` |
| Animation / character | `animation.*`, `skinning.*`, plus IK, pose blending and facial channels in `advanced_simulation.*` |
| Environments / VFX | `world_fx.*` (particle emitter, procedural terrain, biome and atmosphere settings) |
| Camera | `camera_system.*` |
| AI | `ai_creation.*` (rule-based command parsing, tagging, scene layout and task queue; not a generative AI model) |
| Audio | `audio_system.*` |
| Assets | `asset.*`, `asset_pipeline.*`, `project_package.*` |
| Timeline | `timeline.*`, `timeline_system.*` |
| Scripting / input | `scripting_system.*`, `input_system.*` |
| Android app | `app/src/main/java` and `app/src/main/cpp/native_bridge.cpp` |
| Portable regression demos | `examples/*_demo.cpp`, registered through root `CMakeLists.txt` and CTest |

## Completion status and remaining work

### Engine and editor foundations present
- Scene graph, transforms, camera controls, ray picking, render queue and scene renderer.
- Mesh creation/editing foundations, material data, resource abstractions and project serialization.
- Scene hierarchy, properties inspection, editor commands/history, transactions and group transforms.
- Physics and advanced simulation foundations.
- Skeleton/animation clips, CPU skinning, pose blending, two-bone IK and facial animation channel data.
- Particle simulation, procedural terrain and atmosphere settings.
- Camera, asset pipeline, AI helper primitives, audio, input, UI, workspace, node graph, timeline, scripting and resource manager foundations.

### Not yet a complete production workflow
- Rig authoring and weight painting are not a full Android skeletal editor.
- IK and facial channels have native foundations, but do not yet have complete authoring controls, persistent project integration and end-to-end viewport evaluation.
- Animation retargeting, robust constraint stacks, quaternion interpolation and animation state-machine workflows remain to be built.
- Fluids, volumetric effects, weather simulation and a complete post-processing stack are not implemented as production VFX systems.
- AI helpers are deterministic local utilities, not an autonomous or generative scene-production system.
- Audio playback/spatialization and broad format import/export need end-to-end backend and UI validation.
- The node graph and scripting foundations need integrated authoring, runtime diagnostics and secure execution boundaries.
- Android panels need device testing for layout, touch usability, lifecycle handling, save/load durability and performance on low-memory ARMv7 hardware.
- A signed release build, install/launch test and representative project round-trip on physical hardware remain release gates.

## Definition of done

A feature is not complete merely because a directory, class or demo exists. Each feature must pass all relevant checks:

1. Public API validates inputs and reports failure without corrupting state.
2. Native unit/integration tests cover normal, boundary and invalid inputs.
3. CMake and Android native build include the correct implementation without duplicate symbols.
4. Android-facing features are reachable through the editor UI and JNI bridge.
5. Project save/load preserves the feature's data.
6. Rendering and interaction are checked on a real supported device.
7. Performance and memory use are measured against the target hardware.
8. Documentation describes limitations and supported formats.

## Build and verification

Portable build and regression suite:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

Android debug build (requires configured Android SDK/NDK):

```sh
gradle --no-daemon :app:assembleDebug
```

A successful CI build proves compilation and packaging only. It does not prove every editor workflow is complete or device-tested.
