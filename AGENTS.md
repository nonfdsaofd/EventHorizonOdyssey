# AGENTS.md — Technical Guide for AI Agents

This document summarizes the architecture, rendering pipeline, shader contract, and known pitfalls of **Event Horizon Odyssey** so any AI agent can inspect, modify, and build the project immediately.

## 1. Repository Layout

```text
.
├── .github/workflows/build.yml   # CI: GLSL reserved-word check + MinGW-w64 Win64 build + Release
├── src/
│   ├── main.cpp                  # Win32 window, WGL 3.3 Core init, input, 4-pass render loop
│   ├── shaders.h                 # All GLSL 330 core shaders (BlackHole, Scene, HUD)
│   ├── cockpit_mesh.h            # Procedural geometry (bridge, sphere, ring, asteroids) & 8x8 font
│   ├── gl_loader.h               # Minimal OpenGL 3.3 Core function pointer loader (no GLEW/GLAD)
│   └── math3d.h                  # Header-only Vec2, Vec3, Mat4 math
├── README.md
└── AGENTS.md
```

## 2. Design Constraints

- **Zero external libraries**: Do NOT add GLFW, SDL, GLEW, GLAD, GLM, or stb_image unless explicitly requested. Everything must compile with standard `mingw-w64` (`-lopengl32 -lgdi32 -luser32 -lwinmm -mwindows`) into a single statically linked `.exe`.
- **No external asset files**: All meshes, textures (including the 128x64 8x8 ASCII bitmap font), and planetary surfaces are procedurally generated in C++ or GLSL.

## 3. Rendering Pipeline (`src/main.cpp`)

Each frame executes 4 passes:

1. **Pass 1 — Black Hole & Deep Cosmos (`VS_BLACKHOLE` + `FS_BLACKHOLE`)**
   - Fullscreen triangle (`vaoEmpty`, depth test disabled).
   - Reconstructs world ray via `uInvViewProj` and `uCamWorldPos`.
   - Approaching from **above** the tilted accretion disk (`elevY = 1.6f + 0.24f * (distRs - 2.35f)`).
   - 96-step raymarching around Schwarzschild radius `rs = 1.0`, `rISCO = 1.75`, `rOuter = 9.2`.
   - Background (`sampleCosmos`) renders Milky Way band, nebulae, 3-layer starfield, spiral galaxy, and pulsar.

2. **Pass 2 — 3D Celestial Bodies (`VS_SCENE` + `FS_SCENE`, `zf = 500.0f`)**
   - Uses `vpSpace` (world-space camera `camWorld`).
   - Renders `gpuSphere` (32x48) and `gpuRing` (64-segment double-sided annulus) with `uMatOverride >= 0`:
     - `mat 9`: Ringed gas giant **Aurelia** + `mat 15` atmosphere + `mat 10` tilted ring (with ray-sphere shadow using `uPlanetCenter` & `uPlanetRadius`).
     - `mat 11`: Oceanic exoplanet **Thalassa** + `mat 15` atmosphere + `mat 12` orbiting moon.
     - `mat 13`: Tidally heated volcanic planet **Pyros** + `mat 15` atmosphere.
     - `mat 14`: Ice giant **Boreas** (+ `mat 15` atmosphere) and dwarf planet **Kaelen**.
     - `mat 8`: 36 rotating 3D asteroids.

3. **Pass 3 — AETHER-VII Bridge Interior (`VS_SCENE` + `FS_SCENE`, `zn = 0.05f, zf = 40.0f`)**
   - Clears depth buffer (`glClear(GL_DEPTH_BUFFER_BIT)`) so the bridge never clips against world-space planets.
   - Uses `vpShip` (ship-local camera `camPos`) and `uMatOverride = -1.0f` (uses per-vertex `aMatType`):
     - `mat 0`: Metallic hull, floor, ceiling ribs, chair, consoles.
     - `mat 2`: Emissive neon strips and holographic photon rings.
     - `mat 3..7`: 5 animated helm telemetry screens.
     - `mat 1`: Tinted panoramic canopy glass (rendered last with `GL_BLEND`, `glDepthMask(GL_FALSE)`).
   - Central holographic core (`gpuHolo`) is a **sphere** (`r = 0.085f`) + twin photon ring toruses floating above the central pedestal.

4. **Pass 4 — 2D HUD (`VS_HUD` + `FS_HUD`)**
   - Orthographic screen-space overlay (`AETHER-VII | DIST: %.2f Rs [APPROACH/PAUSED]`).

## 4. Known Pitfalls (Do Not Reintroduce)

1. **GLSL 330 Reserved Words**: Keywords like `active`, `input`, `output`, `filter`, `resource`, `common`, `half`, `fixed` cause runtime `Shader Compile Error` on strict Windows drivers (NVIDIA/Intel/AMD) even though MinGW compiles C++ cleanly. CI runs a Python reserved-word scanner on `src/shaders.h` before compiling.
2. **GLSL Function Overloading**: Never overload a function name with different return types across shaders.
3. **HUD Bitmap Font Alignment**: Keep `glPixelStorei(GL_UNPACK_ALIGNMENT, 1);` before uploading the 1-byte-per-pixel `128x64` `GL_RED` font texture, otherwise rows skew/blur.
4. **Cockpit Screen Z-Fighting / Clipping**: The 5 telemetry screens (`mat 3..7`) tilt slightly backward (`z` from `sz - 0.004f` to `sz - 0.018f`). Their backing bezel boxes must sit strictly behind them (`z = sz - 0.040f`, front face `sz - 0.025f`), otherwise the top half of each screen is clipped by the bezel.
5. **World-Space vs. Ship-Space**: Never put planets inside `FS_BLACKHOLE`'s skybox `sampleCosmos()` — they look like flat 2D stickers without parallax. Keep them as real 3D meshes in Pass 2.
