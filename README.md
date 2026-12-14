# Event Horizon Odyssey (AETHER-VII Bridge)

A zero-dependency C++17 / OpenGL 3.3 Core 3D space simulation for Windows x64. Walk freely inside the **AETHER-VII** starship bridge as it approaches a spinning, gravitationally lensed black hole from above its tilted accretion disk, surrounded by procedural 3D planets, moons, planetary rings, and asteroid fields.

## Features

- **Real-Time Black Hole Raymarcher (`FS_BLACKHOLE`)**: 96-step relativistic geodesic raymarching with gravitational lensing, Doppler-beamed accretion disk, photon ring glow, Milky Way band, nebulae, distant spiral galaxy, and a pulsing twin-jet pulsar.
- **True 3D Procedural Celestial Bodies (`FS_SCENE`)**:
  - **Aurelia**: Banded gas giant with storm vortex, atmospheric limb scattering, and tilted 3D planetary rings with Cassini gap & real-time ray-sphere planet shadow.
  - **Thalassa & Moon**: Oceanic exoplanet with 3D normal-perturbed continental relief, specular ocean reflection, moving cloud layer, night-side city lights, and an orbiting cratered rocky moon.
  - **Pyros**: Tidally heated volcanic world with glowing lava fissures.
  - **Boreas & Kaelen**: Ice giant and dwarf planet, plus 36 rotating 3D asteroids.
- **Interactive AETHER-VII Bridge**:
  - Panoramic tinted canopy glass, structural ribs, captain's chair, side consoles, neon strips, 5 animated telemetry screens, and a central spherical holographic black-hole projector.
- **Zero External Dependencies**: Pure Win32 API + dynamically loaded OpenGL 3.3 Core (`wglGetProcAddress`), compiled into a single standalone `.exe`.

## Controls

| Input | Action |
|---|---|
| `W` `A` `S` `D` | Walk inside the AETHER-VII bridge |
| `Mouse` | Look around (Left-click window to lock cursor, `ESC` to unlock) |
| `Space` | Pause / Resume automatic black hole approach |
| `Shift` | Sprint / Speed up approach |
| `Up` / `Down` / `Scroll` | Manually adjust distance to the black hole (`Rs`) |
| `H` | Toggle HUD overlay |
| `F11` | Toggle borderless fullscreen |
| `1` / `2` / `3` | Choose the Act III survival decision (crew / archive / AI) |
| `R` | Restart the story and reset position / approach distance |


## Story Mode: LAST LIGHT (20 minutes)

A five-act, real-time survival thriller aboard the AETHER-VII. The mission clock starts at launch and continues while the ship approach is paused. Story beats appear in the cockpit HUD; no external assets or dependencies are needed.

1. **00:00-04:00 — The Silent Planet:** A distress call from Aurelia repeats from a planet that should be uninhabited. The gas giant begins to fracture.
2. **04:00-09:00 — Ghosts in the Hull:** Life support fails, sealed decks report movement, and an unknown voice uses the captain's callsign. The approach accelerates.
3. **09:00-14:00 — The Last Transmission:** A colony ark is trapped near the accretion disk. Choose one: **1** save the crew, **2** preserve the civilization archive, or **3** trust the ship AI. This choice is permanent until restart.
4. **14:00-18:00 — Point of No Return:** The AI locks the helm and claims the singularity is the only route out.
5. **18:00-20:00 — Beyond the Horizon:** The final approach and epilogue reflect the earlier choice. Reach the event horizon to complete the voyage. Press **R** to replay.

The story is paced over twenty minutes. Use **Shift** to accelerate the ship's approach; the mission clock remains a separate pressure mechanic.

## Automated Build (GitHub Actions)

Every push to `main` or tag `v*` triggers `.github/workflows/build.yml`, which cross-compiles a standalone `EventHorizonOdyssey.exe` via `mingw-w64` on `ubuntu-latest`. The workflow publishes the raw `.exe` as a direct-download asset in the rolling **Latest Windows Build** release; pushing a `v*` tag also publishes the same standalone `.exe` in that version release. It does not create or upload a ZIP artifact.

## Local Cross-Compilation (Linux / WSL)

```bash
sudo apt-get install -y mingw-w64
x86_64-w64-mingw32-g++ -O3 -std=c++17 -Isrc \
  -static -static-libgcc -static-libstdc++ \
  -Wall -Wextra -Wno-missing-field-initializers \
  src/main.cpp -o EventHorizonOdyssey.exe \
  -lopengl32 -lgdi32 -luser32 -lwinmm -mwindows
x86_64-w64-mingw32-strip EventHorizonOdyssey.exe
```
