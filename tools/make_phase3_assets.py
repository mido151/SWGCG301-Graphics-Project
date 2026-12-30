"""
make_phase3_assets.py  (Nour - Phase 3 tasks N3 and N4)

Makes every Phase 3 texture map and the two 3D models of Crystal Collector.
Nothing is downloaded: every pixel and every vertex is computed here.

Run it from anywhere (it finds the project folder by itself):
    pip install numpy pillow
    python tools/make_phase3_assets.py

It writes:
    assets/textures/rock_albedo.png, rock_specular.png, rock_roughness.png, rock_ao.png   (512x512, seamless)
    assets/textures/ground_specular.png, ground_roughness.png, ground_ao.png             (from ground.png)
    assets/textures/tree_albedo.png      (left half bark, right half leaves)
    assets/textures/crystal_emission.png (from crystal.png)
    assets/models/rock.obj               (about 1.5 wide, 1 tall)
    assets/models/tree.obj               (3.1 tall: a trunk and three cones)

The random seed is fixed, so running it again gives exactly the same files.
"""

import math
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent       # the project folder (tools/..)
TEXTURES = ROOT / "assets" / "textures"
MODELS = ROOT / "assets" / "models"

rng = np.random.default_rng(2026)                    # fixed seed = same result every run


# ------------------------------------------------------------------------------------------
# Small helpers for images
# ------------------------------------------------------------------------------------------

def tileable_noise(size, cells):
    """Smooth random values in 0..1. The grid wraps around, so the image is seamless."""
    grid = rng.random((cells, cells))                # one random value per grid corner
    t = np.arange(size) * cells / size               # pixel position in grid units
    i0 = np.floor(t).astype(int)                     # grid corner on the left / top
    i1 = (i0 + 1) % cells                            # corner on the right / bottom; % wraps -> seamless
    f = t - i0                                       # 0..1 between the two corners
    f = f * f * (3 - 2 * f)                          # smoothstep: no visible grid lines
    rows = grid[i0] * (1 - f)[:, None] + grid[i1] * f[:, None]      # blend top and bottom corners
    return rows[:, i0] * (1 - f)[None, :] + rows[:, i1] * f[None, :]  # blend left and right


def fractal_noise(size, start_cells=4, octaves=5):
    """Big shapes plus smaller and smaller details (each octave: twice the cells, half the strength)."""
    total = np.zeros((size, size))
    strength, weight = 1.0, 0.0
    for k in range(octaves):
        total += strength * tileable_noise(size, start_cells * 2 ** k)
        weight += strength
        strength *= 0.5
    return total / weight                            # back to 0..1


def save_gray(values, name):
    """Saves values in 0..1 as a grey RGB image (the shader reads the red channel)."""
    gray = (np.clip(values, 0, 1) * 255).astype(np.uint8)
    Image.fromarray(np.stack([gray] * 3, axis=-1), "RGB").save(TEXTURES / name)
    print("wrote", "assets/textures/" + name)


def save_rgb(rgb, name):
    """Saves an (height, width, 3) array in 0..1 as a color image."""
    Image.fromarray((np.clip(rgb, 0, 1) * 255).astype(np.uint8), "RGB").save(TEXTURES / name)
    print("wrote", "assets/textures/" + name)


def load_rgb(name):
    """Loads an existing texture as an (height, width, 3) array in 0..1."""
    return np.asarray(Image.open(TEXTURES / name).convert("RGB"), dtype=np.float64) / 255.0


# ------------------------------------------------------------------------------------------
# N3: texture maps
# ------------------------------------------------------------------------------------------

def make_rock_maps():
    size = 512
    height = fractal_noise(size, 4, 6)                         # bumps: 0 = low, 1 = high
    ridge = 1 - np.abs(fractal_noise(size, 3, 4) * 2 - 1)      # 1 on thin lines -> cracks
    crack = np.clip((ridge - 0.90) / 0.10, 0, 1)               # 0 = no crack, 1 = deep crack

    # Albedo: grey-brown stone, darker in low areas and in the cracks.
    base = np.array([0.50, 0.46, 0.42])
    shade = (0.55 + 0.45 * height) * (1 - 0.6 * crack)
    save_rgb(base * shade[..., None], "rock_albedo.png")

    # Specular: stone is a little shiny on the high bumps, not at all in the cracks.
    save_gray((0.10 + 0.30 * height) * (1 - crack), "rock_specular.png")

    # Roughness: mostly rough; smoother (more polished) on the high bumps.
    save_gray(0.95 - 0.35 * height + 0.05 * crack, "rock_roughness.png")

    # Ambient occlusion: cracks and low areas get less light from around them.
    save_gray((0.65 + 0.35 * height) * (1 - 0.7 * crack), "rock_ao.png")


def make_ground_maps():
    ground = load_rgb("ground.png")                            # the Phase 2 grass texture
    brightness = ground.mean(axis=2)                           # 0..1 per pixel
    # Stretch it to the full 0..1 range so the maps have contrast.
    b = (brightness - brightness.min()) / (brightness.max() - brightness.min())

    save_gray(0.03 + 0.12 * b, "ground_specular.png")          # grass is barely shiny
    save_gray(0.95 - 0.20 * b, "ground_roughness.png")         # and very rough
    save_gray(0.55 + 0.45 * b, "ground_ao.png")                # dark spots = gaps between blades
    # Every value comes from the same pixel of ground.png, so these maps are seamless too.


def make_tree_albedo():
    size = 512
    half = size // 2
    x = np.arange(half)[None, :] / half                        # 0..1 across the half image
    noise = tileable_noise(size, 16)[:, :half]

    # Left half: bark = brown with wavy vertical stripes.
    stripes = 0.5 + 0.5 * np.sin(x * 2 * math.pi * 12 + noise * 6)
    bark = np.array([0.36, 0.24, 0.14]) * (0.65 + 0.35 * stripes)[..., None]

    # Right half: leaves = green with light and dark blotches.
    blotch = fractal_noise(size, 8, 4)[:, half:]
    leaves = np.array([0.16, 0.42, 0.18]) * (0.55 + 0.6 * blotch)[..., None]

    save_rgb(np.concatenate([bark, leaves], axis=1), "tree_albedo.png")


def make_crystal_emission():
    crystal = load_rgb("crystal.png")
    brightest = crystal.max(axis=2)                            # the bright facet lines are near 1
    lines = np.clip((brightest - 0.85) / 0.15, 0, 1)           # 1 on the lines, 0 elsewhere
    glow = 0.12 + 0.88 * lines                                 # the rest glows a little (12 %)
    save_rgb(crystal * glow[..., None], "crystal_emission.png")


# ------------------------------------------------------------------------------------------
# N4: 3D models
# ------------------------------------------------------------------------------------------

class ObjMesh:
    """Vertices (position, uv, normal) and triangles, written as an OBJ file."""

    def __init__(self):
        self.positions, self.uvs, self.normals, self.triangles = [], [], [], []

    def add_vertex(self, position, uv, normal):
        n = np.array(normal, dtype=float)
        self.positions.append(np.array(position, dtype=float))
        self.uvs.append(uv)
        self.normals.append(n / np.linalg.norm(n))             # normals must be unit length
        return len(self.positions) - 1                         # index of the new vertex

    def add_triangle(self, a, b, c):
        """a, b, c must be counter-clockwise when seen from outside (the side the normals point to)."""
        pa, pb, pc = self.positions[a], self.positions[b], self.positions[c]
        face = np.cross(pb - pa, pc - pa)                      # points out for a CCW triangle
        if np.linalg.norm(face) < 1e-9:
            return                                             # zero area (at a pole): skip it
        outside = self.normals[a] + self.normals[b] + self.normals[c]
        assert np.dot(face, outside) > 0, "triangle is clockwise"   # catches mistakes in this script
        self.triangles.append((a, b, c))

    def write(self, name, title):
        lines = ["# " + title, "# Made by tools/make_phase3_assets.py (Nour). Original model, no license needed."]
        lines += ["v %.4f %.4f %.4f" % tuple(p) for p in self.positions]
        lines += ["vt %.4f %.4f" % tuple(t) for t in self.uvs]
        lines += ["vn %.4f %.4f %.4f" % tuple(n) for n in self.normals]
        # OBJ counts from 1. Each vertex uses the same number for its position, uv and normal.
        lines += ["f %d/%d/%d %d/%d/%d %d/%d/%d" % (a + 1, a + 1, a + 1, b + 1, b + 1, b + 1, c + 1, c + 1, c + 1)
                  for a, b, c in self.triangles]
        (MODELS / name).write_text("\n".join(lines) + "\n")
        size = np.max(self.positions, axis=0) - np.min(self.positions, axis=0)
        print("wrote assets/models/%s: %d triangles, size %.2f x %.2f x %.2f"
              % (name, len(self.triangles), size[0], size[1], size[2]))


def sphere_direction(u, v):
    """Same layout as mesh_utils::sphere() in the engine: u goes around, v goes bottom (0) to top (1)."""
    theta = 2 * math.pi * u
    phi = math.pi * (v - 0.5)
    return np.array([math.cos(phi) * math.cos(theta), math.sin(phi), -math.cos(phi) * math.sin(theta)])


def make_rock():
    segments, rings = 14, 9
    waves = rng.uniform(0, 2 * math.pi, size=3)                # random but fixed bumpiness

    def surface(u, v):
        d = sphere_direction(u, v)
        # The bump depends only on the direction, so the seam (u = 0 and u = 1) matches.
        bump = 1 + 0.10 * math.sin(3 * d[0] + waves[0]) + 0.08 * math.sin(4 * d[2] + waves[1]) \
                 + 0.06 * math.sin(5 * d[1] + waves[2])
        p = d * bump * np.array([0.75, 0.55, 0.70])            # a flat, wide stone
        p[1] = max(p[1], -0.30)                                # cut the bottom flat
        return p

    # Grid of corner points, then scale so the rock is 1.5 wide (x), 1 tall (y), 1.3 deep (z)
    # and stands on y = 0.
    grid = [[surface(s / segments, r / rings) for s in range(segments + 1)] for r in range(rings + 1)]
    points = np.array([p for row in grid for p in row])
    low, high = points.min(axis=0), points.max(axis=0)
    scale = np.array([1.5, 1.0, 1.3]) / (high - low)
    center = np.array([(low[0] + high[0]) / 2, low[1], (low[2] + high[2]) / 2])
    grid = [[(p - center) * scale for p in row] for row in grid]

    mesh = ObjMesh()
    for r in range(rings):
        for s in range(segments):
            # Corners of one grid cell, as in mesh_utils::sphere(): a bottom-left, b bottom-right,
            # c top-left, d top-right. Two triangles: (a, b, d) and (a, d, c), counter-clockwise.
            a, b, c, d = grid[r][s], grid[r][s + 1], grid[r + 1][s], grid[r + 1][s + 1]
            ua, ub = s / segments, (s + 1) / segments
            va, vc = r / rings, (r + 1) / rings
            for tri, uv in (((a, b, d), ((ua, va), (ub, va), (ub, vc))),
                            ((a, d, c), ((ua, va), (ub, vc), (ua, vc)))):
                face = np.cross(tri[1] - tri[0], tri[2] - tri[0])
                if np.linalg.norm(face) < 1e-9:
                    continue                                   # zero-area triangle at the top pole
                # Flat shading: the 3 corners share the face normal, so each face looks like a cut facet.
                ids = [mesh.add_vertex(p, t, face) for p, t in zip(tri, uv)]
                mesh.add_triangle(*ids)
    mesh.write("rock.obj", "Crystal Collector - low-poly rock, 1.5 wide, 1 tall, base at y = 0")


def add_cylinder(mesh, radius, bottom, top, segments, u0, u1):
    """The tree trunk: an open tube (the ground hides its bottom, the cones hide its top)."""
    for s in range(segments):
        ids = []
        for k in (s, s + 1):
            angle = 2 * math.pi * k / segments
            out = np.array([math.cos(angle), 0.0, -math.sin(angle)])   # same "around" as the sphere
            u = u0 + (u1 - u0) * k / segments
            ids.append(mesh.add_vertex(out * radius + [0, bottom, 0], (u, 0.0), out))   # bottom corner
            ids.append(mesh.add_vertex(out * radius + [0, top, 0], (u, 1.0), out))      # top corner
        b0, t0, b1, t1 = ids
        mesh.add_triangle(b0, b1, t1)
        mesh.add_triangle(b0, t1, t0)


def add_cone(mesh, radius, bottom, top, segments, u0, u1):
    """One layer of leaves: a cone side plus a flat disk under it."""
    height = top - bottom
    for s in range(segments):
        a0 = 2 * math.pi * s / segments
        a1 = 2 * math.pi * (s + 1) / segments
        am = (a0 + a1) / 2                                     # middle angle, for the tip's normal

        def side_normal(angle):
            # The side leans in, so the normal points out AND up: (height * out) + (radius * up).
            return np.array([height * math.cos(angle), radius, -height * math.sin(angle)])

        def rim(angle):
            return np.array([radius * math.cos(angle), bottom, -radius * math.sin(angle)])

        ua, ub = u0 + (u1 - u0) * s / segments, u0 + (u1 - u0) * (s + 1) / segments
        p0 = mesh.add_vertex(rim(a0), (ua, 0.0), side_normal(a0))
        p1 = mesh.add_vertex(rim(a1), (ub, 0.0), side_normal(a1))
        tip = mesh.add_vertex([0, top, 0], ((ua + ub) / 2, 1.0), side_normal(am))
        mesh.add_triangle(p0, p1, tip)

        # The disk under the cone faces down, so you do not see through the tree from below.
        down = [0, -1, 0]
        q0 = mesh.add_vertex(rim(a0), (ua, 0.0), down)
        q1 = mesh.add_vertex(rim(a1), (ub, 0.0), down)
        mid = mesh.add_vertex([0, bottom, 0], ((ua + ub) / 2, 0.0), down)
        mesh.add_triangle(q1, q0, mid)                         # reversed order: seen from below


def make_tree():
    mesh = ObjMesh()
    segments = 12
    # Trunk uses the left half of tree_albedo.png (u 0..0.5): bark.
    add_cylinder(mesh, 0.14, 0.0, 1.1, segments, 0.0, 0.5)
    # Three cones use the right half (u 0.5..1): leaves. Each one is smaller and higher.
    add_cone(mesh, 0.95, 0.70, 2.00, segments, 0.5, 1.0)
    add_cone(mesh, 0.75, 1.35, 2.60, segments, 0.5, 1.0)
    add_cone(mesh, 0.52, 2.00, 3.10, segments, 0.5, 1.0)
    mesh.write("tree.obj", "Crystal Collector - tree: a trunk and three cones, 3.1 tall, base at y = 0")


if __name__ == "__main__":
    TEXTURES.mkdir(parents=True, exist_ok=True)
    MODELS.mkdir(parents=True, exist_ok=True)
    make_rock_maps()
    make_ground_maps()
    make_tree_albedo()
    make_crystal_emission()
    make_rock()
    make_tree()
    print("done")
