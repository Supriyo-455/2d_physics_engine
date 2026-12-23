# 2D Physics Engine

A lightweight, high-performance 2D rigid-body physics engine and live-coding environment built from scratch in C++20 and SDL2. 

Designed with a data-oriented, decoupled architecture inspired by *Handmade Hero*, the project features sub-second DLL live code hot-reloading, dual-tier linear memory arena management (Permanent and Transient storage), a hardware-agnostic render command queue, zero frame-time dynamic allocations, and dual-domain compile-time hardware profiling.

<p align="center">
  <img src="assets/demo.png" alt="2D Physics Engine Demo" width="850"/>
</p>

---

## Key Features

- **Live Code Hot-Reloading**: Modify gameplay and simulation logic in [`code/game.cpp`](code/game.cpp), recompile in sub-seconds (`misc\build.bat game`), and witness live state preservation in the running window without restarting the host process.
- **Zero Runtime Allocations**: No `malloc`, `free`, `new`, or `delete` during the simulation loop. Memory is allocated once upfront (256 MB Permanent Storage + 64 MB Transient Storage) and partitioned via linear bump arenas ([`memory_arena`](code/memory.h)) with SIMD-accelerated zeroing and copying ([`code/memory.cpp`](code/memory.cpp)).
- **Decoupled Platform Architecture**: Pure simulation logic compiles into a zero-dependency shared library (`game.dll` / `game.so`), interfacing with the platform host (`Game.exe` / `Game`) through a clean, unified C ABI contract in [`code/game_platform.h`](code/game_platform.h).
- **Centralized Configuration ([`code/config.h`](code/config.h))**: Grouped `inline constexpr` constants for engine/window sizing, physics parameters, adaptive solver limits, camera bounds, and scene/spawn defaults.
- **Continuous 2D Rigid Body Dynamics**:
  - **Primitives**: Circles and Oriented Bounding Boxes (OBB) with exact mass and moment of inertia derivations, including rotating kinematic static propellers.
  - **Integration & Sleeping**: 4-wide SoA SIMD kinematic integration (`IntegratePhysicsWorld2dSIMD`) with damping, resting-body sleep detection (`Awake` mask), and connected stack wake propagation (`WakeConnectedSleepingBodies`).
  - **Broadphase**: 4-wide SIMD (`f32x4`) Axis-Aligned Bounding Box (AABB) pruning over SoA bounds (`AabbMinX`, `AabbMinY`, `AabbMaxX`, `AabbMaxY`) directly populated by `GetAABBFromPhysicsBodySIMD`, skipping static/sleeping pairs while keeping rotating static bodies active.
  - **Narrowphase**: **Separating Axis Theorem (SAT)** with 4-lane SIMD box projection (`ProjectBoxVerticesSIMD`), parallel 4-vertex OBB transforms (`UpdateTransformedVerticesSIMD`), SIMD circle/box contact search (`FindClosestPointAgainstBoxEdgesSIMD`, `FindClosestVertexOnPolygon`), and mass-weighted slop positional correction.
  - **Adaptive Solver & Impulse Resolution**: Dynamic substepping (`CollisionSubsteps`) and sequential impulse solver passes (`SolverIterations`) accounting for restitution, angular inertia, and Coulomb friction.
  - **Entity Boundary Culling**: $O(1)$ swap-and-pop out-of-reach body removal (`DeleteOutofReachPhysicsBodies`) with a `1000.0f` viewport margin around `MinZoom` camera bounds.
- **Portable SIMD Abstraction ([`code/simd.h`](code/simd.h))**: Cross-platform `f32x4` and `u8x16` primitive layers targeting **x86/x64 (SSE2)**, **ARM64 (NEON)**, and a scalar fallback—powering integration, broadphase pruning, OBB vertex transforms, SAT projections, contact search, `vec4`/`mat4x4` ops, and arena memory zero/copy.
- **Decoupled Render Command Queue**: Simulation outputs hardware-agnostic draw commands (`PushClear`, `PushQuad`, `PushBox`, `PushCircle`, `PushLine`, `PushText`) into a linear byte buffer consumed by the platform renderer.
- **Dual-Domain Hardware Profiling**: Compile-time cycle profiler (`TIMED_BLOCK`, `TIMED_FUNCTION`) utilizing `__COUNTER__` and `__rdtsc()` for zero-branch, sub-nanosecond telemetry. Supports cycling between **Host/Platform Profiler** (magenta) and **Game/Physics Profiler** (yellow) without symbol collision.
- **Automated Test Suite**: Comprehensive test harness with **699 tests across 8 modules** covering scalars (including epsilon real comparisons), trigonometry, 2D/3D/4D vectors, 4x4 matrices, colors, transforms, random distributions, and SIMD memory operations with 100% pass verification.

> [!NOTE]
> For detailed architectural diagrams, memory layouts, hot-reloading internals, and collision mathematics, see **[`TECHNICAL_DETAILS.md`](TECHNICAL_DETAILS.md)**.

---

## Quick Start

### Windows (MSVC)

Prerequisites: Visual Studio 2022/2026 with C++ Desktop development tools.

1. Open the **x64 Native Tools Command Prompt for VS** (or run `misc\shell.bat`).
2. **Build the engine**:
   ```cmd
   misc\build.bat
   ```
3. **Run the engine**:
   ```cmd
   misc\run.bat
   ```
4. **Hot-reload while running**:
   Tweak values in [`code/game.cpp`](code/game.cpp) and recompile only the simulation DLL:
   ```cmd
   misc\build.bat game
   ```
5. **Run test suite**:
   ```cmd
   misc\test.bat
   ```

### Linux (GCC / Clang)

Prerequisites: GCC 11+ or Clang 13+ with C++20 support and SDL2 development libraries.

```bash
# Install dependencies (Debian/Ubuntu)
sudo apt-get install libsdl2-dev libsdl2-ttf-dev libsdl2-image-dev libgl1-mesa-dev

# Build & Run
chmod +x misc/*.sh
./misc/build.sh
./misc/run.sh

# Live recompile game logic while running
./misc/build.sh game

# Run tests
./misc/test.sh
```

---

## Interactive Controls

| Control | Action |
| :--- | :--- |
| **`Left Mouse Button`** or **`C`** | Spawn a dynamic circle at mouse cursor position |
| **`B`** | Spawn a dynamic box (OBB) at mouse cursor position |
| **`R`** | Reset scene (clears dynamic bodies, retains static platforms and propellers) |
| **`Space`** | Toggle wireframe rendering mode |
| **`Left Alt`** | Toggle active-body highlight (awake dynamic bodies outlined in green; sleeping/static in gray) |
| **`Left Ctrl`** | Cycle profiler modes (`None` &rarr; `Host Profiler` &rarr; `Game Profiler`) |
| **`Right Mouse Button` + Drag** | Pan camera viewport across the world |
| **`Mouse Wheel`** | Zoom camera viewport in and out (clamped to zoom bounds) |
| **`Escape`** | Exit the application |

---

## Profiling Modes

The engine features runtime-switchable compile-time hardware profiling via `Left Ctrl`:

```mermaid
stateDiagram-v2
    [*] --> NO_PROFILING : Default
    NO_PROFILING --> HOST_PROFILE : Left Ctrl
    HOST_PROFILE --> GAME_PROFILE : Left Ctrl
    GAME_PROFILE --> NO_PROFILING : Left Ctrl
```

- **Off (`NO_PROFILING`)**: Clean viewport with minimal HUD (FPS, Body count, Active body count, Zoom level).
- **Host Profiler (`HOST_PROFILE`)**: Visualizes CPU cycle expenditure and hit counts across platform systems in `sdl_main.cpp`. In Pink Color.
- **Game Profiler (`GAME_PROFILE`)**: Visualizes granular cycle consumption across physics sub-stepping, collision narrowphase, and camera transformations in `game.cpp`. In Yellow Color.

---

## Project Structure

```
2d_physics_engine/
├── code/
│   ├── config.h            # Centralized EngineConfig, PhysicsConfig, SolverConfig, CameraConfig, SpawnConfig
│   ├── game_platform.h     # Platform contract (game_memory, game_input, render queue)
│   ├── game.h / game.cpp   # Simulation core, adaptive substeps, & state management (compiles to game.dll)
│   ├── sdl_main.cpp        # Platform host, SDL event loop, hot-reload manager (Game.exe)
│   ├── physics_2d.h        # Physics world container with SoA integration & AABB buffers
│   ├── physics_body_2d.h/cpp # Rigid bodies, inertia tensors, 16-byte OBB vertices, SoA SIMD integration & sleeping
│   ├── collision_2d.h/cpp  # 4-wide SIMD broadphase, SAT narrowphase, SIMD contact search, slop correction & solver
│   ├── simd.h              # Portable f32x4 & u8x16 SIMD wrapper (SSE2, ARM64 NEON, scalar fallback)
│   ├── simple_math.h       # Vector2/3/4, Matrix4x4, trig, epsilon real comparisons, & SIMD math ops
│   ├── transform_2d.h/cpp  # Affine transformations and vertex orientation helpers
│   ├── memory.h / cpp      # Linear bump memory arenas (Permanent & Transient) + u8x16 SIMD copy/zero
│   ├── camera.h / cpp      # Viewport pan, zoom, and world-to-screen projection
│   ├── performance.h       # Zero-branch hardware profiler (__COUNTER__ & __rdtsc)
│   ├── defines.h           # Base types, utility macros, assertions, and logging
│   ├── all_tests.cpp       # Unit test runner entry point & SIMD memory test suite
│   └── simple_math_tests.cpp # Automated math, comparison, vector, matrix, and transform tests
├── misc/
│   ├── build.bat / build.sh# Unified build scripts (Windows MSVC & Linux GCC)
│   ├── run.bat / run.sh    # Executable launchers
│   ├── test.bat / test.sh  # Automated test suite runners
│   ├── debug.bat / debug.sh# RAD Debugger and debugger launchers
│   ├── shell.bat / shell.sh# Development environment setup
│   └── game.rdbg           # RAD Debugger layout configuration
├── assets/                 # Fonts, textures, and shader assets
├── README.md               # Quick overview & getting started guide
└── TECHNICAL_DETAILS.md    # Deep dive into architecture, memory, & math subsystems
```

---

## Automated Test Suite

The engine includes a custom floating-point test framework with zero external dependencies:

```cmd
misc\test.bat
```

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

## Deep Dive & Documentation

For a complete breakdown of internal systems, mathematical derivations, and architecture, refer to **[`TECHNICAL_DETAILS.md`](TECHNICAL_DETAILS.md)**:
- **[Decoupled Platform Architecture](TECHNICAL_DETAILS.md#architectural-design--philosophy)** (C ABI boundary & Mermaid sequence diagrams)
- **[Dual-Tier Memory Model](TECHNICAL_DETAILS.md#memory-management-architecture)** (Permanent vs. Transient storage, memory layout)
- **[Live Code Hot-Reloading](TECHNICAL_DETAILS.md#live-code-hot-reloading-pipeline)** (PDB randomization, shadow copying, lock-file synchronization)
- **[Render Command Queue](TECHNICAL_DETAILS.md#render-command-buffer-pipeline)** (Hardware decoupling, command structures)
- **[Hardware Telemetry & Profiler](TECHNICAL_DETAILS.md#telemetry--performance-profiling-subsystem)** (Compile-time `__COUNTER__` indexing, cycle counting, hot-reload publishing)
- **[Physics & Collision Engine](TECHNICAL_DETAILS.md#core-physics--simulation-subsystems)** (SAT derivation, impulse formulas, friction)
- **[Portable SIMD & SoA Pipeline](TECHNICAL_DETAILS.md#portable-simd--soa-architecture)** (SSE2 / ARM64 NEON `f32x4` layer, SoA AABBs, bitmask broadphase)
- **[Testing & Tooling](TECHNICAL_DETAILS.md#automated-testing-framework)** (Test modules, 4coder, RAD Debugger, Qt Creator)
