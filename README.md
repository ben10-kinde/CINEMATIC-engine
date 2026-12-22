# CINEMATIC Engine 0.12.0

Character rigging and deformation foundation, built on 0.11.0.

## New in 0.12.0
- A procedural nine-bone humanoid skeleton with a parent-before-child hierarchy.
- Per-vertex skin influence data stored with mesh vertices.
- Automatic two-nearest-bone weight assignment with normalized weights.
- Bind-pose inverse matrices and pose skin-matrix integration.
- CPU mesh deformation using the existing linear-blend skinning core.
- A portable character-rig regression demo.

## Portable build
```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2
./build/cinematic_character_rig_demo
./build/cinematic_mesh_demo
./build/cinematic_skinning_demo
./build/cinematic_animation_demo
./build/cinematic_scene_demo
```

## Scope and limitations
This is a procedural rigging and CPU deformation foundation, not a finished character editor.
Automatic weights use a simple nearest-bone distance heuristic and are not artist-quality
weights; production characters need editable weight painting and better topology. CPU
skinning is implemented; GPU skinning, joint constraints, IK, quaternion animation,
rigging UI, and Android runtime validation are not included.
