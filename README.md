# CINEMATIC Engine

CINEMATIC is a mobile-first 3D scene and animation editor with a C++20 engine core and an Android OpenGL ES 3 application.

## Architecture

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for the target subsystem structure, existing source mapping, implementation maturity, and completion criteria.

## Android editor

The Android app is a landscape editor with a native GLES viewport and the following connected workflows:

- Create cube, sphere, and plane primitives.
- Orbit and zoom the viewport; tap objects to select them.
- Select objects from the scene hierarchy and rename them with a long press.
- Move, rotate, and scale selected objects with viewport gestures and on-screen X/Y/Z nudge controls.
- Edit exact position, rotation, and scale values in the Properties inspector.
- Duplicate and delete objects, with undo and redo for supported editor operations.
- Select mesh vertices, edges, and faces; move selected mesh elements, extrude/inset faces, and subdivide meshes.
- Create a procedural eleven-bone humanoid with normalized skin weights, edit individual bone rotations in the rig editor, preview CPU-skinned deformation, solve left/right two-bone arm IK, create and select named animation clips, record rig pose keyframes on the timeline, and undo/redo bone edits.
- Create procedural terrain.
- Edit selected material base color, roughness, and metallic response.
- Set directional-light intensity and configure particle emission rate, lifetime, size, gravity, velocity and mobile-safe particle cap, with live preview and burst controls; VFX settings are stored with the project.
- Add transform keyframes, play/pause the timeline, and scrub frames.
- Import Wavefront OBJ meshes (positions, normals, UVs and polygon faces) and export the selected mesh as OBJ through Android's document picker. OBJ material-library and texture-file import is not included.
- Browse mesh assets, inspect runtime status and native diagnostic logs in the console, save/load a project package in app-private storage, and import/export project ZIP archives through Android's document picker with bounded extraction and path-traversal checks.

The Android application is currently built for `armeabi-v7a`, with a minimum Android API level of 23. The CI workflow produces a debug APK artifact; a signed production release and physical-device validation are separate release checks.

## Engine foundations

The portable C++ engine and subsystem demos cover:

- Scene graph, camera, viewport control, raycasting, render submission, and scene rendering.
- Mesh creation and operations, validated Wavefront OBJ import/export, material and asset identity, GPU resource abstractions, and project persistence.
- Editor selection, hierarchy, command history, transactions, group transforms, and properties inspection.
- Physics simulation, constraints, animation blending, skinning, two-bone IK, and facial animation channels.
- Procedural terrain and particle simulation, camera systems, asset pipeline, AI-creation primitives, audio, input, UI, workspace, node graph, timeline, scripting, project packaging, resource management, and bounded asynchronous task orchestration with worker threads, cancellation, progress reporting, failure capture, and queue limits.

These foundations are not all exposed as finished Android UI workflows yet.

## Build

Portable native build:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

Android debug APK (requires Android SDK, NDK, and Gradle):

```sh
gradle --no-daemon :app:assembleDebug
```

The Android app's native target is defined in `app/src/main/cpp/CMakeLists.txt`. GitHub Actions builds both the portable C++ engine and Android debug APK, and uploads the APK as a workflow artifact.

## Current validation boundaries

CI verifies compilation and portable regression demos. It does not replace runtime testing on the target phone, visual inspection of every editor panel, performance profiling, or verification of long project save/load sessions on-device.

Not yet complete as Android editor workflows: external rig import and weight-paint editing, IK and facial-animation authoring UI, advanced particle/VFX authoring, multi-format asset import/export with material/texture dependency handling, and an integrated scripting/node-graph authoring interface. These should not be treated as finished merely because their C++ foundations compile.


## Diagnostics

The diagnostics foundation provides a bounded, thread-safe log buffer with severity, category and message filtering. It is suitable as the data source for the editor console; the interactive console UI remains a separate integration task.


## Skeleton retargeting

The portable animation foundation includes a validated, name-based skeleton mapping and local-pose retargeter. It applies source bind-pose deltas to matching target bones, preserves target-only bones at bind pose, reports unmatched bones, and rejects ambiguous names or invalid transforms. It is a baseline retargeting layer; limb-length correction, IK fitting, and an interactive retargeting editor remain separate work.


## Android procedural environment controls

The Android editor exposes procedural terrain generation from the Create menu and
the Properties panel. The generator accepts a square grid resolution (8–128),
grid spacing (0.1–5), height amplitude (0–20), noise frequency (0.01–2), and a
non-negative deterministic seed. Inputs are validated in both the Java UI and
the native JNI boundary before geometry is created. The default preset remains
25 × 25 with 0.5 spacing, 1.4 amplitude, 0.16 frequency, and seed 17.


## Android camera projection and lens

The viewport projection menu switches between perspective and orthographic views.
Camera lens settings expose vertical field of view, near/far clipping planes, and
orthographic view height. Both the Android UI and native bridge enforce bounded,
finite values before changing the active camera.


## Android procedural scene generator

The Android Create menu and Properties panel include a scene-layout generator.
It uses the engine's deterministic scene suggestion system to create bounded
primitive-based layouts for forest, city, space, and village prompts. Layout
count is limited to 32 and spacing is validated at the native boundary. This is
a procedural layout tool, not a cloud or machine-learning scene generator.


## Android viewport view presets

The viewport projection menu also provides Front, Back, Left, Right, Top, and
Bottom camera presets. Presets change the orbit camera orientation without
changing the current target or zoom distance.


## Android asset browser

The project asset browser includes live text filtering by asset name or ID and
shows matching mesh vertex and face counts. OBJ import and selected-mesh export
remain available from the same panel.


## Android editor scripting console

The View menu includes a bounded command console backed by the engine ScriptingSystem. It supports scene creation, duplication, deletion, renaming and selection, lighting intensity, and particle preview controls. Each run is limited to 64 commands and 4096 bytes with a finite execution budget; it does not execute arbitrary shell, filesystem or network operations and is not a general-purpose language editor.


## Android hierarchy multi-selection

The scene hierarchy supports a multi-select mode that toggles multiple entities
into the native editor selection. A Clear action removes the active selection;
single-select behavior remains the default when multi-select mode is off.


The same viewport menu includes **Frame Selected**, which recenters the orbit
camera on the selected scene entity and adjusts the viewing distance using its
transform scale.


## Android hierarchy context actions

Long-pressing a scene hierarchy row opens Rename, Duplicate, Reparent, and
Delete actions. Reparent choices include the scene root and other scene nodes;
the native hierarchy bridge validates parent relationships and rejects cycles.


## Android group transforms

After selecting multiple entities in the scene hierarchy, use Group Transform to
apply translation, rotation (entered in degrees), and scale factors around the
active object, median point, or world origin. The native editor records the
operation in undo/redo history and rolls back failed writes.


## Android scene grouping

Use Group Selected on two or more sibling hierarchy objects to create an Empty
group under their shared parent. Long-press a group and choose Ungroup to move
its children back to the original parent. Native operations validate the
hierarchy and roll back partial reparenting failures.


## Android rigid-body simulation

The Properties panel can attach a rigid body to the selected scene object and
start or pause fixed-step physics simulation. Dynamic bodies use the selected
object's transform scale for AABB half-extents and collide with a static ground
plane. Simulation state is runtime-only and is reset when a project is loaded.

## On-device language model connection

The AI Assistant includes a local inference path that sends prompts only to
127.0.0.1:9931 using the OpenAI-compatible llama.cpp chat-completions API.
Start the local server in Termux with the GGUF model already on the device:

```sh
llama-server -m ~/NEXORA/models/nexora-model.gguf --host 127.0.0.1 --port 9931 -c 512 -t 2
```

The Android request runs asynchronously and response data is capped at 1 MiB.
The offline editor-action preview remains separate and allow-listed; generated
model text is never executed as an editor command. The app does not bundle
llama.cpp or a model file: the Termux server must be running on the same device.

## Linux desktop editor shell

The optional SDL2 desktop target provides a native Linux window, resizable
viewport, mouse orbit, wheel zoom, and quick Cube/Humanoid preview switching.
Build it with SDL2 development headers installed:

```sh
cmake -S . -B build-desktop -DCMAKE_BUILD_TYPE=Release -DCINEMATIC_BUILD_DESKTOP=ON
cmake --build build-desktop --target cinematic_desktop_editor --parallel 2
```

This is a desktop viewport shell, not yet a full parity editor: desktop scene
hierarchy, inspectors, node-graph panels, asset workflows and animation UI are
still outstanding.

## Android emulator smoke validation

Pull requests run an Android API 35 x86_64 emulator smoke test that installs and
launches the landscape editor Activity. The release APK continues to include
the ARMv7 ABI for the target phone. Emulator launch validation is not a
substitute for touch, thermal, memory and long-session testing on the physical
itel A631W.

## Mobile GPU volumetric weather

The Android GLES renderer now has a bounded view-ray volumetric fog pass with
wind-driven procedural density. It is disabled by default and exposes density,
wind direction and 0–8 raymarch steps in the VFX panel. The fixed eight-step
upper bound is intended to keep the cost predictable on mobile GPUs; it is a
screen-space volumetric atmosphere approximation, not a full 3D fluid solver.

## Physical Android device smoke test

A host-side ADB smoke script is provided for a connected Android phone:

```sh
bash tools/android_physical_device_smoke.sh path/to/CINEMATIC.apk
```

It installs the APK, launches the editor, checks that the process remains
alive and scans recent logcat output for fatal crashes. It does not simulate
touch interaction or certify thermal, memory, GPU-driver and long-session
behavior; those still require manual testing on the actual target phone.

## Procedural rig animation

The rig animation clip menu includes a one-second cyclic walk-cycle generator.
It creates skeletal tracks for the 11-bone stylized humanoid rig, including
opposed arm/leg swings, elbow bends and a small body bounce. The generated clip
is selected in the existing timeline clip workflow; it remains a procedural
starter animation rather than a learned motion-capture generator.


## Secure MCP editor bridge

The cross-platform MCP integration contract, session snapshot requirements, undoable operation flow, permission model, confirmation policy, and remaining implementation gaps are documented in [docs/MCP_EDITOR_BRIDGE.md](docs/MCP_EDITOR_BRIDGE.md). This document is a design contract; it does not imply that the MCP transport or editor bridge is already implemented.
