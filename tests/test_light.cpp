#include "check.h"

#include <random>

#include "scene/scene.h"

// M8 layout: two rings -- red (half 1.0) and blue (half 1.5, larger so the
// counter-rotating rings never intersect) -- 9 boxes total (4 red bars +
// 4 blue bars + cube). Each ring's sampled points lie on its plane
// (normal.p = kFrameZ + t/2) and on one of its four bars (not in the hole),
// and the bar distribution is roughly uniform.
int main() {
    const Scene scene;
    CHECK(scene.boxes.size() == 9);
    // red: 2*(2*0.06) + 2*(0.06*1.88) = 0.24 + 0.2256 = 0.4656
    CHECK_NEAR(scene.rings[0].area, 0.4656f, 1e-4f);
    // blue: 2*(2*1.5*0.06) + 2*(0.06*2.88) = 0.36 + 0.3456 = 0.7056
    CHECK_NEAR(scene.rings[1].area, 0.7056f, 1e-4f);

    // M8: the blue ring is the counter-rotating partner of the red one --
    // a neon material with the blue channel dominant (symmetric to the red
    // ring's (96, 0.18, 0.12), hue rotated: (0.12, 0.18, 96)).
    CHECK(scene.frame2Mat.isEmissive());
    CHECK(scene.frame2Mat.emission.z > scene.frame2Mat.emission.x);
    CHECK(scene.frame2Mat.emission.z > scene.frame2Mat.emission.y);
    CHECK_NEAR(scene.frame2Mat.emission.z, 96.0f, 1e-4f);

    std::mt19937 rng(7);
    for (int ri = 0; ri < 2; ++ri) {
        const auto& ring = scene.rings[ri];
        const float h = ring.half;
        const float inner = h - Scene::kFrameT;  // bar inner edge
        const float m = 1e-4f;                   // classification margin
        int counts[4] = {0, 0, 0, 0};
        for (int i = 0; i < 20000; ++i) {
            const Vec3 p = ring.samplePoint(rng);
            // Plane test (rotation-invariant): normal.p = (0,0,1).local = kFrameZ + t/2.
            CHECK_NEAR(ring.normal.dot(p), Scene::kFrameZ + Scene::kFrameT * 0.5f, 1e-5f);
            const float ax = std::fabs(p.x), ay = std::fabs(p.y);
            CHECK(ax <= h + 1e-4f && ay <= h + 1e-4f);
            CHECK(!((ax < inner - m) && (ay < inner - m)));  // on a bar, not in the hole
            if (p.y < -(inner - m)) counts[0]++;
            else if (p.y > (inner - m)) counts[1]++;
            else if (p.x < 0.f) counts[2]++;
            else if (p.x > 0.f) counts[3]++;
            else CHECK(false);
        }
        CHECK(counts[0] > 1000);
        CHECK(counts[1] > 1000);
        CHECK(counts[2] > 1000);
        CHECK(counts[3] > 1000);
    }
    return checkFinish();
}
