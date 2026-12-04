#!/usr/bin/env python3
"""Quake AfterLive — Death Knight effect package generator.

Builds every texture the Death Knight effects use procedurally (no extracted
or third-party art), writes the shader script and packs them into a pk3.

    python3 scripts/gen_dk_fx.py <out-dir>

Output: <out-dir>/afterlive-fx-deathknight.pk3 (+ an unpacked copy).
"""
import math
import os
import sys
import zipfile

import numpy as np
from PIL import Image

RNG = np.random.default_rng(0xD4)


# ----------------------------------------------------------------------------
# noise
# ----------------------------------------------------------------------------

def _lattice(shape, period):
    return RNG.random((period[0] + 1, period[1] + 1))


def value_noise(h, w, cells_y, cells_x, wrap_y=True, seed_grid=None):
    """Smooth value noise, tileable on y when wrap_y (for scrolling flames)."""
    g = seed_grid if seed_grid is not None else RNG.random((cells_y, cells_x + 1))
    ys = np.linspace(0, cells_y, h, endpoint=False)
    xs = np.linspace(0, cells_x, w, endpoint=False)
    yi = np.floor(ys).astype(int)
    xi = np.floor(xs).astype(int)
    fy = ys - yi
    fx = xs - xi
    fy = fy * fy * (3 - 2 * fy)
    fx = fx * fx * (3 - 2 * fx)
    y0 = yi % cells_y
    y1 = (yi + 1) % cells_y if wrap_y else np.minimum(yi + 1, cells_y - 1)
    a = g[y0][:, xi]
    b = g[y0][:, xi + 1]
    c = g[y1][:, xi]
    d = g[y1][:, xi + 1]
    top = a + (b - a) * fx[None, :]
    bot = c + (d - c) * fx[None, :]
    return top + (bot - top) * fy[:, None]


def fbm(h, w, base_y, base_x, octaves=4, wrap_y=True, grids=None):
    out = np.zeros((h, w))
    amp, total = 1.0, 0.0
    for o in range(octaves):
        cy, cx = base_y * 2 ** o, base_x * 2 ** o
        grid = grids[o] if grids else None
        out += amp * value_noise(h, w, cy, cx, wrap_y, grid)
        total += amp
        amp *= 0.5
    return out / total


def fire_ramp(t):
    """t: 0 cold .. 1 hot -> RGB in 0..1 (black, red, orange, yellow, white)."""
    t = np.clip(t, 0, 1)
    stops = np.array([
        [0.00, 0.0, 0.0, 0.0],
        [0.25, 0.45, 0.04, 0.0],
        [0.50, 0.95, 0.30, 0.02],
        [0.75, 1.00, 0.70, 0.18],
        [1.00, 1.00, 0.97, 0.85],
    ])
    rgb = np.zeros(t.shape + (3,))
    for i in range(3):
        rgb[..., i] = np.interp(t, stops[:, 0], stops[:, i + 1])
    return rgb


def save_rgba(path, rgb, alpha):
    arr = np.dstack([np.clip(rgb, 0, 1), np.clip(alpha, 0, 1)])
    Image.fromarray((arr * 255).astype(np.uint8), "RGBA").save(path)


# ----------------------------------------------------------------------------
# textures
# ----------------------------------------------------------------------------

def flame_frames(n=16, w=64, h=128):
    """A flame tongue, 16 frames. Two noise layers scroll up at different
    speeds, each by a whole number of periods, so the loop is seamless; the
    noise both bends the tongue and bites licks out of its edge."""
    big_h = h * 2
    g1 = [RNG.random((2 * 2 ** o, 3 * 2 ** o + 1)) for o in range(5)]
    g2 = [RNG.random((2 * 2 ** o, 2 * 2 ** o + 1)) for o in range(4)]
    f1 = fbm(big_h, w, 2, 3, 5, True, g1)
    f2 = fbm(big_h, w, 2, 2, 4, True, g2)
    yy, xx = np.mgrid[0:h, 0:w]
    u = (xx + 0.5) / w * 2 - 1           # -1..1 across
    v = 1 - (yy + 0.5) / h               # 0 bottom .. 1 top
    frames = []
    for f in range(n):
        n1 = np.roll(f1, -int(f * big_h / n), axis=0)[:h]          # 1 period per loop
        n2 = np.roll(f2, -int(2 * f * big_h / n) % big_h, axis=0)[:h]  # 2 periods per loop
        # the whole tongue bends, more towards the tip
        bend = (n2 - 0.5) * 1.1 * v ** 1.2
        vv = v / 0.92                                   # keep the tip inside the frame
        width = 0.98 * np.clip(1 - vv, 0, 1) ** 0.5 + 0.04
        shape = np.clip(1 - np.abs(u - bend) / width, 0, 1) ** 0.9
        # licks: noise bites into the body, harder towards the tip, and
        # splits the top into separate tongues
        bite = (1 - n1) * (0.30 + 1.05 * v)
        heat = shape * 1.25 - bite
        heat += np.clip(n1 - 0.62, 0, 1) * 1.6 * np.clip(1 - np.abs(u - bend) / (width + 0.25), 0, 1) * v * np.clip((1 - vv) / 0.15, 0, 1)
        heat *= np.clip(v / 0.10, 0, 1)                # soft foot
        heat *= np.clip((1 - vv) / 0.06, 0, 1)         # nothing on the top rows
        heat = np.clip(heat, 0, 1)
        # cooler overall: only the dense middle reaches yellow-white
        rgb = fire_ramp(np.clip(heat * 0.95 + 0.05, 0, 1) * np.clip(heat * 1.6, 0, 1) ** 0.35)
        alpha = np.clip(heat * 1.7, 0, 1)
        frames.append((rgb, alpha))
    return frames


def streak(w=128, h=32):
    """Comet tail segment: x is the flight direction (head at +x)."""
    yy, xx = np.mgrid[0:h, 0:w]
    u = (xx + 0.5) / w                   # 0 tail .. 1 head
    v = (yy + 0.5) / h * 2 - 1
    noise = fbm(h, w, 2, 6, 4, False)
    thick = 0.25 + 0.55 * u
    body = np.clip(1 - np.abs(v) / thick, 0, 1) ** 0.8
    heat = body * (0.35 + 0.65 * u) * (0.6 + 0.6 * noise)
    heat *= np.clip(u / 0.15, 0, 1) * np.clip((1 - u) / 0.08, 0, 1)
    heat = np.clip(heat * 1.3, 0, 1)
    return fire_ramp(heat), np.clip(heat * 1.5, 0, 1)


def radial(size, power, ramp_t, noise_amt=0.0):
    yy, xx = np.mgrid[0:size, 0:size]
    r = np.hypot((xx + 0.5) / size * 2 - 1, (yy + 0.5) / size * 2 - 1)
    a = np.clip(1 - r, 0, 1) ** power
    if noise_amt:
        a *= 1 - noise_amt + noise_amt * fbm(size, size, 4, 4, 3, False)
    return fire_ramp(np.clip(a * ramp_t, 0, 1)), a


def ring(size=128):
    yy, xx = np.mgrid[0:size, 0:size]
    r = np.hypot((xx + 0.5) / size * 2 - 1, (yy + 0.5) / size * 2 - 1)
    a = np.clip(1 - np.abs(r - 0.78) / 0.14, 0, 1) ** 1.5
    a *= 0.7 + 0.3 * fbm(size, size, 6, 6, 3, False)
    return fire_ramp(0.6 + 0.3 * a), a


def smoke(size=64):
    yy, xx = np.mgrid[0:size, 0:size]
    r = np.hypot((xx + 0.5) / size * 2 - 1, (yy + 0.5) / size * 2 - 1)
    n = fbm(size, size, 4, 4, 4, False)
    a = np.clip(1 - r, 0, 1) ** 1.3 * (0.4 + 0.8 * n)
    grey = np.dstack([np.full((size, size), 0.85)] * 3)
    return grey, np.clip(a, 0, 1)


def scorch(size=128):
    yy, xx = np.mgrid[0:size, 0:size]
    ang = np.arctan2(yy - size / 2, xx - size / 2)
    r = np.hypot((xx + 0.5) / size * 2 - 1, (yy + 0.5) / size * 2 - 1)
    n = fbm(size, size, 5, 5, 4, False)
    edge = 0.72 + 0.18 * np.sin(ang * 7 + n * 4) * n
    a = np.clip((edge - r) / 0.25, 0, 1) * (0.55 + 0.45 * n)
    rgb = np.dstack([0.05 + 0.05 * n] * 3)
    return rgb, np.clip(a, 0, 1)


def ground_glow(size=128):
    yy, xx = np.mgrid[0:size, 0:size]
    r = np.hypot((xx + 0.5) / size * 2 - 1, (yy + 0.5) / size * 2 - 1)
    n = fbm(size, size, 6, 6, 4, False)
    a = np.clip(1 - r, 0, 1) ** 1.2 * (0.35 + 0.9 * n)
    return fire_ramp(np.clip(a * 1.2, 0, 1)), np.clip(a, 0, 1)


def ember(size=16):
    return radial(size, 2.2, 1.0)


def explosion_frames(n=30, size=128):
    """30 steps: a turbulent ball that flashes white, swells, breaks up and
    cools through orange and red into transparency. The noise is sampled in
    polar coordinates around the centre, so the ball stays centred."""
    yy, xx = np.mgrid[0:size, 0:size]
    dx = (xx + 0.5) / size * 2 - 1
    dy = (yy + 0.5) / size * 2 - 1
    r = np.hypot(dx, dy)
    ang = (np.arctan2(dy, dx) + math.pi) / (2 * math.pi)   # 0..1
    rim = fbm(1, 256, 1, 9, 4, False)[0]                    # edge billows, by angle
    rim2 = fbm(1, 256, 1, 5, 3, False)[0]
    inner = fbm(size, size, 5, 5, 5, False)                 # body turbulence
    ai = np.clip((ang * 255).astype(int), 0, 255)
    frames = []
    for f in range(n):
        t = f / (n - 1)
        radius = 0.30 + 0.58 * math.sqrt(t)
        billow = rim[(ai + int(t * 30)) % 256] * 0.7 + rim2[(ai - int(t * 18)) % 256] * 0.3
        edge = radius * (0.78 + 0.38 * billow)
        body = np.clip((edge - r) / (0.18 + 0.25 * t), 0, 1)
        holes = np.clip((inner - t * 0.8 + 0.25) * 2.5, 0, 1)   # breaks up late
        heat = body * holes * (1.3 - 1.1 * t) * (0.7 + 0.5 * inner)
        heat = np.clip(heat, 0, 1)
        rgb = fire_ramp(heat)
        alpha = np.clip(body * holes * (1 - t ** 2.0) * 1.5, 0, 1)
        frames.append((rgb, alpha))
    return frames


# ----------------------------------------------------------------------------
# shaders
# ----------------------------------------------------------------------------

ADD_SPRITE = """{name}
{{
	nopicmip
	cull none
	sort additive
	{{
		map {tex}
		blendFunc GL_SRC_ALPHA GL_ONE
		rgbGen entity
		alphaGen entity
	}}
}}
"""

BLEND_SPRITE = """{name}
{{
	nopicmip
	cull none
	{{
		map {tex}
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen entity
		alphaGen entity
	}}
}}
"""

MARK_BLEND = """{name}
{{
	nopicmip
	polygonOffset
	{{
		clampmap {tex}
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen vertex
		alphaGen vertex
	}}
}}
"""

MARK_ADD = """{name}
{{
	nopicmip
	polygonOffset
	sort additive
	{{
		clampmap {tex}
		blendFunc GL_SRC_ALPHA GL_ONE
		rgbGen vertex
		alphaGen vertex
	}}
}}
"""


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "build/afterlive-fx"
    tex_dir = os.path.join(out, "pk3", "gfx", "afterlive", "dk")
    shd_dir = os.path.join(out, "pk3", "scripts")
    os.makedirs(tex_dir, exist_ok=True)
    os.makedirs(shd_dir, exist_ok=True)
    shaders = []

    def emit(name, rgb, alpha, template=ADD_SPRITE):
        fname = f"{name}.tga"
        save_rgba(os.path.join(tex_dir, fname), rgb, alpha)
        shaders.append(template.format(name=f"afterlive/dk/{name}",
                                       tex=f"gfx/afterlive/dk/{fname}"))

    for i, (rgb, a) in enumerate(flame_frames()):
        emit(f"flame_{i:02d}", rgb, a)
    for i, (rgb, a) in enumerate(explosion_frames()):
        emit(f"explode_{i:02d}", rgb, a)
    emit("streak", *streak())
    emit("core", *radial(64, 1.4, 1.4))
    emit("glow", *radial(64, 2.0, 0.75, 0.3))
    emit("ember", *ember())
    emit("ring", *ring())
    emit("smoke", *smoke(), template=BLEND_SPRITE)
    emit("scorch", *scorch(), template=MARK_BLEND)
    emit("groundglow", *ground_glow(), template=MARK_ADD)

    with open(os.path.join(shd_dir, "afterlive_deathknight.shader"), "w", newline="\n") as fh:
        fh.write("// Quake AfterLive — Death Knight effects. Generated by scripts/gen_dk_fx.py\n\n")
        fh.write("\n".join(shaders))

    pk3 = os.path.join(out, "afterlive-fx-deathknight.pk3")
    with zipfile.ZipFile(pk3, "w", zipfile.ZIP_DEFLATED) as z:
        root = os.path.join(out, "pk3")
        for dirpath, _, files in os.walk(root):
            for fn in sorted(files):
                full = os.path.join(dirpath, fn)
                z.write(full, os.path.relpath(full, root).replace(os.sep, "/"))
    print(pk3, len(shaders), "shaders")


if __name__ == "__main__":
    main()
