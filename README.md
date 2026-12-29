# pathtracer

CPU path tracer: a white glossy-plastic cube lit by two neon-glowing square frames that
counter-rotate around it — a 2x2 red one and a larger 3x3 blue one (12 s period each,
pitching about the horizontal axis through the cube center — equatorial rings) — seen from
a static camera.
All rendering is computed on the CPU (no GPU). Frame rate trades off against `--spp`/resolution by design.

## Build

Requires CMake >= 3.20 and a C++20 compiler.

    cmake -B build
    cmake --build build -j
    ctest --test-dir build

Local toolchain (this workstation — MSVC, no system CMake; run from a Developer
Command Prompt or after `vcvarsall.bat x64`, VS 18 Community at
`E:\Programs\Microsoft Visual Studio\18\Community`):

    set CMAKE="E:\Programs\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
    %CMAKE% -B build -G Ninja ^
        -DCMAKE_MAKE_PROGRAM="E:/Programs/Microsoft Visual Studio/18/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja/ninja.exe" ^
        -DSDL2_DIR=E:/Repositories/pathtracing/third_party/sdl2-msvc/cmake
    %CMAKE% --build build

(The SDL2 prefix is rebuilt from the local source with `third_party\build_sdl2_msvc.cmd`;
the old MinGW-built `third_party\sdl2` prefix is not MSVC-compatible. See AGENTS.md
"Toolchain notes" for details.)

SDL2 is optional. If `find_package(SDL2)` fails, frames are written to `frames/` as PPM files
(and the window falls back to the same PPM output if it cannot open).
On this machine SDL2 is built from source into a local prefix:

    -DSDL2_DIR=D:/Projects/pathtracing/third_party/sdl2/lib/cmake/SDL2

(see `third_party/build_sdl2.ps1` for the rebuild recipe; `third_party/` is gitignored).
OpenMP is used for row-parallel sampling when available.

## Run

    build\pathtracer.exe                     # window (SDL2) or frames/ PPMs; real-time (spp 4, blend on)
    build\pathtracer.exe --spp 32 --width 1280 --height 720
    build\pathtracer.exe --frames 1 --out out --spp 64   # one still to out/frame_0001.ppm
    build\pathtracer.exe --time 0.0 --frames 1 --out smoke8   # deterministic still (both rings face-on)
    build\pathtracer.exe --no-accumulate     # disable the temporal blend (window mode blends by default)

Scene: unit white cube (glossy plastic — a white diffuse base with a pearl-level GGX
microfacet sheen that mirrors the scene) at the origin; a 2x2 m neon-glowing red frame (4 thin emissive boxes, an equatorial
ring — its plane passes through the cube center, `z = 0` locally) pitches
about the horizontal X axis, one full wobble every 12 s (face-on at t = 0, edge-on at
t = 3 / 9 s, inverted at t = 6 s); static camera at `(0, 2, 9)` looking at the origin.
Milestone 8 adds a second, larger 3x3 m **blue** neon ring around the same center that
**counter-rotates** (red by +θ, blue by −θ, same 12 s period); it is larger so the two
rings never intersect. Materials (Milestone 4, `docs/plan-materials.md`): the cube is white glossy plastic (diffuse
base + a pearl-level GGX microfacet sheen that mirrors the scene) and the frames neon glows
(emission). A strong neutral ambient fill light (Milestone 5) — a vertical-gradient environment
light, NEE'd — illuminates the cube so it reads as a bright white object; the background stays
black (the empty void reflects nothing) and the neon rings remain the only saturated (red/blue)
source. The rings' casts show up on the glossy cube as a distinct red reflection band across
its top face (Milestones 6–7, `docs/plan-reflections.md`) plus a blue cast from the blue ring
(Milestone 8).
Window mode defaults to `--spp 4` with temporal accumulation on (explicit `--spp`
overrides the default); PPM mode keeps the `--spp 8` default and blends only with
`--accumulate`.
