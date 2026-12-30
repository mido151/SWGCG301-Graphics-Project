# Scene file format (task 66)

A scene is one JSON file in `assets/scenes/`. It describes **everything** in the scene, so we can change the scene without recompiling.

Which scene is loaded:
1. The command line: `SWGCG301-Graphics-Project.exe assets/scenes/other.json`
2. Otherwise `config/app.json` → `"scene"`
3. Otherwise `assets/scenes/crystal-collector.json`

All paths in the file are relative to the folder of the exe. CMake copies `assets/` next to the exe after every build.

The file has four top-level sections:

```json
{
    "assets":   { ... },   // what to load: shaders, textures, samplers, meshes, materials
    "world":    [ ... ],   // the entities, their components and the scene graph
    "renderer": { ... },   // sky, ambient light and post-processing settings
    "game":     { ... }    // the rules of the level (Phase 3)
}
```

The application loads them in this order:
1. `assets`
2. `world`, because components point at assets by name
3. `renderer` and `game`, which systems read when the scene loads

Only `assets` is required.

Status legend:
- **Done:** the code exists and is in master.
- **Planned:** the field names are agreed here, so please use exactly these names when you write the code.

---

## 1. `assets`

Every asset has a **name**, and everything else refers to it by that name.

```json
"assets": {
    "shaders": {
        "textured": { "vs": "assets/shaders/textured.vert", "fs": "assets/shaders/textured.frag" }
    },
    "textures": {
        "crystal": "assets/textures/crystal.png"
    },
    "samplers": {
        "default": {
            "MIN_FILTER": "GL_LINEAR_MIPMAP_LINEAR", "MAG_FILTER": "GL_LINEAR",
            "WRAP_S": "GL_REPEAT", "WRAP_T": "GL_REPEAT", "MAX_ANISOTROPY": 16
        }
    },
    "meshes": {
        "crystal": "assets/models/crystal.obj",
        "ground":  { "type": "plane", "uvScale": 12 }
    },
    "materials": { ... }
}
```

| Section | Owner | Status |
|---|---|---|
| `shaders`, `textures`, `samplers`, `meshes` | Nour | **Done** |
| `materials` | Rahma (tasks 29 to 35) | **Done** (see below) |

### Materials (Rahma, **Done**)

```json
"materials": {
    "ground": {
        "type": "textured",                 // "tinted", "textured" or "lit"
        "shader": "textured",               // name from "shaders" (assets/shaders/tinted.* or textured.*)
        "tint": [1, 1, 1, 1],
        "texture": "ground",                // textured only: name from "textures"
        "sampler": "default",               // textured only: name from "samplers"
        "alphaThreshold": 0.0,              // textured only: discard pixels with alpha below this
        "transparent": false,               // true = drawn after the sky, far to near
        "pipelineState": {
            "faceCulling":  { "enabled": true, "culledFace": "GL_BACK", "frontFace": "GL_CCW" },
            "depthTesting": { "enabled": true, "function": "GL_LEQUAL" },
            "blending": {
                "enabled": false,
                "equation": "GL_FUNC_ADD",
                "sourceFactor": "GL_SRC_ALPHA",
                "destinationFactor": "GL_ONE_MINUS_SRC_ALPHA",
                "constantColor": [0, 0, 0, 0]
            },
            "colorMask": [true, true, true, true],
            "depthMask": true
        }
    }
}
```

Every field inside `pipelineState` is optional. A missing field keeps the OpenGL default
(culling, depth test and blending **off**, masks **on**), so a normal solid object needs at least
`"faceCulling": { "enabled": true }, "depthTesting": { "enabled": true }`.

- `"tinted"`: one color (`tint`). Shader: `assets/shaders/tinted.vert/.frag`.
- `"textured"`: `tint * vertex color * texture`. Shader: `assets/shaders/textured.vert/.frag`.
  `alphaThreshold` > 0 cuts out see-through pixels (leaves, fences) and stays opaque, so it needs no sorting.
- `"lit"` (Phase 3): colored by the lights of the scene. Shader: `assets/shaders/lit.vert/.frag`. See below.
- A see-through material needs **both** `"transparent": true` (drawn after the sky, far to near) and
  `"blending": { "enabled": true }`. Usually also `"depthMask": false`.
- Pipeline-state examples for every option: `assets/scenes/test-pipeline-states.json`.

### Lit materials (Phase 3, **Done**)

```json
"rock": {
    "type": "lit", "shader": "lit", "sampler": "default",
    "albedo":           "rock_albedo",      // the color.              Missing = white
    "specular":         "rock_specular",    // color of the highlight. Missing = black (not shiny)
    "roughness":        "rock_roughness",   // 0 smooth, 1 rough.      Missing = white (rough)
    "ambientOcclusion": "rock_ao",          // hidden corners.         Missing = white (open)
    "emission":         "crystal_emission", // glows by itself.        Missing = black (no glow)
    "pipelineState": { "faceCulling": { "enabled": true }, "depthTesting": { "enabled": true } }
}
```

Every map is a name from `"textures"`, and every map is optional.

---

## 2. `world`: entities and the scene graph (Mohamed, **Done**)

`world` is an **array of entities**. Each entity has these fields, and all of them are optional:

| Field | Type | Default | Meaning |
|---|---|---|---|
| `name` | string | `""` | Used by `World::findByName` and in error messages |
| `position` | `[x, y, z]` | `[0, 0, 0]` | Relative to the parent |
| `rotation` | `[x, y, z]` | `[0, 0, 0]` | **Degrees** (pitch, yaw, roll), relative to the parent |
| `scale` | `[x, y, z]` | `[1, 1, 1]` | Relative to the parent |
| `components` | array | `[]` | Each item is `{ "type": "<registered name>", ...fields }` |
| `children` | array | `[]` | Entities nested here get this entity as their **parent** |

The entity's world matrix is `parentWorld * T * R * S`. So when the parent moves, turns or scales, all of its children follow.

```json
"world": [
    {
        "name": "camera",
        "position": [0, 2, 8],
        "components": [
            { "type": "Camera", "cameraType": "perspective", "fovY": 60, "near": 0.1, "far": 100 },
            { "type": "Free Camera Controller", "speed": 5, "rotationSensitivity": 0.01 }
        ]
    },
    {
        "name": "island",
        "scale": [40, 1, 40],
        "components": [ { "type": "Mesh Renderer", "mesh": "ground", "material": "ground" } ],
        "children": [
            {
                "name": "crystal 1",
                "position": [0.1, 0, 0],
                "components": [ { "type": "Mesh Renderer", "mesh": "crystal", "material": "crystal" } ]
            }
        ]
    }
]
```

### Component types

A component type can only be used in a scene after it is registered with **one line** in `registerAllComponents()` in `engine/ecs/component-factory.cpp`. Using an unknown type stops loading with an error that lists the known types.

| `"type"` | Fields | Owner | Status |
|---|---|---|---|
| `Camera` | `cameraType` (`"perspective"` or `"orthographic"`), `fovY` (degrees), `orthoHeight`, `near`, `far` | Hesham (task 37) | Minimal version in `engine/components/` (by Rahma, for testing the renderer) |
| `Mesh Renderer` | `mesh` (name), `material` (name) | Hesham (task 36) | Minimal version in `engine/components/` (by Rahma, for testing the renderer) |
| `Free Camera Controller` | `rotationSensitivity` (radians per pixel), `speed`, `speedupFactor`, `fovSensitivity`, `walk` (true = Q and E do nothing, the mouse is locked at the start) | Hesham (task 39), Phase 3 H2 | **Done** |
| `Movement` | `linearVelocity` `[x, y, z]` per second, `angularVelocity` `[x, y, z]` degrees per second | Hesham (task 40) | **Done** |
| `Light` | `lightType` (`"directional"`, `"point"`, `"spot"`), `color`, `attenuation` `[constant, linear, quadratic]`, `coneAngles` `[inner, outer]` in degrees | Phase 3, H1 | **Done** |
| `Collider` | `shape` (`"sphere"` or `"box"`), `radius` (sphere), `halfSize` (box), `offset`, `trigger` | Phase 3, H3 | **Done** |
| `Collectible` | `points` (whole number, default 1) | Phase 3, M2 | **Done** |

`Movement` is optional. Its velocities are applied in the entity's local transform by `MovementSystem` each frame, scaled by frame delta time. Angular velocity is specified in degrees per second and accumulated into the transform's radian rotation. Entities with parents move relative to those parents. Missing velocities default to zero.

### Lights, colliders and collectibles (Phase 3)

```json
{ "type": "Light", "lightType": "spot", "color": [1, 0.8, 0.5], "attenuation": [1, 0.1, 0.05], "coneAngles": [15, 30] }
{ "type": "Collider", "shape": "sphere", "radius": 0.8, "offset": [0, 0.4, 0], "trigger": false }
{ "type": "Collider", "shape": "box", "halfSize": [0.5, 1.5, 0.5] }
{ "type": "Collectible", "points": 1 }
```

- A light has no position or direction field. They come from the entity: it shines from the entity's position along
  its local -Z axis. `"rotation": [-90, 0, 0]` points straight down. The shader supports 16 lights in one scene.
- A light can be a child. The lantern is a child of the player, and each glow is a child of its crystal.
- Collider sizes and `offset` are multiplied by the entity's scale. The offset follows the world axes, not the
  rotation. Boxes do not turn with the entity.
- `"trigger": true` does not block the player. It only reports a touch, so every `Collectible` needs a trigger collider.
- The player is the entity with a `Free Camera Controller` **and** a sphere `Collider`.

---

## 3. `renderer` (task 69)

Systems receive the whole scene JSON when a scene is loaded (`System::onSceneLoaded`), so each system reads its own part.

```json
"renderer": {
    "clearColor": [0.05, 0.07, 0.15, 1],
    "ambientLight": [0.05, 0.05, 0.1],
    "sky": { "texture": "night_sky", "sampler": "sky", "tint": [1, 1, 1, 1] },
    "postprocess": {
        "enabled": true,
        "fs": "shaders/postprocess.frag",
        "uniforms": { "uVignetteStrength": 0.6, "uVignetteRadius": 0.45, "uVignetteSoftness": 0.35 }
    }
}
```

| Key | Owner | Status |
|---|---|---|
| `clearColor` | Rahma (ForwardRenderer) | **Done**. Default `[0.05, 0.07, 0.15, 1]` |
| `ambientLight` | Phase 3, R2 | **Done**. Light that reaches every lit object. Default `[0.05, 0.05, 0.1]` |
| `sky` | Nour (the SkyRenderer reads it) | **Done**: `SkyRenderer(json)`, created by the ForwardRenderer |
| `postprocess` | Hesham (tasks 56 and 57) + Mohamed (task 69) | **Done**. Leaving it out means no post-processing. `enabled` defaults to `true` when the object is present; strength defaults to `0` and radius/softness to `0.45`/`0.35`. |

---

## 4. `game` (Phase 3, M3, **Done**)

A level:

```json
"game": {
    "timeLimit": 90,                            // seconds
    "warningTime": 30,                          // the screen edges turn dark during the last 30 seconds (default 30)
    "winScene":  "assets/scenes/win.json",      // opened when every Collectible is collected
    "loseScene": "assets/scenes/lose.json"      // opened when the time reaches 0
}
```

A win or lose screen, where Enter opens the next scene:

```json
"game": { "nextScene": "assets/scenes/crystal-collector.json" }
```

A scene without `game` has no rules. The game counts the `Collectible` entities by itself, so adding a crystal to the
file is enough. The crystals, score and time are shown in the window title.

Phase 3 scenes: `crystal-collector.json` (the level), `win.json`, `lose.json`, `test-lighting.json` (three light types on
one rock).

## JSON-only scene comparison (Task 76)

`assets/scenes/test-materials.json` is the baseline: a teal tinted cube on the left and a checker-textured cube on the right. `assets/scenes/test-materials-variant.json` uses the same mesh, textures, shaders, sampler, and material definitions, but changes their placement and scale, swaps which cube uses each material, moves and turns the camera, changes the clear color, and enables a vignette.

From the repository root, launch either file with the same already-built executable:

```powershell
.\build\Debug\SWGCG301-Graphics-Project.exe .\assets\scenes\test-materials.json
.\build\Debug\SWGCG301-Graphics-Project.exe .\assets\scenes\test-materials-variant.json
```

For example, the variant moves the textured cube to the left and enlarges it, moves the tinted cube right and makes it smaller, adjusts the camera transform, and sets vignette uniforms under `renderer.postprocess`. These are JSON edits only. The command-line scene path selects either file, so both scenes run in the same executable without rebuilding the application.

---

## Errors

A mistake in the scene file stops loading with a message that says **what** is wrong and **where**. The program then exits cleanly, with no crash. Examples:
- `Unknown component type 'Camra'. Known types: Camera, Mesh Renderer`
- `"position" must be an array of 3 numbers, like [0, 1, 0]`
- `Missing field 'type' in a component of entity 'crystal 1'`
