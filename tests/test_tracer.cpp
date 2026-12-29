#include "check.h"

#include "render/tracer.h"
#include "scene/camera.h"
#include "scene/scene.h"

// Fresh Engine per sample (deterministic per seed), averaged over spp rays.
static Vec3 average(const Scene& scene, const Camera& cam, float s, float t, int spp, unsigned baseSeed) {
    Vec3 acc(0, 0, 0);
    for (int i = 0; i < spp; ++i) {
        Engine eng(scene, baseSeed + (unsigned)i * 101);
        acc = acc + eng.rayColor(cam.ray(s, t));
    }
    return acc * (1.f / (float)spp);
}

int main() {
    // M3 layout: static camera above the scene looking down at the origin; the
    // 2x2 emissive frame ring is centered on the cube center (ring plane
    // through the origin, light at z = +0.03) and pitches about the world X
    // axis; the ctor default is theta = 0 (face-on to the camera). M8: a
    // second, LARGER blue ring (half-extent 1.5, area 0.7056 vs the red
    // ring's 0.4656) counter-rotates around the same center -- at theta = 0
    // it is coplanar with the red ring, enclosing it. The center pixel
    // (s = t = 0.5) is the camera's look direction, which hits the cube's
    // +z face (z = 0.5) at (0, y ~ 0.206) -- inside the face, and at
    // theta = 0 that face is never lit by either ring (see FRONT-FACE).
    const Camera cam(Vec3(0, 2, 9), Vec3(0, 0.1f, 0), Vec3(0, 1, 0), 1.0f, 50.f * kPi / 180.f);

    // LIT: theta = 0. The cube's +z face (facing the camera) is never lit by
    // the rings (every light point has z < 0.5), but the front half of the
    // top face (z > 0.03) is lit by both rings. The pixel
    // (s = 0.5, t = 0.54003608) is the ray passing exactly through the
    // top-face point (0, 0.5, 0.3): it grazes just above the front face's
    // top edge (y ~ 0.534 where it crosses z = 0.5), so the top face is the
    // first hit (row ~ 173 of a 320x320 image).
    // M7: the cube is white GLOSSY plastic (F0 = 0.15, roughness 0.30) and
    // the ring red is 96.0, so the top face reads BRIGHT WHITE with a strong
    // red reflection band (the ring's microfacet-sheen reflection; the
    // geometric mirror ray of every face points into the void, so no true
    // mirror image exists -- see docs/plan-reflections.md).
    // M8: the blue ring (emission (0.12, 0.18, 96.0)) adds its own cast: its
    // 96-channel lands on the top face, lifting z above y. The red ring
    // still dominates the x channel (its bars sit closer to the cube than
    // the blue ring's, which wins over the blue ring's 1.5x area), so the
    // red lead survives. Probed (64 spp, 64 seeds, MSVC): x in [1.940,
    // 2.690] mean 2.356, y in [1.244, 1.395], z in [1.503, 1.836], x - y in
    // [0.669, 1.354] (mean 1.033), x/y in [1.50, 2.03]; min z > max y and
    // min x > max z over all seeds. A ring reverted to M6's 32.0 erodes the
    // red lead to x - y ~ 0.4; a broken red ring erodes it to ~0 (x - y
    // goes negative -- the blue ring's tiny green contribution dominates);
    // a broken blue ring drops z to the ambient/red level (z < y); a broken
    // ambient drops x to the ring-only level; a doubled term pushes x past
    // ~4.5.
    {
        Scene sceneLit;  // ctor leaves both rings at theta = 0
        const Vec3 lit11 = average(sceneLit, cam, 0.5f, 0.54003608f, 64, 11);
        const Vec3 lit211 = average(sceneLit, cam, 0.5f, 0.54003608f, 64, 211);
        for (int i = 0; i < 2; ++i) {
            const Vec3 lit = (i == 0 ? lit11 : lit211);
            CHECK(lit.x > 1.5f);      // bright: ambient fills the face white (M6 floor, still valid)
            CHECK(lit.x < 3.6f);      // not doubled (a doubled ambient pushes x past ~4.5)
            CHECK(lit.x - lit.y > 0.45f);  // the strong red reflection band (probed min 0.669); a ring reverted to M6's 32.0 (x-y ~ 0.4) or a broken ring (~0) erodes it
            CHECK(lit.x > 1.2f * lit.y);   // x/y probed min ~1.50; the red lead is large (M6's floor was 1.05)
            CHECK(lit.x > lit.z);    // the red ring still out-radiates the blue ring on the x channel (closer bars; probed margin >= 0.10)
            CHECK(lit.z > lit.y);    // M8: the blue ring's cast -- its 96-channel lifts z above y (probed min z > max y)
        }
    }

    // FRONT-FACE (M3 "SHADOW"): theta = 0. The center pixel hits the front
    // face (z = 0.5), where every point of BOTH rings has cosL < 0 (at
    // theta = 0 both rings lie in the z = 0 plane, behind the face) and both
    // scatter lobes emit only into its outward +z hemisphere, which never
    // reaches the rings (z <= 0.03) -- so the face is unlit by the neon
    // rings. M5: the strong neutral ambient fill (NEE'd, and visible to this
    // face through the +z hemisphere the rings can't occlude) lights it
    // BRIGHT WHITE. It must read as neutral white (y ~= x), NOT as either
    // ring's color, and stay bright. M7: white GLOSSY plastic (F0 = 0.15,
    // roughness 0.30); M8: the blue ring is coplanar with the red one at
    // theta = 0 and likewise never reaches this face. Probed (64 spp, 64
    // seeds, MSVC): x = y = z in [1.954, 2.056] -- pure neutral (x - y =
    // 0.0000 exactly, x/y = 1.0000), no ring color on this face. A broken
    // ambient drops x to exactly 0; a doubled ambient pushes it past ~4.5.
    {
        Scene sceneShadow;  // ctor leaves both rings at theta = 0
        const Vec3 sh12 = average(sceneShadow, cam, 0.5f, 0.5f, 64, 12);
        const Vec3 sh212 = average(sceneShadow, cam, 0.5f, 0.5f, 64, 212);
        for (int i = 0; i < 2; ++i) {
            const Vec3 sh = (i == 0 ? sh12 : sh212);
            CHECK(sh.x > 1.5f);              // bright: ambient fills it white
            CHECK(sh.x < 4.0f);              // ambient only, not doubled
            CHECK(sh.y > 0.9f * sh.x);       // neutral white, not the rings' red/blue
        }
    }

    // RED FRAME: primary ray aimed straight at the top bar's front-face
    // center (0, 0.97, +0.03) at theta = 0 (the bar's front face is the +z
    // side of the ring plane). The ray passes OVER the cube (at z = 0.5 it
    // is at y ~ 1.024 > 0.5), so the bar is the first hit, and an emissive
    // hit at bounce 0 returns the raw emission (96.0, 0.18, 0.12) with no MC
    // noise (measured exactly). M8: at theta = 0 the blue ring is coplanar
    // with the red one, but this ray crosses the ring plane only AT the red
    // bar (y = 0.97 there, outside the blue bar's y in [1.44, 1.5]), so the
    // blue ring neither blocks nor contaminates the hit.
    {
        Scene sceneFrame;  // ctor leaves both rings at theta = 0
        const Ray r{Vec3(0, 2, 9), (Vec3(0, 0.97f, 0.03f) - Vec3(0, 2, 9)).unit()};
        Vec3 acc(0, 0, 0);
        for (int i = 0; i < 8; ++i) {
            Engine eng(sceneFrame, 13u + (unsigned)i * 101);
            acc = acc + eng.rayColor(r);
        }
        const Vec3 framePix = acc * (1.f / 8.f);
        CHECK(framePix.x > 90.0f);  // emission x = 96.0
        CHECK_NEAR(framePix.x, 96.0f, 1e-6f);
        CHECK_NEAR(framePix.y, 0.18f, 1e-4f);
        CHECK_NEAR(framePix.z, 0.12f, 1e-4f);
    }

    // BLUE FRAME (M8): primary ray aimed straight at the BLUE ring's top
    // bar front-face center (0, 1.47, +0.03) at theta = 0. The ray passes
    // OVER the cube (at z = 0.5 it is at y ~ 1.498 > 0.5) and misses the
    // red ring entirely (the red bar's y in [0.94, 1.0] is crossed only at
    // t > 1, beyond the blue hit), so the blue bar is the first hit and the
    // bounce-0 emissive hit returns the raw emission (0.12, 0.18, 96.0)
    // exactly.
    {
        Scene sceneFrame2;  // ctor leaves both rings at theta = 0
        const Ray r{Vec3(0, 2, 9), (Vec3(0, 1.47f, 0.03f) - Vec3(0, 2, 9)).unit()};
        Vec3 acc(0, 0, 0);
        for (int i = 0; i < 8; ++i) {
            Engine eng(sceneFrame2, 17u + (unsigned)i * 101);
            acc = acc + eng.rayColor(r);
        }
        const Vec3 frame2Pix = acc * (1.f / 8.f);
        CHECK_NEAR(frame2Pix.x, 0.12f, 1e-6f);
        CHECK_NEAR(frame2Pix.y, 0.18f, 1e-6f);
        CHECK_NEAR(frame2Pix.z, 96.0f, 1e-4f);
    }

    return checkFinish();
}
