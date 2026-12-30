# SWGCG301 Graphics Project: Crystal Collector

A real-time graphics project written in **C++20** with **OpenGL 3.3 (core profile)**, **GLFW** and **GLAD**,
built for *SWGCG 301: Graphics and Multimedia* at Zewail City of Science and Technology.

The course project is split into three phases. Phase 3 turns the engine into a small 3D game,
**Crystal Collector**: walk around a night-time island and collect the glowing crystals before the time runs out.

## Status

| Phase | Goal | Status |
|---|---|---|
| 1 | Window, OpenGL context, shaders, 2D shapes, keyboard and mouse input | Done (`phase1_shapes`) |
| 2 | ECS engine: scene from a JSON file, assets, materials, forward renderer, camera, sky, post-processing | Done (on `master`) |
| 3 | Lighting, texture maps, 3D models, collision and a playable game | Done |

### Phase 3 tasks

"Planned for" is the member who was given the task in the Phase 3 workload. The H and R tasks were added to `master`
in Mohamed's commits.

| Task | Planned for | Where it is |
|---|---|---|
| N1, N2 Lit shader, three light types, five texture maps | Nour | `assets/shaders/lit.vert`, `lit.frag` |
| N3, N4 Texture maps, rock and tree models | Nour | `tools/make_phase3_assets.py`, `assets/` |
| N5 README | Nour | this file |
| H1 Light component | Hesham | `engine/components/light.*` |
| H2 Walking player | Hesham | `"walk"` in the Free Camera Controller |
| H3 Collision | Hesham | `engine/components/collider.*`, `engine/systems/collision-system.*` |
| H4 Dark edges when time is low | Hesham | `ForwardRenderer::setVignetteStrength`, used by the game system |
| H5 Collision and light tests | Hesham | `tests/game-test.cpp` |
| R1, R3 Lit material and default maps | Rahma | `LitMaterial` in `engine/material/material.*` |
| R2 Lights in the forward renderer | Rahma | `engine/renderer/forward-renderer.*` |
| R4, R5 Lighting tests, Phase 2 scenes checked again | Rahma | `tests/renderer-test.cpp`, `assets/scenes/test-lighting.json` |
| M1 Shared names | Mohamed | `docs/scene-format.md` |
| M2, M3 Collecting, timer, win and lose | Mohamed | `engine/components/collectible.*`, `engine/systems/game-system.*` |
| M4 Level, win and lose scenes | Mohamed | `assets/scenes/` |

## Project structure

```
main.cpp            the game (Phase 2 / 3): loads a scene and runs the systems
engine/             the engine library
  app/              application, game loop, input, config (config/app.json)
  ecs/              entities, components, transform, world
  components/       camera, mesh renderer, free camera controller, movement, light, collider, collectible
  systems/          free camera controller, movement, collision, game rules
  material/         materials and pipeline state
  renderer/         forward renderer
  shader/ texture/ mesh/ sky/   GPU wrappers, OBJ loading, the night sky
  common/ diagnostics/          error messages, OpenGL debug output, GPU leak counter
  asset-loader.*    keeps every loaded asset by name
assets/
  scenes/           JSON scene files (game level and test scenes)
  shaders/          GLSL shaders (tinted, textured, sky, lit)
  models/           OBJ models
  textures/         PNG textures and texture maps
config/app.json     default scene, window size, OpenGL debug on/off
shaders/            post-processing shaders
Rendering/          framebuffer and fullscreen triangle for post-processing
demos/              standalone test programs (nour_demo, nour_lighting_demo)
tests/              automatic tests (ecs_test, free_camera_controller_test, renderer_test, game_test)
tools/              make_phase3_assets.py (textures, models), make_text_textures.py (words in the scenes)
docs/               scene file format and renderer test notes
phase1/             the Phase 1 program (five 2D shapes)
vendor/             GLFW, GLAD, GLM, stb_image, tinyobjloader, nlohmann/json
CMakeLists.txt      build configuration
```

## Build and run

Requirements: CMake 3.10 or newer, a C++20 compiler, and a GPU/driver with OpenGL 3.3 support.

```bash
git clone https://github.com/mido151/SWGCG301-Graphics-Project.git
cd SWGCG301-Graphics-Project
cmake -B build
cmake --build build --config Release
```

The build copies `assets/`, `config/` and `shaders/` next to the game and the demos, and they move to their own
folder at startup, so you can run them from anywhere. `phase1_shapes` must be run from its output folder.

| Target | What it is |
|---|---|
| `SWGCG301-Graphics-Project` | The game. Give a scene file as the first argument to open another scene |
| `nour_lighting_demo` | Phase 3 lighting test: lit shader, five maps, rock and tree models |
| `nour_demo` | Phase 2 asset and sky test |
| `ecs_test`, `free_camera_controller_test`, `renderer_test`, `game_test` | Automatic tests; each ends with a pass / fail summary |
| `phase1_shapes` | The Phase 1 program |

The game and the demos accept `--frames N` (quit after N frames) and `--no-gl-debug`.

## Controls

### The game

| Input | Action |
|---|---|
| `W` `A` `S` `D` | Walk |
| Mouse | Look around |
| `Shift` | Run |
| Mouse wheel | Zoom |
| `Enter` | Play again (win and lose screens) |
| `F1` | Lock or free the mouse cursor |
| `F5` | Reload the scene file |
| `Esc` | Quit |

In the test scenes the camera flies: `Q` / `E` move down / up and the mouse is not locked at the start.

### `nour_lighting_demo`

| Input | Action |
|---|---|
| `1` | Directional light (the moon) on / off |
| `2` | Point light (the crystal glow) on / off |
| `3` | Spot light (the lantern) on / off |
| `Space` | Pause / resume the camera |
| `Esc` | Quit |

The window title shows which lights are on. With all three off you still see the faint ambient light and the
glowing crystals, because emission does not need any light.

### `phase1_shapes`

Keys `1` to `5` choose a shape (triangle, hexagon, star, heart, smiley face), the shape follows the mouse, `Esc` quits.

## How to play

1. You stand on a small island at night. The moon, your lantern and the glowing crystals light the scene.
2. Walk with `W` `A` `S` `D` and look with the mouse. Trees and rocks block your way.
3. Walk into a crystal to collect it. The window title shows the crystals, the score and the time left.
4. Collect all 12 crystals in 90 seconds to win. In the last 30 seconds the edges of the screen turn dark. If the time
   runs out, you lose. Press `Enter` to play again.

The level, its rules and both end screens are JSON files, so you can change them without building again.

## Lighting (Phase 3, Nour)

`lit.vert` sends the world position, the world normal (multiplied by `objectToWorldInvTranspose` with `w = 0`)
and the texture coordinates. `lit.frag` adds up to 16 lights with Blinn-Phong:

- **Directional:** the light comes from `-direction` and does not get weaker with distance.
- **Point:** strength `1 / (constant + linear * d + quadratic * d * d)`.
- **Spot:** like a point light, times `smoothstep(cos(outer), cos(inner), cos(angle))`: full inside the inner
  angle, zero outside the outer angle.
- Specular is added only when diffuse is greater than zero, so the back of an object never shines.

The five maps (texture units 0 to 4): **albedo** is the color; **specular** is the highlight color;
**roughness** sets the shininess, `mix(128, 4, roughness)`; **ambient occlusion** darkens only the ambient light;
**emission** is added at the end.

The uniform and scene-file names are the shared names in the Phase 3 workload, so
`LitMaterial` uses these shaders unchanged. The renderer collects every `Light` in the scene and sends them once per frame.

## Where the models and textures came from

Nothing was downloaded. Every model and texture was made by our team, so no outside license applies.

| File | Source |
|---|---|
| `models/rock.obj`, `models/tree.obj` | Made by `tools/make_phase3_assets.py` (Nour, Phase 3) |
| `textures/rock_albedo.png`, `rock_specular.png`, `rock_roughness.png`, `rock_ao.png` | Made by `tools/make_phase3_assets.py` from seamless random noise |
| `textures/ground_specular.png`, `ground_roughness.png`, `ground_ao.png` | Made by `tools/make_phase3_assets.py` from `ground.png` |
| `textures/tree_albedo.png` | Made by `tools/make_phase3_assets.py` (left half bark, right half leaves) |
| `textures/text_help.png`, `text_win.png`, `text_lose.png` | Made by `tools/make_text_textures.py` with the font that comes with Pillow |
| `textures/crystal_emission.png` | Made by `tools/make_phase3_assets.py` from `crystal.png` |
| `models/crystal.obj` | Made by Nour in Phase 2 (generated; see the comment at the top of the file) |
| `textures/ground.png`, `crystal.png`, `night_sky.png` | Made by Nour in Phase 2 with a small image script (the script is not in the repository) |
| `models/cube.obj` | Made by Rahma in Phase 2 (see the comment at the top of the file) |
| `textures/checker.png`, `glass.png`, `leaves.png` | Added by Rahma in Phase 2 for the test scenes (Rahma to confirm the source) |

To make the Phase 3 files again (the random seed is fixed, so the result is the same every time):

```bash
pip install numpy pillow
python tools/make_phase3_assets.py
```

## What I learned

- How the GPU render pipeline is driven by shader programs and how vertex data reaches it through VBOs, EBOs and VAOs.
- Passing data between pipeline stages with varyings and interface blocks.
- Structuring an engine around entities, components and systems, with every scene in a data file.
- Lighting in world space: why normals need the inverse transpose of the model matrix, and how directional,
  point and spot lights differ.
- How texture maps (specular, roughness, ambient occlusion, emission) change the look of a surface without
  adding geometry.

## Roadmap

- [x] Phase 1: window, shaders, 2D shapes, input
- [x] Phase 2: ECS, scene files, assets, materials, forward renderer, sky, post-processing
- [x] Phase 3: lit shader, texture maps, rock and tree models (Nour)
- [x] Phase 3: Light component, walking player, collision, timer vignette
- [x] Phase 3: lit material and lights in the forward renderer
- [x] Phase 3: game rules, level, win and lose scenes

## Credits

Team project for SWGCG 301: Mohamed (leader), Nour, Rahma and Hesham.
