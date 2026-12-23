# Technical Architecture & Engine Subsystems

This document provides an in-depth technical analysis of the 2D Physics Engine's architecture, memory layout, live code hot-reloading pipeline, render command buffer, continuous collision detection, and mathematical foundations.

---

## Table of Contents

- [Architectural Design & Philosophy](#architectural-design--philosophy)
  - [Decoupled Platform / Logic Boundary](#decoupled-platform--logic-boundary)
  - [Architecture Flow Diagram](#architecture-flow-diagram)
  - [Zero-Dependency Game Core](#zero-dependency-game-core)
- [Memory Management Architecture](#memory-management-architecture)
  - [Permanent Storage (256 MB)](#permanent-storage-256-mb)
  - [Transient Storage (64 MB)](#transient-storage-64-mb)
  - [Linear Bump Allocation (`memory_arena`)](#linear-bump-allocation-memory_arena)
  - [Visual Memory Map](#visual-memory-map)
- [Live Code Hot-Reloading Pipeline](#live-code-hot-reloading-pipeline)
  - [Hot-Reload Cycle](#hot-reload-cycle)
  - [DLL Shadow Copying (`game_temp.dll`)](#dll-shadow-copying-game_tempdll)
  - [Lock File Synchronization (`lock.tmp`)](#lock-file-synchronization-locktmp)
- [Render Command Buffer Pipeline](#render-command-buffer-pipeline)
  - [Decoupled Command Queue](#decoupled-command-queue)
  - [Command Types & Protocol](#command-types--protocol)
  - [Platform Execution Backend](#platform-execution-backend)
- [Core Physics & Simulation Subsystems](#core-physics--simulation-subsystems)
  - [Math & Linear Algebra](#math--linear-algebra)
  - [2D Rigid Body Physics](#2d-rigid-body-physics)
  - [Collision Pipeline (Broadphase & SAT Narrowphase)](#collision-pipeline-broadphase--sat-narrowphase)
  - [Impulse Resolution & Friction](#impulse-resolution--friction)
  - [Body Activation & Sleeping System](#body-activation--sleeping-system)
  - [Camera & Coordinate Projection](#camera--coordinate-projection)
    - [`simple_camera` State & Initialization](#simple_camera-state--initialization)
    - [Frame-by-Frame Camera Walkthrough](#frame-by-frame-camera-walkthrough)
    - [Coordinate Math (`WorldToScreen` & `GetRelativeWorldPosition`)](#coordinate-math-worldtoscreen--getrelativeworldposition)
    - [Panning & Cursor-Anchored Zoom (`PanCamera` & `ZoomCamera`)](#panning--cursor-anchored-zoom-pancamera--zoomcamera)
    - [Visibility & Camera-Relative Culling (`IsVisible` & `DeleteOutofReachPhysicsBodies`)](#visibility--camera-relative-culling-isvisible--deleteoutofreachphysicsbodies)
- [Portable SIMD & SoA Architecture](#portable-simd--soa-architecture)
  - [Cross-Platform `f32x4` & `u8x16` Abstraction (`code/simd.h`)](#cross-platform-f32x4--u8x16-abstraction-codesimdh)
  - [SoA Kinematics & Box Vertices](#soa-kinematics--box-vertices)
  - [4-Wide Broadphase & `MoveMask` Filtering](#4-wide-broadphase--movemask-filtering)
  - [Alignment Strategy (`alignof` vs. Unaligned Loads)](#alignment-strategy-alignof-vs-unaligned-loads)
- [Telemetry & Performance Profiling Subsystem](#telemetry--performance-profiling-subsystem)
  - [Compile-Time Indexing via `__COUNTER__`](#compile-time-indexing-via-__counter__)
  - [Zero-Branch Hardware Timing (`__rdtsc`)](#zero-branch-hardware-timing-__rdtsc)
  - [Data-Oriented Cache Line Efficiency](#data-oriented-cache-line-efficiency)
  - [Cross-DLL Hot-Reload Publishing](#cross-dll-hot-reload-publishing)
  - [Cycle Accounting & Telemetry Metrics](#cycle-accounting--telemetry-metrics)
- [Automated Testing Framework](#automated-testing-framework)
  - [Test Architecture](#test-architecture)
  - [Detailed Test Modules](#detailed-test-modules)
  - [Test Execution & Summary Output](#test-execution--summary-output)
- [Build Pipeline & Tooling Integration](#build-pipeline--tooling-integration)
  - [Windows Build Pipeline (MSVC & 4coder)](#windows-build-pipeline-msvc--4coder)
  - [Linux Build Pipeline & Qt Creator Integration](#linux-build-pipeline--qt-creator-integration)
  - [RAD Debugger Integration](#rad-debugger-integration)

---

## Architectural Design & Philosophy

The engine is engineered around three core principles: **absolute mechanical transparency**, **zero frame-time allocations**, and **instantaneous developer iteration**.

```
+-----------------------------------------------------------------------------------+
|                                 PLATFORM HOST                                     |
|                       (code/sdl_main.cpp -> Game.exe)                             |
|  - Windowing & Event Pump (SDL2)        - Static Memory Allocation (320 MB)       |
|  - Clock & High-Res Timer               - DLL Hot-Reload Manager                  |
|  - Render Command Execution Backend     - Base Path Resolution (SDL_GetBasePath)  |
+-----------------------------------------------------------------------------------+
                                         |
                       Platform Contract (code/game_platform.h)
                     [ game_memory | game_input | game_render_commands ]
                                         |
                                         v
+-----------------------------------------------------------------------------------+
|                                 GAME SIMULATION                                   |
|                         (code/game.cpp -> game.dll)                               |
|  - 2D Rigid Body Dynamics               - Linear Memory Arenas                    |
|  - SAT Collision Detection & Manifolds  - Camera Transformation                   |
|  - Continuous Impulse Resolution        - Render Command Queue Generation         |
+-----------------------------------------------------------------------------------+
```

### Decoupled Platform / Logic Boundary
Rather than compiling the platform layer, renderer, and game logic into a monolithic executable, the project splits strictly into two distinct modules communicating through a pure C ABI ([`code/game_platform.h`](code/game_platform.h)):

1. **Platform Host Executable (`Game.exe` / `Game`)**:
   - Implemented in [`code/sdl_main.cpp`](code/sdl_main.cpp).
   - Responsible for operating system interactions: window creation, input event polling, audio, high-precision timing, DLL loading/unloading, and graphics presentation.
   - Owns the continuous 320 MB memory block in RAM for the entire duration of the process.

2. **Game Simulation Shared Library (`game.dll` / `game.so`)**:
   - Implemented in [`code/game.cpp`](code/game.cpp).
   - Contains pure simulation logic: physics world stepping, rigid body integration, collision resolution, camera tracking, and scene updating.
   - Exposes a single public entry point:
     ```cpp
     GAME_UPDATE_AND_RENDER(GameUpdateAndRender);
     ```

### Architecture Flow Diagram

<p align="center">
  <img src="assets/diagrams/architecture_pipeline.jpg" alt="Decoupled Architecture Pipeline" width="850"/>
</p>

```mermaid
sequenceDiagram
    autonumber
    participant Host as Platform Host (Game.exe)
    participant Memory as Pre-allocated RAM (320 MB)
    participant DLL as Game Logic (game.dll)
    participant GPU as Platform Backend (SDL2 / GL)

    Note over Host: Startup & Memory Reservation
    Host->>Memory: calloc(1, 320 MB) [256 MB Perm + 64 MB Trans]
    Host->>Host: Load game.dll as game_temp.dll

    loop Every Frame (60+ FPS)
        Host->>Host: Poll SDL Events -> Fill game_input
        Host->>Memory: Rewind Transient Storage (RenderCommands offset = 0)
        Host->>DLL: GameUpdateAndRender(&Memory, &Input, &RenderCommands)
        Note over DLL: Step physics, integrate forces, SAT collision, generate render queue
        DLL->>Memory: Write render commands into TransientStorage buffer
        DLL-->>Host: Return
        Host->>GPU: ExecuteRenderCommands(&RenderCommands)
        Host->>GPU: SDL_RenderPresent()
        
        opt DLL Modified on Disk
            Host->>Host: Check write time & lock.tmp
            Host->>Host: Unload old DLL -> Copy game.dll to game_temp.dll -> Load new DLL
            Note over Host,DLL: Hot reload completed! PermanentStorage intact!
        end
    end
```

### Zero-Dependency Game Core
The game library (`game.dll`) does not link against SDL2, Win32, or OpenGL. It compiles as a standalone compilation unit with zero platform headers. All system services (inputs, frame deltas, render buffers, and RAM) are passed in explicitly as pointers by the platform host.

---

## Memory Management Architecture

The engine rejects runtime `malloc`, `free`, `new`, and `delete` in the simulation loop. Instead, the platform host pre-allocates a single contiguous memory block at initialization and slices it into two fixed regions ([`code/sdl_main.cpp`](code/sdl_main.cpp)):

```cpp
uint64 PermanentStorageSize = Megabytes(256);
uint64 TransientStorageSize = Megabytes(64);
uint64 TotalSize = PermanentStorageSize + TransientStorageSize; // 320 MB

void* MemoryBlock = calloc(1, TotalSize);

game_memory Memory = {};
Memory.PermanentStorageSize = PermanentStorageSize;
Memory.PermanentStorage     = MemoryBlock;
Memory.TransientStorageSize = TransientStorageSize;
Memory.TransientStorage     = (uint8*)MemoryBlock + PermanentStorageSize;
Memory.IsInitialized        = false;
```

### Permanent Storage (256 MB)
- **Lifetime**: Entire duration of the application process. Persists across DLL live reloads.
- **Contents**:
  - `game_state` structure sitting at byte 0.
  - Linear `memory_arena` (`WorldArena`) managing rigid bodies (`MAX_BODIES = 4096`), contact pairs (`MAX_CONTACT_PAIRS = 100000`), collision manifolds, and entity color buffers.
- **Initialization Guard**: Initialized only once when `Memory->IsInitialized == false`. When a new DLL is loaded, `Memory->IsInitialized` remains `true`, allowing the new code to seamlessly continue simulating existing entity states without resetting.

### Transient Storage (64 MB)
- **Lifetime**: Exactly one frame.
- **Contents**: Scratchpad memory, per-frame mathematical caches, and the primary **Render Command Buffer** (`game_render_commands`).
- **Reset Frequency**: At the start of every frame, the buffer offset is reset to `0`. Allocations within the frame are effectively free (costing only a pointer addition), and deallocation is a single assignment (`CurrentBufferSize = 0`).

### Linear Bump Allocation (`memory_arena`)
*Files: [`code/memory.h`](code/memory.h), [`code/memory.cpp`](code/memory.cpp)*

All persistent structures are allocated through bump allocators:
- `PushStruct(Arena, type)` / `PushArray(Arena, Count, type)`: Allocates and zeros memory aligned to `MAX(DEFAULT_ALIGNMENT, alignof(type))` (at least 16 bytes on 64-bit, automatically honoring `alignas(16)` on SIMD types like `physics_body2D`).
- `TempMemoryArenaBegin` / `TempMemoryArenaEnd`: Scoped sub-arenas that restore previous allocation watermarks for local scratch tasks.

### Visual Memory Map

<p align="center">
  <img src="assets/diagrams/memory_arena_layout.jpg" alt="Contiguous 320 MB Memory Arena Layout" width="850"/>
</p>

```
Total Allocation: 320 MB (One Contiguous calloc in Game.exe Address Space)
+-------------------------------------------------------------------+-----------------------------------+
|                    Permanent Storage (256 MB)                     |      Transient Storage (64 MB)    |
+-------------------+-----------------------------------------------+-----------------------------------+
| struct game_state | WorldArena:                                   | Render Command Buffer (4 MB)      |
| - Camera state    | - Bodies (4,096 * sizeof(physics_body2D))     | - Clear commands                  |
| - BodyColors ptr  | - SoA AABBs (4 * 4,096 * sizeof(real32))      | - Quad vertex buffers             |
| - World pointer   | - ContactPairs (100,000 * contact_pair)       | - Circle packets                  |
| - Settings/flags  | - CollisionManifolds (100,000 * manifold)     | - Text draw requests              |
|                   | - ContactPoints (100,000 * vec2)              | Scratch space (60 MB)             |
|                   | - Static platform definitions                 |                                   |
+-------------------+-----------------------------------------------+-----------------------------------+
^                                                                   ^
Memory.PermanentStorage                                             Memory.TransientStorage
```

---

## Live Code Hot-Reloading Pipeline

The architecture supports modifying gameplay and physics code in `code/game.cpp`, recompiling, and seeing the changes take effect in the running application **within milliseconds without restarting the window or losing entity state**.

```mermaid
flowchart TD
    A["Developer edits code/game.cpp"] --> B["Run misc/build.bat game"]
    B --> C["1. Create lock.tmp"]
    C --> D["2. cl.exe compiles game.dll with unique PDB"]
    D --> E["3. Delete lock.tmp"]
    
    subgraph Host ["Game.exe Main Loop"]
        F["Check GetFileLastWriteTime(game.dll)"] --> G{"Write time changed?"}
        G -- Yes --> H{"Does lock.tmp exist?"}
        H -- Yes --> I["Wait (compiler is still linking)"]
        H -- No --> J["Unload current DLL (SDL_UnloadObject)"]
        J --> K["Copy game.dll -> game_temp.dll"]
        K --> L["Load game_temp.dll (SDL_LoadObject)"]
        L --> M["Resolve GameUpdateAndRender function pointer"]
        M --> N["Resume simulation with intact PermanentStorage"]
        G -- No --> O["Continue normal frame execution"]
    end

    E -. Signals completion .-> H
```

### Hot-Reload Cycle
1. **Timestamp Polling**: The host calls `GetFileLastWriteTime(SourceDLLPath)` every frame.
2. **Lock File Protection**: Before invoking the compiler, `misc\build.bat` writes `lock.tmp`. The host checks for the presence of `lock.tmp` before attempting to reload, preventing it from reading partially written DLLs.
3. **PDB Randomization**: Windows debuggers lock `.pdb` files during active execution. To prevent MSVC linker collisions (`LNK1104`), `build.bat` generates randomized PDB names per compilation:
   ```cmd
   set DLL_PDB_NAME=game_%RANDOM%.pdb
   cl ... /PDB:%DLL_PDB_NAME% /EXPORT:GameUpdateAndRender /OUT:game.dll
   ```

### DLL Shadow Copying (`game_temp.dll`)
Because Windows places a file-execution lock on any loaded DLL, `Game.exe` never loads `game.dll` directly. Instead:
1. `Game.exe` copies `game.dll` to `game_temp.dll`.
2. It loads `game_temp.dll` via `SDL_LoadObject`.
3. When the developer recompiles, MSVC can freely overwrite `game.dll` on disk without locking errors.

---

## Render Command Buffer Pipeline

Rendering is decoupled from game simulation using the **Render Command Buffer** pattern ([`code/game_platform.h`](code/game_platform.h)):

```
[ game.dll ]
     |
     | PushClear(), PushQuad(), PushCircle(), PushText()
     v
[ game_render_commands Buffer in Transient Storage ]
     |
     | Passed back across the module boundary
     v
[ Game.exe: ExecuteRenderCommands() ]
     |
     | SDL_RenderGeometry(), SDL_RenderDrawLineF(), TTF_RenderText_Blended()
     v
[ Screen Presentation ]
```

### Decoupled Command Queue
`game.dll` has no knowledge of SDL, OpenGL, or Direct3D. It simply appends structured command headers into `RenderCommands.BufferBase`:

```cpp
struct game_render_commands
{
    uint32 Width;
    uint32 Height;
    uint32 MaxBufferSize;
    uint32 CurrentBufferSize;
    uint8* BufferBase;
    uint32 CommandCount;
};
```

### Command Types & Protocol
Every command starts with a `render_command_header` describing its payload:

| Command Type | Data Structure | Purpose |
| :--- | :--- | :--- |
| `RenderCommand_Clear` | `render_command_clear` | Clears viewport to normalized RGBA color |
| `RenderCommand_Quad` | `render_command_quad` | 4 world/screen vertices with fill color, outline color, and border flag |
| `RenderCommand_Circle` | `render_command_circle` | Center point, radius, orientation line, fill, and outline |
| `RenderCommand_Line` | `render_command_line` | Start and end points with color |
| `RenderCommand_Text` | `render_command_text` | Screen position, string buffer, font size, and color |

### Platform Execution Backend
In [`code/sdl_main.cpp`](code/sdl_main.cpp), `ExecuteRenderCommands()` iterates through `Commands->BufferBase` from offset `0` to `CurrentBufferSize`:
- **Quads**: Emitted via `SDL_RenderGeometry` with an indexed triangle list `{0, 1, 3, 1, 2, 3}`, followed by `SDL_RenderDrawLineF` for perimeter outlines.
- **Circles**: Rendered using Bresenham midpoint rasterization algorithms for filled bodies and orientation indicators.
- **Text**: Rendered using SDL_ttf (`TTF_RenderText_Blended`) into textures cached and presented per frame.

---

## Core Physics & Simulation Subsystems

### Math & Linear Algebra
*Files: [`code/simple_math.h`](code/simple_math.h), [`code/simd.h`](code/simd.h), [`code/transform_2d.h`](code/transform_2d.h), [`code/transform_2d.cpp`](code/transform_2d.cpp)*

- **Vectors (`vec2`, `vec3`, `vec4`)**: Anonymous union components supporting `.xyzw`, `.rgba`, and array indexing `.E[]`. Complete arithmetic operator overloads, dot product (`Dot`), perp-dot product (`Cross`), and safe normalization (`NormalizeOrZero`). `vec4` scaling and inner products (`Inner`) execute via `f32x4` SIMD operations (`F32x4LoadUnaligned` / `F32x4StoreUnaligned`).
- **Epsilon Real Comparisons (`REAL_EPSILON`)**: Tolerance-aware floating-point comparisons (`Equals`, `CompareReal`, `RealLessThan`, `RealLessThanOrEqual`, `RealGreaterThan`, `RealGreaterThanOrEqual`) prevent exact-equality precision glitches in SAT axis selection and contact detection.
- **2D Affine Transforms (`transform2D`)**: Caches coordinate positions alongside precomputed $\cos\theta$ and $\sin\theta$ for fast trigonometric rotation and translation without redundant transcendental calls.
- **Matrix 4x4 (`mat4x4`)**: Full row-major affine transformations, translations, rotations, perspective projections, and SIMD-accelerated matrix-vector (`mat4x4 * vec4`), matrix-scalar (`mat4x4 * real32`), and matrix-addition (`mat4x4 + mat4x4`) operators.
- **Entropy**: Hardware-seeded random number generation using CPU intrinsic `_rdseed32_step` (`RandomUnilateral`, `RandomBilateral`).

### 2D Rigid Body Physics
*Files: [`code/physics_body_2d.h`](code/physics_body_2d.h), [`code/physics_body_2d.cpp`](code/physics_body_2d.cpp), [`code/physics_2d.h`](code/physics_2d.h), [`code/config.h`](code/config.h)*

- **Supported Primitives**: Circles (`CIRCLE`) and Oriented Bounding Boxes (`BOX`), including rotating kinematic static bodies (e.g., central propellers with nonzero `AngularVelocity` and `IsStatic = true`).
- **SoA Kinematics & Box Geometry**:
  - Per-body kinematics (`PosX`, `PosY`, `VelX`, `VelY`, `ForceX`, `ForceY`, `InvMass`, `Angle`, `AngularVelocity`, `Awake`) and AABBs (`AabbMinX`, `AabbMinY`, `AabbMaxX`, `AabbMaxY`) live in contiguous 16-byte-aligned arrays inside `physics_world2D`.
  - Boxes store local and transformed corners in 16-byte-aligned planar arrays (`Vx[4]`, `Vy[4]`, `TransformedX[4]`, `TransformedY[4]`), enabling single-load 4-vertex transforms (`UpdateTransformedVerticesSIMD`) and horizontal min/max AABB extraction (`GetAABBFromPhysicsBodySIMD`).
- **Mass & Inertia**: Automatically derives mass, moment of inertia ($I$), inverse mass ($1/M$), and inverse inertia ($1/I$) from shape dimensions and density (`IsPhysicsBodyValid`).
- **Material & Sleep State**: Stores restitution ($e \in [0, 1]$), static friction ($\mu_s$), dynamic friction ($\mu_k$), dirty flags (`TransformUpdateRequired`, `AabbUpdateRequired`), and sleep tracking (`IsStatic`, `IsCollided`, `IsSleeping`, `SleepTimer`).

### Collision Pipeline (Broadphase & SAT Narrowphase)
*Files: [`code/collision_2d.h`](code/collision_2d.h), [`code/collision_2d.cpp`](code/collision_2d.cpp)*

<p align="center">
  <img src="assets/diagrams/collision_sat_impulse.jpg" alt="Broadphase, SAT Narrowphase, and Impulse Solver" width="850"/>
</p>

1. **Broadphase (`CollisionResolutionBroadPhaseSIMD`)**:
   - First syncs any dirty body AABBs (`AabbUpdateRequired == true`) in a single $O(N)$ pass directly into `physics_world2D`'s SoA buffers (`AabbMinX`, `AabbMinY`, `AabbMaxX`, `AabbMaxY`).
   - Evaluates `BodyA` against 4 `BodyB` candidates simultaneously (`j += 4`) using `F32x4CmpGt` + `F32x4And` + `F32x4MoveMask`, pushing candidate `contact_pair` records only for set mask bits (with a scalar tail loop for the remaining $0\text{--}3$ bodies).
   - Skips `(Static, Static)` pairs and inactive pairs (`(Static with AngVel == 0 || Sleeping)` vs `(Static with AngVel == 0 || Sleeping)`), while still testing rotating static propellers against sleeping dynamic bodies.
2. **Narrowphase (Separating Axis Theorem & Positional Correction)**:
   - **Circle vs. Circle**: Centroid distance tests with penetration depth calculation.
   - **Box vs. Box**: Evaluates 4 candidate normal axes (2 unique edge normals per OBB) using `ProjectBoxVerticesSIMD` to project all 4 box vertices onto each axis in parallel.
   - **Circle vs. Box**: Evaluates box face normals via `ProjectBoxVerticesSIMD` plus the axis to the closest polygon vertex (`FindClosestVertexOnPolygon` using `f32x4` squared distances).
   - **Mass-Weighted Slop Positional Correction**: Corrects `MAX(OutDepth - PenetrationSlop, 0.0f) * PenetrationCorrectionPercent` (`Slop = 0.01f`, `Percent = 0.8f`) proportionally to `InvMassA` / `InvMassB` and marks moved bodies dirty before contact generation.
3. **Contact Manifold Generation**: Computes contact points (`FindContactPointsSIMD`, `FindClosestPointAgainstBoxEdgesSIMD`, `FindContactPointsBoxesSIMD`, `FindContactPointsCircleAndPolygonSIMD`), storing up to 2 points for flat box edges using a `0.001f` squared-distance tie tolerance.

### Impulse Resolution & Friction
Collisions are resolved through sequential impulse formulation (`ResolveCollisionWithRotation`):
- **Normal Impulse**: Calculates restitution impulse $j$ (disabling restitution below `RestingContactVelocityThreshold = 35.0f`) taking into account linear inertia and moment of inertia:
  $$j = \frac{-(1 + e)(v_{\text{rel}} \cdot n)}{M_A^{-1} + M_B^{-1} + \frac{(r_A \times n)^2}{I_A} + \frac{(r_B \times n)^2}{I_B}}$$
- **Friction Impulse**: Tangential Coulomb friction impulses computed along `Tangent`, clamped by static friction ($\le j \cdot \mu_s$) or scaled by dynamic friction ($\pm j \cdot \mu_k$) preserving the sliding direction sign.
- **Adaptive Substepping & Solver Passes (`UpdatePhysicsWorld2d`)**: Dynamically computes `CollisionSubsteps` from maximum active body/blade tip speed (`TargetPixelsPerSubstep = 4.0f`, clamped between `MinCollisionSubsteps = 4` and load-based caps `64 / 24 / 8`) and runs `SolverIterations` (`8` or `4` under high load) sequential impulse passes per substep.

### Body Activation & Sleeping System
*Files: [`code/physics_body_2d.h`](code/physics_body_2d.h), [`code/physics_2d.h`](code/physics_2d.h), [`code/physics_body_2d.cpp`](code/physics_body_2d.cpp), [`code/collision_2d.cpp`](code/collision_2d.cpp), [`code/game.cpp`](code/game.cpp), [`code/config.h`](code/config.h)*

<p align="center">
  <img src="assets/diagrams/sleep_wake_system.jpg" alt="Body Activation, Sleeping State Machine, and Cascading Wake" width="850"/>
</p>

To eliminate resting micro-jitter and avoid wasting CPU cycles integrating or narrowphase-testing settled piles, every dynamic body participates in an activation/sleep state machine backed by both an AoS state (`IsSleeping`, `SleepTimer`, `IsCollided`) and a branchless 4-wide SIMD SoA mask (`World->Awake[i]`):

```mermaid
stateDiagram-v2
    [*] --> Awake : "Spawned dynamic body (Awake = 1.0f)"
    Awake --> Awake : "Moving fast, spinning, or no contact (SleepTimer = 0)"
    Awake --> Sleeping : "IsCollided && Speed <= 3 px/s && |AngVel| <= 0.05 rad/s for >= 0.6s"
    Sleeping --> Awake : "Impact above Wake thresholds, rotating static hit, or connected neighbor wake"
```

1. **Initialization & `World->Awake` Mask**:
   - Newly spawned dynamic bodies start awake (`IsSleeping = false`, `SleepTimer = 0.0f`, `World->Awake[i] = 1.0f`).
   - Static bodies have `World->Awake[i] = 0.0f` and `InvMass[i] = 0.0f`.
   - Keeping `World->Awake` separate from `World->InvMass` preserves each sleeping body's real mass/inertia so incoming collisions compute accurate momentum transfer as soon as the body wakes.
2. **Branchless SIMD Integration (`IntegratePhysicsWorld2dSIMD`)**:
   - Loads `f32x4 Awake = F32x4Load(&World->Awake[i])` alongside `InvMass`, forces, velocities, positions, and angles.
   - Computes `ActiveInvM = InvMass * Awake` and applies gentle damping (`LinearDamping = 0.02f`, `AngularDamping = 0.05f`), masking linear velocity to `0.0f` when `Awake == 0.0f`.
   - Uses `EffectiveAngDamp = (1 - Awake) + AngularDamp * Awake` so awake dynamic bodies damp angular speed while rotating static propellers (`Awake == 0.0f`, `IsStatic == true`) keep their exact `AngularVelocity` and advance `Angle += AngVel * dt` every substep.
3. **Going to Sleep (`UpdatePhysicsWorldSleepState`)**:
   - At the start of each frame (`UpdatePhysicsWorld2d`), `Body->IsCollided` is cleared once across all bodies so contact during *any* substep counts for that frame.
   - After all substeps complete, `UpdatePhysicsWorldSleepState` checks each awake dynamic body:
     - Only bodies currently in contact (`Body->IsCollided == true`) accumulate `Body->SleepTimer += ClampedDt` (preventing bodies from freezing at the apex of a mid-air arc).
     - Requires `Speed <= SleepLinearThreshold` (`3.0f px/s`) and `|AngularVelocity| <= SleepAngularThreshold` (`0.05f rad/s`) continuously for `TimeToSleep` (`0.6f` seconds).
     - Once triggered, `Body->IsSleeping = true`, `World->Awake[i] = 0.0f`, and `VelX`, `VelY`, `AngularVelocity`, `ForceX`, `ForceY` are zeroed.
   - Sleeping dynamic bodies are skipped when computing `MaxSpeed` and when resetting `TransformUpdateRequired` / `AabbUpdateRequired` per substep.
4. **Broadphase Filtering & Wake Triggers**:
   - **Broadphase (`CollisionResolutionBroadPhaseSIMD`)**: Marks a body inactive if `Body->IsSleeping` or `(Body->IsStatic && Equals(World->AngularVelocity[i], 0.0f))`, skipping inactive-vs-inactive pairs while still testing awake bodies and spinning static propellers against sleeping bodies.
   - **Direct Wake (`WakeBody`)**: Restores `IsSleeping = false`, `SleepTimer = 0.0f`, `World->Awake[i] = 1.0f`, and sets `TransformUpdateRequired = true` and `AabbUpdateRequired = true`. Triggered in `CollisionResolutionNarrowPhase` when:
     - An awake dynamic body hits a sleeping body with `OutDepth > WakePenetrationThreshold` (`0.05f`) or relative speed `> WakeLinearThreshold` (`5.0f px/s`).
     - A rotating static body (`AngularVelocity != 0.0f`) hits any sleeping body.
   - **Cascading Stack Wake (`WakeConnectedSleepingBodies`)**: Uses a zero-allocation 256-entry stack BFS queue over AABBs padded by `WakeAabbPadding` (`2.0f px`) so waking or culling (`DeleteOutofReachPhysicsBodies`) a supporting body wakes any stacked sleeping bodies resting on top of it.
5. **Visual Debug Overlay (`Left Alt`)**:
   - Toggling `HighlightActiveBodies` (`Left Alt`) outlines active dynamic bodies (`!IsStatic && !IsSleeping`) in **green** (`GREEN`), sleeping/static bodies in **gray** (`GRAY`), and prints the live `Active` body count in the HUD.

### Camera & Coordinate Projection
*Files: [`code/camera.h`](code/camera.h), [`code/camera.cpp`](code/camera.cpp), [`code/game.cpp`](code/game.cpp), [`code/config.h`](code/config.h)*

<p align="center">
  <img src="assets/diagrams/camera_projection.jpg" alt="2D Camera Projection, Cursor-Anchored Zoom, and Boundary Culling" width="850"/>
</p>

The camera is a 2D orthographic center-anchored viewport (`simple_camera`) that maps between world-space physics coordinates and window-space pixel coordinates without allocating memory or mutating physics state.

#### `simple_camera` State & Initialization
Defined in [`code/camera.h`](code/camera.h#L6-L18) and initialized once in `InitGameState` ([`code/game.cpp`](code/game.cpp#L175-L181)):

| Field | Initial Value | Purpose |
| :--- | :--- | :--- |
| `Position` | `(WindowWidth * 0.5f, WindowHeight * 0.5f)` = `(650, 500)` | World-space point locked to the **center** of the screen. |
| `Width`, `Height` | `EngineConfig::WindowWidth` (`1300`), `EngineConfig::WindowHeight` (`1000`) | Viewport dimensions in screen pixels. |
| `Zoom` | `CameraConfig::DefaultZoom` (`1.0f`) | World-to-screen scale factor (`pixels per world unit`). |
| `MinZoom`, `MaxZoom` | `CameraConfig::MinZoom` (`1.0f`), `CameraConfig::MaxZoom` (`10.0f`) | Inclusive zoom bounds enforced after every wheel step. |
| `Pan` | `0.0f` | Reserved scalar field (panning updates `Position` directly). |

#### Frame-by-Frame Camera Walkthrough

```mermaid
flowchart LR
    A["SDL Events<br/>(MousePos, MouseRel, Wheel)"] --> B["HandleInput<br/>PanCamera & ZoomCamera"]
    B --> C["GetRelativeWorldPosition<br/>(Screen Cursor -> World Spawn Pos)"]
    C --> D["UpdatePhysicsWorld2d<br/>(Simulates in World Space)"]
    D --> E["DeleteOutofReachPhysicsBodies<br/>(Culls outside Camera +/- 1000 px)"]
    E --> F["GameUpdateAndRender<br/>WorldToScreen & ScaledRadius -> Render Queue"]
```

1. **Host Input Collection ([`code/sdl_main.cpp`](code/sdl_main.cpp#L506-L548))**: Each frame reads absolute `MousePos`, accumulates relative pointer movement `MouseRel` (`SDL_MOUSEMOTION`), accumulates vertical scroll `MouseWheelDelta` (`SDL_MOUSEWHEEL`), and tracks right mouse button state (`MouseButtons[1]`).
2. **Camera Controls (`HandleInput` in [`code/game.cpp`](code/game.cpp#L293-L315))**:
   - If right mouse button is held (`Input->MouseButtons[1].EndedDown`), calls `PanCamera(&GameState->Camera, Input->MouseRel.x, Input->MouseRel.y)`.
   - If `Input->MouseWheelDelta != 0`, calls `ZoomCamera(&GameState->Camera, Input->MousePos.x, Input->MousePos.y, Input->MouseWheelDelta)`.
   - Converts the current cursor coordinates into world space via `GetRelativeWorldPosition` so left-click / `C` / `B` spawns bodies directly under the cursor regardless of pan or zoom.
3. **World Simulation & Boundary Culling**: Physics runs purely in world coordinates; afterward `DeleteOutofReachPhysicsBodies` removes dynamic bodies that travel too far outside the camera's `MinZoom` region.
4. **Render Projection (`GameUpdateAndRender` in [`code/game.cpp`](code/game.cpp#L405-L428))**:
   - **Boxes**: Each of the 4 transformed world corners (`TransformedX[v]`, `TransformedY[v]`) passes through `WorldToScreen` and is queued via `PushQuad`.
   - **Circles**: Center `Pos` passes through `WorldToScreen`, and radius is scaled linearly (`ScaledRadius = Body->Radius * GameState->Camera.Zoom`) before calling `PushCircle`.

#### Coordinate Math (`WorldToScreen` & `GetRelativeWorldPosition`)
Screen `(0, 0)` is the top-left of the window, so `(Width * 0.5f, Height * 0.5f)` is the screen center where `Camera->Position` projects:

- **Forward Projection (`WorldToScreen`, [`code/camera.cpp`](code/camera.cpp#L24-L31))**:
  $$\text{Screen} = (\text{World} - \text{Position}) \cdot \text{Zoom} + \left(\frac{\text{Width}}{2}, \frac{\text{Height}}{2}\right)$$
  1. Subtract `Cam->Position` to get coordinates relative to the camera center in world units.
  2. Multiply by `Cam->Zoom` to scale world units into screen pixels.
  3. Add `(Cam->Width * 0.5f, Cam->Height * 0.5f)` to shift the origin from screen center back to top-left.

- **Inverse Projection (`GetRelativeWorldPosition`, [`code/camera.cpp`](code/camera.cpp#L33-L43))**:
  $$\text{Offset} = \text{Screen} - \left(\frac{\text{Width}}{2}, \frac{\text{Height}}{2}\right), \qquad \text{World} = \text{Position} + \frac{\text{Offset}}{\text{Zoom}}$$
  Reverses the three steps in opposite order so clicking anywhere on a zoomed/panned screen maps back to the exact world point.

#### Panning & Cursor-Anchored Zoom (`PanCamera` & `ZoomCamera`)
- **Zoom-Invariant Panning (`PanCamera`, [`code/camera.cpp`](code/camera.cpp#L45-L52))**:
  $$\text{Position}_{\text{new}} = \text{Position}_{\text{old}} - \frac{(\Delta x_{\text{mouse}}, \Delta y_{\text{mouse}})}{\text{Zoom}}$$
  - Subtracting the delta drags the world *with* the cursor (moving the mouse right shifts the camera left so world geometry moves right on screen).
  - Dividing by `Zoom` converts screen pixel deltas into world units so 1 pixel of mouse drag always moves the world by 1 screen pixel at any zoom level.

- **Cursor-Anchored Exponential Zoom (`ZoomCamera`, [`code/camera.cpp`](code/camera.cpp#L54-L74))**:
  Rather than zooming around the screen center (which shifts whatever the user is pointing at away from the cursor), `ZoomCamera` locks the world point under `(ZoomXPos, ZoomYPos)` in place in four steps:
  1. Compute cursor offset from screen center: `Offset = (ZoomXPos - Width / 2, ZoomYPos - Height / 2)`.
  2. Sample the world point currently under the cursor *before* zooming: `WorldBefore = Position + Offset / Zoom`.
  3. Apply exponential zoom using `CameraConfig::ZoomStepFactor` (`1.1f`): `Zoom *= 1.1f` when `ZoomWeight > 0`, otherwise `Zoom /= 1.1f`, then clamp `Zoom` to `[MinZoom, MaxZoom]`.
  4. Re-anchor `Position` so `WorldBefore` projects back to the exact same screen `Offset` under the new `Zoom`:
     $$\text{Position}_{\text{new}} = \text{WorldBefore} - \frac{\text{Offset}}{\text{Zoom}_{\text{new}}}$$

#### Visibility & Camera-Relative Culling (`IsVisible` & `DeleteOutofReachPhysicsBodies`)
- **`IsVisible` ([`code/camera.cpp`](code/camera.cpp#L2-L22))**: Helper performing an axis-aligned overlap check between an object's bounding rectangle (`ObjectX/Y ± ObjectWidth/Height / 2`) and the camera's minimum-zoom viewport (`Width / MinZoom` × `Height / MinZoom` centered at `Position`).
- **`DeleteOutofReachPhysicsBodies` ([`code/game.cpp`](code/game.cpp#L109-L162))**:
  - Uses `EngineConfig::WindowWidth / MinZoom` and `EngineConfig::WindowHeight / MinZoom` centered at `Camera.Position`, expanded on all four sides by `PhysicsConfig::CullPaddingMargin` (`1000.0f` px).
  - Anchoring bounds to `MinZoom` + a `1000.0f` margin prevents dynamic bodies from being deleted just because the user zoomed in or panned a short distance away.
  - Any dynamic body whose `AABB` (`GetAABBFromPhysicsBodySIMD`) lies strictly outside `[BoundLeft, BoundRight] × [BoundTop, BoundBottom]` wakes adjacent stacked bodies (`WakeConnectedSleepingBodies`) and is removed in $O(1)$ via swap-and-pop across `Bodies`, SoA kinematics (`PosX..Awake`), `AabbMinX..AabbMaxY`, and `BodyColors`.

---

## Portable SIMD & SoA Architecture

*Files: [`code/simd.h`](code/simd.h), [`code/memory.cpp`](code/memory.cpp), [`code/physics_body_2d.h`](code/physics_body_2d.h), [`code/physics_body_2d.cpp`](code/physics_body_2d.cpp), [`code/collision_2d.cpp`](code/collision_2d.cpp)*

<p align="center">
  <img src="assets/diagrams/soa_simd_layout.jpg" alt="AoS vs SoA Kinematics and Per-Box Planar Corner SIMD Layout" width="850"/>
</p>

### Cross-Platform `f32x4` & `u8x16` Abstraction (`code/simd.h`)
Rather than tying simulation or arena memory code directly to x86 intrinsics, `code/simd.h` provides pure primitive register types—`f32x4` (4×32-bit float) and `u8x16` (16×8-bit byte)—with three compile-time backends:
- **x86 / x64 (`ENGINE_SIMD_SSE2`)**: Maps `f32x4` to `__m128` and `u8x16` to `__m128i` (`<emmintrin.h>`) using native SSE2 operations (`_mm_add_ps`, `_mm_mul_ps`, `_mm_cmpgt_ps`, `_mm_cmpeq_ps`, `_mm_movemask_ps`, `_mm_loadu_si128`, `_mm_storeu_si128`).
- **ARM64 (`ENGINE_SIMD_NEON`)**: Maps `f32x4` to `float32x4_t` and `u8x16` to `uint8x16_t` (`<arm_neon.h>`) using NEON instructions (`vaddq_f32`, `vmulq_f32`, `vcgtq_f32`, `vceqq_f32`, `vminvq_f32`, `vmaxvq_f32`, `vld1q_u8`, `vst1q_u8`) and emulates `F32x4MoveMask`.
- **Fallback**: Standard C++ `union f32x4` / `struct u8x16` loops for unsupported targets.

### SoA Kinematics & Box Vertices
- **World-Level Kinematics (`physics_world2D`)**: `IntegratePhysicsWorld2dSIMD` processes 4 bodies per iteration over contiguous `PosX`, `PosY`, `VelX`, `VelY`, `ForceX`, `ForceY`, `InvMass`, `Angle`, `AngularVelocity`, and `Awake` arrays without striding across `physics_body2D`.
- **Per-Box Corners (`physics_body2D`)**: Storing `Vx[4]` and `Vy[4]` separately lets `UpdateTransformedVerticesSIMD` load all 4 X and Y coordinates in two instructions and transform every corner of a box simultaneously:
  $$T_x = \cos\theta \cdot V_x - \sin\theta \cdot V_y + P_x, \qquad T_y = \sin\theta \cdot V_x + \cos\theta \cdot V_y + P_y$$
  The same planar `TransformedX[4]` / `TransformedY[4]` layout feeds `GetAABBFromPhysicsBodySIMD`, `ProjectBoxVerticesSIMD`, `FindClosestVertexOnPolygon`, and `FindClosestPointAgainstBoxEdgesSIMD` with zero repacking.

### 4-Wide Broadphase & `MoveMask` Filtering
Inside `CollisionResolutionBroadPhaseSIMD`:
1. `BodyA`'s bounds are broadcast across 4 lanes (`F32x4Set1`).
2. `BodyB[j .. j+3]` bounds are loaded from `AabbMinX..AabbMaxY` via `F32x4LoadUnaligned`.
3. All 4 overlap tests evaluate branchlessly into `0xFFFFFFFF` / `0x00000000` lane masks, compressed by `F32x4MoveMask` into a 4-bit integer `Mask`.
4. When `Mask == 0` (the common non-colliding case), all 4 pairs are skipped at once; otherwise `FirstSetBitIndex(Mask)` (`_BitScanForward` / `__builtin_ctz`) and `Mask &= (Mask - 1)` iterate only over the colliding indices (filtering out static/inactive pairs).

### Alignment Strategy (`alignof` vs. Unaligned Loads)
- **Aligned (`F32x4Load` / `F32x4Store`)**: Used for `physics_body2D::Vx`, `Vy`, `TransformedX`, `TransformedY` (`alignas(16)`) and `physics_world2D` SoA kinematics arrays allocated via `PushArray` (`MAX(DEFAULT_ALIGNMENT, alignof(type))`).
- **Unaligned (`F32x4LoadUnaligned` / `F32x4StoreUnaligned` / `U8x16LoadUnaligned` / `U8x16StoreUnaligned`)**: Used in broadphase inner loops (`&MaxX[j]` where `j = i + 1` shifts by 1 each iteration), `vec4` / `mat4x4` math (where 4-byte `render_command_header` offsets command fields), and `ZeroSize` / `MemoryCopy` in `code/memory.cpp`.

---

## Telemetry & Performance Profiling Subsystem

*Files: [`code/performance.h`](code/performance.h), [`code/game_platform.h`](code/game_platform.h), [`code/game.cpp`](code/game.cpp)*

To achieve real-time insight into the physics simulation, narrowphase collision iterations, and rendering bottlenecks, the engine incorporates an ultra-low-overhead, hardware-accurate profiling system inspired by *Handmade Hero*.

```
+---------------------------------------------------------------------------------------------------------+
|                                    COMPILE-TIME / ZERO-OVERHEAD PROFILER                                |
+---------------------------------------------------------------------------------------------------------+
|  1. Compile-Time Slot Assignment:                                                                       |
|     TIMED_BLOCK(PhysicsUpdate);  --> Baked into immediate constant index [DebugRecordArray + 0]         |
|     TIMED_BLOCK(BroadPhase);     --> Baked into immediate constant index [DebugRecordArray + 32]        |
|                                                                                                         |
|  2. RAII Algebraic Cycle Accumulation:                                                                  |
|     Entry  (Constructor) :  Record->CycleCount -= __rdtsc(); Record->HitCount++;                       |
|     Exit   (Destructor)  :  Record->CycleCount += __rdtsc();                                            |
|                                                                                                         |
|  3. Data-Oriented Layout (32-byte struct):                                                              |
|     [ BlockName (8B) | FileName (8B) | LineNumber (4B) | HitCount (4B) | CycleCount (8B) ]              |
|     ==> Exactly 2 records per 64-byte L1 CPU Cache Line. Zero cache line pollution.                     |
|                                                                                                         |
|  4. Cross-DLL Hot-Reload Publishing:                                                                    |
|     At bottom of GameUpdateAndRender:                                                                   |
|     Memory->DebugRecordCount = ARRAY_COUNT(DebugRecordArray);                                           |
|     Memory->DebugRecords     = DebugRecordArray;                                                        |
+---------------------------------------------------------------------------------------------------------+
```

### Compile-Time Indexing via `__COUNTER__`

Traditional game engine profilers rely on runtime hash tables, string lookups, or dynamic registration functions (`RegisterCounter()`). In tight loops (such as broadphase pair checks running thousands of times per frame), dynamic registration exhibits severe architectural flaws:
1. **Hidden Guard Check Overhead**: C++ `static uint32 Index = RegisterCounter(...)` generates a hidden thread-safe static guard variable (`$TSS0`). The CPU must execute an extra branch check on **every single entry** to verify initialization, degrading CPU branch prediction.
2. **Startup & Lookup Churn**: Looping or hashing strings at startup or on scope entry pollutes L1/L2 data caches.

By contrast, the engine utilizes the compiler intrinsic `__COUNTER__`:
```cpp
#define TIMED_BLOCK__(BlockName, Line) timed_block TimedBlock##Line(__COUNTER__, #BlockName, __FILE__, Line)
#define TIMED_BLOCK_(BlockName, Line)  TIMED_BLOCK__(BlockName, Line)
#define TIMED_BLOCK(BlockName)         TIMED_BLOCK_(BlockName, __LINE__)
#define TIMED_FUNCTION()               TIMED_BLOCK(__FUNCTION__)
```
Each macro invocation expands `__COUNTER__` into an integer literal ($0, 1, 2, \dots$), resolving slot indices **100% at compile time**. At the bottom of [`code/game.cpp`](code/game.cpp), the array is sized exactly to the number of counters used:
```cpp
debug_record DebugRecordArray[__COUNTER__];
```
In machine code, indexing resolves to a single direct register-displacement calculation:
```asm
lea rax, [DebugRecordArray + 32]   ; Direct offset - zero branches, zero runtime math
```

### Zero-Branch Hardware Timing (`__rdtsc`)

Timers reliant on OS kernel calls (e.g. `clock_gettime`, `GetSystemTime`, or even `SDL_GetPerformanceCounter`) consume hundreds of CPU cycles per invocation. 

The engine instead samples the CPU's internal Time-Stamp Counter via `__rdtsc()`, which executes in $\sim 15\text{ cycles}$. Rather than storing a `StartCycle` on the stack inside each `timed_block` instance, elapsed cycles are accumulated algebraically:
$$\Delta C = C_{\text{exit}} - C_{\text{entry}} \implies C_{\text{total}} \leftarrow C_{\text{total}} - C_{\text{entry}} + C_{\text{exit}}$$

```cpp
struct timed_block
{
    debug_record* Record;

    timed_block(uint32 Counter, const char* BlockName, const char* FileName, uint32 LineNumber)
    {
        Record = DebugRecordArray + Counter;
        Record->BlockName  = BlockName;
        Record->FileName   = FileName;
        Record->LineNumber = LineNumber;
        Record->CycleCount -= __rdtsc();
        Record->HitCount++;
    }

    ~timed_block()
    {
        Record->CycleCount += __rdtsc();
    }
};
```
This reduces the stack footprint of a `timed_block` RAII scope to **just a single 8-byte pointer**.

### Data-Oriented Cache Line Efficiency

Modern x64 CPUs fetch data into L1/L2 caches in **64-byte cache lines**. The `debug_record` structure is explicitly packed to 32 bytes:

```cpp
struct debug_record
{
    const char* BlockName;  // 8 bytes (Cold metadata)
    const char* FileName;   // 8 bytes (Cold metadata)
    uint32 LineNumber;      // 4 bytes (Cold metadata)
    uint32 HitCount;        // 4 bytes (Hot telemetry)
    uint64 CycleCount;      // 8 bytes (Hot telemetry)
};                          // Total: 32 bytes
```

**Cache Advantages:**
- **Exact Power-of-Two Packing**: Exactly two `debug_record` instances fit within a single 64-byte L1 cache line.
- **Locality**: Writing `BlockName` and updating `CycleCount` touches bytes within the exact same cache line, preventing supplementary memory bus transactions.

### Cross-DLL Hot-Reload Publishing

Because `game.dll` and `Game.exe` compile as separate binary modules, `DebugRecordArray` lives in `game.dll`'s static data segment.

Instead of writing DLL export functions or complex cross-process IPC:
1. [`code/game_platform.h`](code/game_platform.h) defines the contract on `game_memory`:
   ```cpp
   struct game_memory
   {
       // ...
       uint32 DebugRecordCount;
       debug_record* DebugRecords;
   };
   ```
2. At the end of `GameUpdateAndRender`, `game.dll` publishes its array pointer and size to `Memory`:
   ```cpp
   Memory->DebugRecordCount = (uint32)ARRAY_COUNT(DebugRecordArray);
   Memory->DebugRecords     = DebugRecordArray;
   ```
3. When `game.dll` is hot-reloaded, Windows remaps the new DLL to a new virtual address space and `__COUNTER__` can change dynamically. On the very next frame, `GameUpdateAndRender` points `Memory->DebugRecords` directly to the new array with zero stale pointer bugs or registration tables.

### Cycle Accounting & Telemetry Metrics

The on-screen HUD renders real-time cycle telemetry alongside FPS:

| Metric | Code Representation | Description |
| :--- | :--- | :--- |
| **Cycles (`cy`)** | `Record->CycleCount` | Raw hardware clock ticks executed by the CPU. |
| **Mega-Cycles (`Mcy`)** | `CycleCount / 1,000,000` | Human-readable unit ($10^6\text{ cycles}$). |
| **Hit Count (`hits`)** | `Record->HitCount` | Invocations within the active frame. |
| **Cycles / Hit (`cy/hit`)** | `CycleCount / HitCount` | Average algorithmic cost per call. Pinpoints algorithmic inefficiency vs loop frequency. |

#### Empirical Reference Scale (at $\sim 3.0\text{ GHz}$ CPU Clock):
- **$60\text{ FPS Frame Budget}$ ($16.6\text{ ms}$)**: $\approx 50,000,000\text{ cycles}$ ($50\text{ Mcy}$).
- **$1\text{ millisecond}$ ($1.0\text{ ms}$)**: $\approx 3,000,000\text{ cycles}$ ($3\text{ Mcy}$).
- **$1\text{ microsecond}$ ($1.0\text{ }\mu\text{s}$)**: $\approx 3,000\text{ cycles}$.

---

## Automated Testing Framework

*Files: [`code/all_tests.cpp`](code/all_tests.cpp), [`code/simple_math_tests.cpp`](code/simple_math_tests.cpp)*

The engine features an independent, self-contained automated test suite verifying floating-point edge cases, algebraic laws, and geometry:

```cmd
misc\test.bat    :: Windows MSVC
./misc/test.sh   :: Linux GCC/Clang
```

### Detailed Test Modules

| Module | What It Tests | Key Scenarios |
| :--- | :--- | :--- |
| **Scalars** | Arithmetic, rounding, clamping, sRGB | Negative zero, boundary round half-up, negative `Floor`, `CompareReal` / `RealLessThan*` / `RealGreaterThan*`, epsilon comparisons, piecewise `LinearTosRGB`. |
| **Trigonometry** | Radian trig & series expansions | Cardinal angles ($0, \pi/4, \pi/2, \pi, 2\pi$), negative angle symmetries, Pythagorean identity ($\sin^2\theta + \cos^2\theta = 1$). |
| **Vectors** | 2D, 3D, and 4D vector algebra | Union aliasing (`.xyzw`, `.rgba`, `.E[]`), dot/cross products, Euclidean distances, zero-vector normalization (`NormalizeOrZero`), `Lerp`. |
| **Matrices** | 4x4 matrix transforms | Identity, diagonal scaling, column translation, matrix multiplication associativity $(A \cdot B) \cdot v == A \cdot (B \cdot v)$, transpose involution $(M^T)^T == M$. |
| **Colors** | 32-bit color packing & unpacking | `RGBAPack4x8` and `RGBAUnpack4x8` round-trip fidelity, endian-specific `BGRAPack4x8`. |
| **Transforms** | 2D affine transformation | `CreateTransform2D` trig caching, composite rotation and translation. |
| **Random** | Hardware entropy generation | `_rdseed32_step` range integrity across $[0, 1]$ and $[-1, 1]$. |
| **Memory** | SIMD arena zeroing & copying | `ZeroSize` and `MemoryCopy` across sizes `0..133`, unaligned offsets, guard-byte preservation, and overlapping forward shifts (`Dest > Source`). |

### Test Execution & Summary Output

```
================================================================================
                               TEST RUN SUMMARY                                 
================================================================================
 Suite / Module             Passed     Failed      Total       Pass %
--------------------------------------------------------------------------------
 Scalars                        87          0         87      100.00%
 Trig                           31          0         31      100.00%
 Vectors                       144          0        144      100.00%
 Matrices                      107          0        107      100.00%
 Colors                         23          0         23      100.00%
 Transforms                     24          0         24      100.00%
 Random                        204          0        204      100.00%
 Memory                         79          0         79      100.00%
--------------------------------------------------------------------------------
 Tests Pass Percentage:                                                 100.00%
 Total Tests:               699 Passed, 0 Failed, 699 Total
 Suites Pass Percentage:                                                100.00%
 Total Suites:              8 Passed, 0 Failed, 8 Total
================================================================================
 RESULT: ALL TESTS PASSED
================================================================================
```

---

## Build Pipeline & Tooling Integration

### Windows Build Pipeline (MSVC & 4coder)

The Windows build is managed via [`misc\build.bat`](misc/build.bat):

1. **Compilation Flags**:
   `-std:c++20 -nologo -O2 -Gm- -GR- -EHa- -W4 -WX -Zi -FC`
   - Optimization enabled (`-O2`) so `code/simd.h` helpers inline cleanly into direct SSE2 instructions.
   - Strict warnings-as-errors (`-W4 -WX`).
   - Exceptions and RTTI disabled (`-EHa- -GR-`) for minimal binary footprint.
   - `-FC` emits full absolute paths for direct error jumping in 4coder.
2. **Selective Targets**:
   - **`misc\build.bat`**: Full build (compiles `game.dll` and `Game.exe`).
   - **`misc\build.bat game`**: **Hot-reload compilation**. Compiles only `game.dll`, leaving the running `Game.exe` alone and allowing instant live reload.
3. **4coder Integration**:
   - Project configuration defined in [`project.4coder`](project.4coder).
   - Press **`F1`** to compile, **`F5`** to run, and **`F2`** to debug.

### Linux Build Pipeline & Qt Creator Integration

Managed via [`misc/build.sh`](misc/build.sh):
- Compiles with GCC/Clang (`-std=c++20 -Wall -Wextra -Werror -g3`).
- **Automatic IDE Generation**: Programmatically generates a complete Qt Creator project (`.creator`, `.files`, `.includes`, `.cxxflags`, `.creator.user`) on every build. Run `./misc/debug.sh` to launch Qt Creator with GDB attached instantly.

### RAD Debugger Integration

- Configured with [`misc/game.rdbg`](misc/game.rdbg).
- Run [`misc\debug.bat`](misc/debug.bat) to launch [RAD Debugger](https://github.com/EpicGamesExt/rad-debugger) (`raddbg`) attached to `.\build\Game.exe`.
