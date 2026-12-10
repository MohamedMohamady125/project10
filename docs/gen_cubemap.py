#!/usr/bin/env python3
"""Generate a seamless skybox cube map (6 faces) from a continuous 3D sky model.
Humus.name was unreachable, so a comparable sky cube map is synthesized here and
sliced into the six faces an OpenGL GL_TEXTURE_CUBE_MAP expects. Because every
texel maps to a 3D direction evaluated by one continuous function, the six faces
line up seamlessly at their shared edges."""
import numpy as np
from PIL import Image
import os, sys

N = 512                      # face resolution
OUT = sys.argv[1] if len(sys.argv) > 1 else "."
os.makedirs(OUT, exist_ok=True)

# --- value noise on a 3D direction (seamless on the sphere) ------------------
def hash3(ix, iy, iz):
    h = (ix * 374761393 + iy * 668265263 + iz * 2147483647) & 0xffffffff
    h = (h ^ (h >> 13)) * 1274126177 & 0xffffffff
    return ((h ^ (h >> 16)) & 0xffff) / 65535.0

def vnoise(p):              # p: (...,3) float array, lattice value noise
    i = np.floor(p).astype(np.int64)
    f = p - i
    w = f * f * (3 - 2 * f)                       # smoothstep weights
    c = {}
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                c[(dx, dy, dz)] = hash3(i[..., 0] + dx, i[..., 1] + dy, i[..., 2] + dz)
    x00 = c[(0,0,0)]*(1-w[...,0]) + c[(1,0,0)]*w[...,0]
    x10 = c[(0,1,0)]*(1-w[...,0]) + c[(1,1,0)]*w[...,0]
    x01 = c[(0,0,1)]*(1-w[...,0]) + c[(1,0,1)]*w[...,0]
    x11 = c[(0,1,1)]*(1-w[...,0]) + c[(1,1,1)]*w[...,0]
    y0 = x00*(1-w[...,1]) + x10*w[...,1]
    y1 = x01*(1-w[...,1]) + x11*w[...,1]
    return y0*(1-w[...,2]) + y1*w[...,2]

def fbm(d, oct=5):
    s = np.zeros(d.shape[:-1]); a = 0.5; freq = 2.0
    for _ in range(oct):
        s += a * vnoise(d * freq)
        freq *= 2.0; a *= 0.5
    return s

SUN = np.array([0.35, 0.55, 0.75]); SUN /= np.linalg.norm(SUN)

def sky(d):                 # d: (...,3) unit directions -> (...,3) rgb 0..1
    d = d / np.linalg.norm(d, axis=-1, keepdims=True)
    y = np.clip(d[..., 1], -1, 1)
    up = np.clip(y, 0, 1)
    # vertical sky gradient: hazy horizon -> deep zenith blue
    horizon = np.array([0.78, 0.86, 0.92])
    zenith  = np.array([0.17, 0.38, 0.72])
    t = up ** 0.55
    col = horizon*(1 - t)[..., None] + zenith*t[..., None]
    # clouds (only in the sky hemisphere, faded near horizon)
    cl = fbm(d * 2.2 + 3.1)
    cl = np.clip((cl - 0.52) * 3.2, 0, 1) * np.clip(y * 3.0, 0, 1)
    cloud = np.array([1.0, 1.0, 1.0])
    col = col*(1 - 0.85*cl[..., None]) + cloud*(0.85*cl[..., None])
    # sun disc + glow
    cs = np.clip((d * SUN).sum(-1), 0, 1)
    glow = cs ** 90 * 1.3 + cs ** 8 * 0.18
    col = col + np.array([1.0, 0.95, 0.8]) * glow[..., None]
    # ground hemisphere: muted olive plane fading to horizon haze
    gcol = np.array([0.33, 0.30, 0.24])
    gmix = np.clip(-y * 3.0, 0, 1)[..., None]
    gtex = (0.85 + 0.3*fbm(d*6.0))[..., None]
    col = col*(1 - gmix) + (gcol*gtex)*gmix
    return np.clip(col, 0, 1)

def face_dirs(face, n):
    j, i = np.meshgrid(np.arange(n), np.arange(n))     # i=row(py), j=col(px)
    s = (2*(j+0.5)/n) - 1.0
    t = (2*(i+0.5)/n) - 1.0
    o = np.ones_like(s)
    if   face == "posx": d = np.stack([ o, -t, -s], -1)
    elif face == "negx": d = np.stack([-o, -t,  s], -1)
    elif face == "posy": d = np.stack([ s,  o,  t], -1)
    elif face == "negy": d = np.stack([ s, -o, -t], -1)
    elif face == "posz": d = np.stack([ s, -t,  o], -1)
    elif face == "negz": d = np.stack([-s, -t, -o], -1)
    return d

for face in ["posx", "negx", "posy", "negy", "posz", "negz"]:
    d = face_dirs(face, N)
    img = (sky(d) * 255).astype(np.uint8)
    Image.fromarray(img, "RGB").save(os.path.join(OUT, face + ".png"))
    print("wrote", face + ".png")
print("done")
