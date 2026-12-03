# Renderer tests (Rahma, tasks 74, 77, 78, 79)

Two kinds of tests: an **automatic** program that checks the code, and **test scenes** you look at.

## 1. Automatic: `renderer_test`

Build the `renderer_test` target and run it (it opens a hidden window, draws offscreen, and prints
PASS/FAIL for each check). It must end with `ALL RENDERER TESTS PASSED`. Run it after changing
anything in `engine/material/` or `engine/renderer/`.

It checks:
- **Task 78:** every pipeline-state field is read from JSON, typos give a clear error, `setup()`
  really changes OpenGL (read back with `glGet...`), and a default state undoes everything the
  previous object turned on.
- **Tasks 32-35:** the material factory (`tinted`, `textured`, unknown type, missing shader/texture).
- **Task 79:** transparent objects are sorted far to near **in world space** (a rotated parent
  reverses its children's order, and the sort follows); two overlapping transparent planes give the
  exact expected pixel color `(128, 0, 64)`.
- **Tasks 47, 48:** the clear still works after a material turned the color/depth masks off; a
  scene with no camera just clears; the aspect ratio follows the window size.

## 2. Test scenes: run them and compare with the table

Run the game with the scene path as the argument, e.g.
`SWGCG301-Graphics-Project.exe assets/scenes/test-pipeline-states.json`
(or put it in `config/app.json`). Press **F5** to reload after editing the JSON.

### `test-pipeline-states.json` (task 78)

One cube per option. Top row left to right = 1 to 6, bottom row = 7 to 12. Cube faces have
colors: front red, back cyan, right green, left magenta, top blue, bottom yellow.

| # | Option | What you should see |
|---|---|---|
| 1 | cull `GL_BACK` (normal) | Solid cube: red front, green right, blue top |
| 2 | cull `GL_FRONT` | The **inside** of the cube: cyan, magenta, yellow faces |
| 3 | `frontFace: GL_CW` | Same as 2 (our models are counter-clockwise) |
| 4 | cull `GL_FRONT_AND_BACK` | Nothing; only the wall |
| 5 | no culling, depth `GL_ALWAYS` | A broken cube: back faces drawn over front faces |
| 6 | `depthMask: false` | Missing: the wall (farther, drawn after it) paints over it |
| 7 | depth `GL_GREATER` | Visible only inside the outline of the white blocker in front of it |
| 8 | `colorMask: [true, false, false, true]` | Only red: no green or blue in the cube |
| 9 | blend `GL_ONE, GL_ONE` (additive) | Brighter than the wall behind it |
| 10 | blend with `GL_CONSTANT_ALPHA`, constantColor alpha 0.3 | 30% cube, 70% wall |
| 11 | `GL_FUNC_REVERSE_SUBTRACT` | Darker than the wall behind it |
| 12 | `GL_MAX` | Dark wall squares take the cube's color, white squares stay white |

Note for test 5: turning depth testing **off** also turns off depth **writes**, so the wall would
cover the cube completely. That is why the test uses `GL_ALWAYS` instead.

### `test-transparent-sorting.json` (task 79)

Three groups of half-transparent panes (red near, green middle, blue far). In the file they are
listed **near first**, the wrong drawing order, and they write depth, so a wrong order is obvious.

| Group | What you should see |
|---|---|
| A (left) | All three colors, blue seen through green seen through red |
| B (middle, parent turned 180 degrees) | Also correct, but now blue is in front: the sort uses world positions |
| C (right, `"transparent": false` on purpose) | **Wrong**: the red pane hides everything behind it, even the floor. This is what happens without sorting |

### `test-transparency.json` (task 74)

Glass panes, a see-through green sphere and a leaf cut-out in front of opaque objects and the
sky. Every pane must show what is behind it (other panes, the cubes, the crystal, the sky), the
leaves must have sharp holes, and nothing should flicker while you move around.

## 3. Assets added for the tests (task 77)

All made by our team (generated, free to use):

| File | What it is for |
|---|---|
| `assets/models/cube.obj` | Unit cube with uvs, normals and a different color on each face |
| `assets/textures/checker.png` | Checkerboard with an orange corner, to see texture direction and filtering |
| `assets/textures/glass.png` | Mostly see-through blue glass with a solid frame (alpha blending) |
| `assets/textures/leaves.png` | Leaves on a fully transparent background (alpha testing with `alphaThreshold`) |
