# CST-310 Project 10 — Advanced Shaders 2

### Environment, Parallax, and Bump Mapping with a Fly-Around Virtual Camera

---

**Student:** Mohamed Mohamady
**Course:** CST-310 — Graphics Processing
**Institution:** Grand Canyon University, College of Engineering and Technology
**Instructor:** Professor Citro
**Project:** Project 10 — Advanced Shaders 2 (final project; continuation of Project 9)
**Repository:** https://github.com/MohamedMohamady125/project10.git
**Navigation video (Loom):** https://www.loom.com/share/1cf7ba4eb21546eab7256402af0f011a

---

## Table of Contents

1. [Abstract](#1-abstract)
2. [Theoretical Background](#2-theoretical-background)
3. [Mathematical Functions and Models](#3-mathematical-functions-and-models)
4. [Programming Concepts and Architecture](#4-programming-concepts-and-architecture)
5. [The Three Mapping Effects](#5-the-three-mapping-effects)
6. [The Fly-Around Virtual Camera (Part B)](#6-the-fly-around-virtual-camera-part-b)
7. [Aesthetic Decisions](#7-aesthetic-decisions)
8. [Build and Run Instructions](#8-build-and-run-instructions)
9. [Controls](#9-controls)
10. [Screenshots](#10-screenshots)
11. [File Manifest](#11-file-manifest)
12. [Note on the Cube-Map Source](#12-note-on-the-cube-map-source)
13. [References](#13-references)

---

## 1. Abstract

This project continues Project 9 by replacing the procedural per-object shading
with three distinct **texture-based advanced shaders**, one per object, and a
**keyboard-driven virtual camera** that flies around the scene so each effect can
be inspected from any angle. The same three primitives sit on a checkerboard
ground under a cube-mapped sky:

| Object | Effect | Shader files | Source textures |
|--------|--------|--------------|-----------------|
| **Sphere** | Environment Mapping (Cube Mapping) | `shaders/envmap.vs` / `.frag` | six sky cube-map faces |
| **Cube** | Parallax (Occlusion) Mapping | `shaders/parallax.vs` / `.frag` | `Bump-Map.jpg`, `Bump-Picture.jpg` |
| **Cylinder** | Bump Mapping | `shaders/bump.vs` / `.frag` | `Bump-Map.jpg`, `Bump-Picture.jpg` |
| Ground | Image-textured checkerboard | `shaders/ground.vs` / `.frag` | `textures/checker.png` |
| Sky | Cube-map background | `shaders/skybox.vs` / `.frag` | six sky cube-map faces |

The program is written in modern (core-profile) OpenGL 3.3, using the same
toolchain as the CST-310 examples: **GLFW** for the window and keyboard, **GLEW**
for the OpenGL entry points, and a small `Shader` class that loads a vertex
(`.vs`) and fragment (`.frag`) pair from disk. All geometry is generated in code
with per-vertex tangents; images are loaded with the public-domain `stb_image`
header. No GLM is used — a compact column-major `mat4` / `mat3` / `vec3` helper
set keeps every matrix operation explicit.

---

## 2. Theoretical Background

All three effects share one goal: make a surface look far more detailed than its
underlying triangle mesh actually is, by doing extra work **per fragment** in the
fragment shader instead of adding geometry.

* **Environment mapping** (Blinn & Newell, 1976; Greene, 1986) stores the
  surrounding scene in a texture indexed by direction. A **cube map** is six
  square textures arranged as the faces of a cube; a 3-D direction vector selects
  a face and a texel on it. Reflecting the eye ray about the surface normal and
  looking up the cube map produces a convincing mirror reflection without ray
  tracing.

* **Bump mapping** (Blinn, 1978) leaves the geometry smooth but perturbs the
  **surface normal** per fragment using a height field, so lighting reacts as if
  the surface had real relief. It changes shading only — the silhouette stays
  smooth.

* **Parallax mapping** / **parallax occlusion mapping** (Kaneko et al., 2001;
  Policarpo et al., 2005; Tatarchuk, 2006) goes one step further: it also
  **shifts the texture coordinate** along the view direction according to the
  height field, so nearer bumps appear to move in front of farther ones as the
  camera moves. This adds genuine motion parallax to a flat polygon.

The common mathematical tool behind bump and parallax mapping is **tangent
space**: a per-fragment coordinate frame `(T, B, N)` where `T` (tangent) is the
texture's +U direction, `B` (bitangent) is +V, and `N` is the geometric normal.
Working in this frame lets a single height texture light any surface regardless
of its orientation in the world.

---

## 3. Mathematical Functions and Models

Every formula below is implemented either in `src/main.cpp` (CPU-side math) or in
the GLSL shaders (per-fragment math).

### 3.1 Transformation pipeline

Each vertex is taken from object space to clip space with the standard product

```
gl_Position = Projection · View · Model · position
```

* **Model** is built from `translate`, `scale`, and `rotX/Y/Z` (`src/main.cpp`).
  Example — the cube is placed and enlarged with
  `Model = Translate(0, 1.1, 0) · Scale(2, 2, 2)`.
* **View** is the inverse of the camera's world transform (see §6).
* **Projection** is a right-handed perspective matrix identical in convention to
  `gluPerspective`, with `f = 1/tan(fovy/2)`:

```
[ f/aspect  0    0                         0                        ]
[ 0         f    0                         0                        ]
[ 0         0   (zfar+znear)/(znear-zfar) (2·zfar·znear)/(znear-zfar)]
[ 0         0   -1                         0                        ]
```

### 3.2 The normal matrix

Normals cannot be transformed by the model matrix when it contains non-uniform
scale (the cylinder uses `Scale(0.9, 2.0, 0.9)`). The correct transform is the
**inverse transpose** of the upper-left 3×3:

```
N_world = transpose(inverse(mat3(Model))) · N_object
```

This is computed in `normalMatrix()` via the cofactor/determinant method and
uploaded as the `normalMatrix` uniform. For the uniformly scaled sphere and cube
it reduces to the rotation part, but computing it generally keeps lighting
correct on the stretched cylinder.

### 3.3 Reflection and refraction (sphere)

With incident eye ray `I = normalize(fragPos − eyePos)` and unit normal `N`:

* **Reflection** (law of reflection): `R = I − 2(N·I)N`, GLSL `reflect(I, N)`.
* **Refraction** (Snell's law), air→glass `η = 1/1.33`: GLSL `refract(I, N, η)`.
* **Fresnel** (Schlick's approximation) blends them so grazing angles are more
  mirror-like:

```
F = F0 + (1 − F0)·(1 − cosθ)^5 ,   F0 ≈ 0.25,   cosθ = max(dot(−I, N), 0)
finalColor = mix(refractionColor, reflectionColor, F)
```

### 3.4 TBN basis (cube and cylinder)

Per vertex, with interpolated normal `N` and tangent `T`:

```
N = normalize(normalMatrix · aNormal)
T = normalize(normalMatrix · aTangent)
T = normalize(T − (T·N)·N)        // Gram–Schmidt: make T ⟂ N
B = cross(N, T)
TBN = [T B N]                     // tangent → world
```

Because `TBN` is orthonormal, its **transpose** maps world → tangent space, which
is used to bring the eye, light, and fragment positions into tangent space.

### 3.5 Normal from a height field (bump and parallax lighting)

The height map is a scalar field `H(u, v)`. Its gradient gives slopes; the
tangent-space normal is the (−slope_u, −slope_v, 1) vector, estimated with
**central differences** over neighbouring texels:

```
dHu = H(u+Δu, v) − H(u−Δu, v)
dHv = H(u, v+Δv) − H(u, v−Δv)
N_tangent = normalize( vec3(−dHu·s, −dHv·s, 1) )
```

where `s` is a strength scalar (`bumpStrength` ≈ 6 for the cylinder). Example: at
a mortar groove, `H` drops sharply, so `dHu`/`dHv` are large and `N` tilts toward
the groove wall, darkening it under the light.

### 3.6 Parallax occlusion ray march (cube)

The height map is treated as a depth slab of thickness `heightScale`. The
tangent-space view direction `V` is marched in `n` equal depth layers; at each
layer the stored depth `1 − H` is compared with the current ray depth until the
ray crosses below the surface. The total UV shift over the slab is

```
P = (V.xy / V.z) · heightScale
```

stepped as `dUV = P / n`. One linear interpolation between the last two layers
(the "occlusion" step) yields the final parallax-corrected UV used to sample the
diffuse map. The number of layers scales from 16 (head-on) to 48 (grazing), so
the march is accurate where the shift is largest.

### 3.7 Blinn–Phong lighting (cube, cylinder, ground)

With tangent-space light `L`, view `V`, half-vector `H = normalize(L + V)`, and
perturbed normal `N`:

```
diffuse  = max(dot(N, L), 0)
specular = pow(max(dot(N, H), 0), shininess) · ks
color    = base·(ambient + kd·diffuse) + specular
```

### 3.8 Cube-map direction mapping

Each cube-map texel corresponds to a 3-D direction. For face parameters
`s, t ∈ [−1, 1]`, the six faces map, per the OpenGL specification, e.g.
`+X → (1, −t, −s)`, `−Z → (−s, −t, −1)`. The generator script
(`gen_cubemap.py`, archived under `docs/`) inverts this to synthesize six
seamless faces, and the skybox shader samples the cube map directly with the
interpolated direction.

### 3.9 Smootherstep easing (camera tour)

The automated tour eases each camera gesture with Ken Perlin's smootherstep,
`6x⁵ − 15x⁴ + 10x³`, which has zero first and second derivatives at both ends, so
each move starts and stops without a visible jerk.

---

## 4. Programming Concepts and Architecture

* **Core-profile OpenGL 3.3** with a forward-compatible context (required on
  macOS). All drawing uses VAOs/VBOs and GLSL programs — no fixed-function calls.
* **`Shader` class** (`src/Shader.h`) loads, compiles, links, and error-checks a
  `.vs`/`.frag` pair and exposes `setInt/setFloat/setVec3/setMat3/setMat4`.
  Five programs are created, one per surface type.
* **Interleaved vertex format**, 11 floats:
  `[pos.xyz | normal.xyz | uv.xy | tangent.xyz]` (attribute locations 0–3). The
  tangent is generated analytically per primitive (cube: face +U edge; sphere:
  d(pos)/d(longitude); cylinder: circumferential direction).
* **Texture loading** with `stb_image`: 2-D maps are flipped to OpenGL's
  bottom-left origin and mip-mapped with `GL_REPEAT` wrapping; the cube map is
  loaded unflipped with `GL_CLAMP_TO_EDGE` in the OpenGL face order
  `+X, −X, +Y, −Y, +Z, −Z`.
* **One render path** (`renderScene()`) is shared by the interactive loop, the
  screenshot mode, and the video recorder, so all three show exactly the same
  scene. The skybox is drawn first with `glDepthFunc(GL_LEQUAL)` and
  `gl_Position = pos.xyww` so it sits on the far plane behind everything.

---

## 5. The Three Mapping Effects

### 5.1 Sphere — Environment (Cube) Mapping — `shaders/envmap.*`
The sphere reflects the sky cube map like polished chrome. The fragment shader
reflects the eye ray about the world-space normal, samples the cube map, and
blends in a faint refraction term with a Schlick Fresnel weight for a glassy
look. As the camera flies around, the reflected sun and clouds slide across the
ball — the signature of a working environment map.

### 5.2 Cube — Parallax (Occlusion) Mapping — `shaders/parallax.*`
Each face shows the brick picture with **real-looking depth**. The view ray is
marched through the height slab in tangent space; the resulting UV shift makes
bricks occlude the mortar between them, and the height-derived normal lights the
relief with Blinn–Phong. The effect is strongest when the camera dollies in and
views the face at a glancing angle.

### 5.3 Cylinder — Bump Mapping — `shaders/bump.*`
The smooth cylinder wall looks carved from stone. The normal is perturbed per
fragment from the height-field gradient (central differences) and lit with
Blinn–Phong; the geometry and silhouette stay perfectly smooth, which is exactly
what distinguishes bump mapping from parallax mapping.

---

## 6. The Fly-Around Virtual Camera (Part B)

The camera is a position `eye` plus Euler angles `yaw`, `pitch`, `roll`. Its
world transform and the view matrix are

```
cameraWorld = Translate(eye) · Ry(yaw) · Rx(pitch) · Rz(roll)
view        = transpose(rotation) · Translate(−eye)
```

The transpose inverts the (orthonormal) rotation and `Translate(−eye)` inverts the
position, giving the inverse of the camera's world transform without a general
matrix inverse. The keyboard (`key_callback`) drives slides on X/Y/Z and
pitch/yaw/roll per the resource-guide control table (see §9). A separate
`viewRot()` returns the rotation-only view used to keep the sky infinitely far
away. An automated `--tour` mode animates the same camera along eased keyframes
and records the result to an MP4 for the submission video.

---

## 7. Aesthetic Decisions

* **A clear left-to-right reading order** — sphere, cube, cylinder — so the three
  effects are compared at a glance, applying the *Serial Position* principle
  (the distinct chrome sphere anchors the start of the row).
* **One standout material per object** (*Von Restorff*): the mirrored sphere, the
  deep parallax brick, and the carved bump cylinder each read as visibly
  different techniques rather than three near-identical textures.
* **A neutral black/white checkerboard and a calm blue sky** keep attention on
  the mapped objects and give the reflections and relief something legible to
  play against (the checker also makes camera motion easy to perceive).
* **Smoothed camera motion** (smootherstep) and held beats between gestures make
  the fly-through readable instead of frantic — feedback that stays within a
  comfortable, continuous flow.

---

## 8. Build and Run Instructions

See also `instructions.txt`.

### Software requirements
* A C++11 compiler (`clang++` on macOS, `g++` on Linux)
* OpenGL 3.3 core profile
* **GLFW 3** (window + keyboard)
* **GLEW** (modern OpenGL entry points)
* **ffmpeg** (only for `make tour`, to record the video)

The `stb_image` / `stb_image_write` headers are vendored in `src/` — no extra
install. The brick textures and the six cube-map faces ship in `textures/`.

### Install the libraries
```bash
# macOS (Homebrew)
brew install glfw glew ffmpeg
# Linux (Debian/Ubuntu)
sudo apt install build-essential libglfw3-dev libglew-dev ffmpeg
```

### Build and run (from the project root, so the asset paths resolve)
```bash
make            # build the 'project10' executable
make run        # build, then run interactively
./project10     # run directly
make shots      # write the four screenshots into screenshots/
make tour       # record project10_tour.mp4
make clean      # remove the executable
```

---

## 9. Controls

| Key | Action |
|-----|--------|
| → / ← | slide camera ±1 on X |
| ↑ / ↓ | slide camera ±1 on Y |
| Shift + ↑ / ↓ | slide camera ±1 on Z (in / out) |
| Ctrl + ↑ / ↓ | pitch ∓2° |
| Ctrl + → / ← | yaw ±2° |
| `<` / `>` | roll ±2° |
| `r` | reset to the default pose |
| `Esc` | quit |

*macOS note:* some desktops reserve **Ctrl + Arrow** for Mission Control. If the
Ctrl combinations do not reach the app, free them in
*System Settings → Keyboard → Keyboard Shortcuts → Mission Control*.

---

## 10. Screenshots

| File | View |
|------|------|
| `screenshots/overview.png` | all three objects on the checkerboard under the sky |
| `screenshots/sphere_envmap.png` | environment-mapped sphere close-up |
| `screenshots/cube_parallax.png` | parallax-mapped cube close-up |
| `screenshots/cylinder_bump.png` | bump-mapped cylinder close-up |

### Navigation video

The fly-through across the checkerboard past the three mapped objects is on Loom:

**▶ https://www.loom.com/share/1cf7ba4eb21546eab7256402af0f011a**

The same recording is also committed as `project10_tour.mp4`.

---

## 11. File Manifest

```
src/main.cpp .......... GL setup, math, geometry (+tangents), camera, textures,
                        the five render passes, screenshot + tour recorders
src/Shader.h .......... loads/compiles/links a .vs + .frag pair; uniform setters
src/stb_image.h ....... public-domain image loader (vendored)
src/stb_image_write.h . public-domain PNG writer (vendored, for screenshots)
shaders/skybox.*  ..... cube-map background
shaders/envmap.*  ..... environment (cube) mapping — sphere
shaders/parallax.* .... parallax occlusion mapping — cube
shaders/bump.*    ..... bump mapping — cylinder
shaders/ground.*  ..... image-textured checkerboard (samples textures/checker.png)
textures/checker.png .. black/white checkerboard ground texture
textures/diffuse.jpg .. colour brick (copy of Bump-Picture.jpg)
textures/height.jpg ... grayscale relief (copy of Bump-Map.jpg)
textures/cubemap/ ..... posx/negx/posy/negy/posz/negz.png (the six sliced faces)
Bump-Map.jpg, Bump-Picture.jpg  the original provided source images
Makefile .............. build rules (macOS + Linux)
instructions.txt ...... quick-start and software requirements
README.md ............. this document
screenshots/ .......... execution screenshots
project10_tour.mp4 .... navigation video
docs/gen_cubemap.py ... the cube-map face generator (reproducibility)
```

---

## 12. Note on the Cube-Map Source

The assignment directs the use of a cube map from the Humus repository
(`humus.name`), sliced into six faces. At the time this project was built the
Humus site was unavailable (every texture URL returned the hosting provider's
parked page rather than a download). To keep the environment-mapping requirement
fully satisfiable and reproducible, a **comparable six-face sky cube map was
synthesized** by `docs/gen_cubemap.py`, which evaluates one continuous sky model
(gradient sky, sun disc and glow, procedural clouds, and a ground hemisphere)
along the exact per-face direction vectors the OpenGL cube-map specification
defines. Because all six faces come from a single continuous function sampled in
world directions, they align **seamlessly** at their shared edges — the same
property a correctly sliced Humus cross would have. The faces are stored in
`textures/cubemap/` and loaded in OpenGL face order. If you later obtain a Humus
cube map, drop its six faces into that folder with the same names and rebuild; no
code change is required.

---

## 13. References

Blinn, J. F. (1978). Simulation of wrinkled surfaces. *ACM SIGGRAPH Computer
Graphics, 12*(3), 286–292. https://doi.org/10.1145/965139.507101

Blinn, J. F., & Newell, M. E. (1976). Texture and reflection in computer
generated images. *Communications of the ACM, 19*(10), 542–547.
https://doi.org/10.1145/360349.360353

Greene, N. (1986). Environment mapping and other applications of world
projections. *IEEE Computer Graphics and Applications, 6*(11), 21–29.
https://doi.org/10.1109/MCG.1986.276658

Kaneko, T., Takahei, T., Inami, M., Kawakami, N., Yanagida, Y., Maeda, T., &
Tachi, S. (2001). Detailed shape representation with parallax mapping. In
*Proceedings of the ICAT 2001* (pp. 205–208).

Khronos Group. (2017). *OpenGL 4.6 core profile specification*. The Khronos
Group. https://www.khronos.org/registry/OpenGL/specs/gl/glspec46.core.pdf

Perlin, K. (2002). Improving noise. *ACM Transactions on Graphics, 21*(3),
681–682. https://doi.org/10.1145/566654.566636

Policarpo, F., Oliveira, M. M., & Comba, J. L. D. (2005). Real-time relief
mapping on arbitrary polygonal surfaces. In *Proceedings of the 2005 Symposium on
Interactive 3D Graphics and Games* (pp. 155–162).
https://doi.org/10.1145/1053427.1053453

Tatarchuk, N. (2006). Dynamic parallax occlusion mapping with approximate soft
shadows. In *Proceedings of the 2006 Symposium on Interactive 3D Graphics and
Games* (pp. 63–69). https://doi.org/10.1145/1111411.1111423

Vries, J. de. (2020). *Learn OpenGL: Learn modern OpenGL graphics programming*.
https://learnopengl.com

Barrett, S. (n.d.). *stb single-file public domain libraries* [Computer
software]. GitHub. https://github.com/nothings/stb
