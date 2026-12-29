#include "check.h"

#include <cmath>
#include <random>

#include "scene/scene.h"

// M8 layout: two rings centered on the cube center (ring planes through the
// origin, kFrameZ = 0) -- red (half 1.0) and blue (half 1.5, larger so the
// counter-rotating rings never intersect). The red ring pitches by +theta and
// the BLUE ring by -theta about the world X axis (counter-rotation). For each
// test angle we verify both rings' normals and areas, that sampled light points
// lie on each ring's plane and on a bar (not in the hole), that each ring's
// bars carry that ring's rotation, and that the cube keeps the identity.

int main() {
    const float theta[3] = {0.f, 0.5f * kPi, kPi};
    // red normal  = rotX(theta) * (0,0,1)  = (0, -sin, cos)
    // blue normal = rotX(-theta) * (0,0,1) = (0, +sin, cos)
    const Vec3 expectedRed[3]  = {Vec3(0, 0, 1), Vec3(0, -1, 0), Vec3(0, 0, -1)};
    const Vec3 expectedBlue[3] = {Vec3(0, 0, 1), Vec3(0, 1, 0), Vec3(0, 0, -1)};

    for (int i = 0; i < 3; ++i) {
        Scene s;
        s.setFrameAngle(theta[i]);

        for (int ri = 0; ri < 2; ++ri) {
            const auto& ring = s.rings[ri];
            const Vec3& expected = (ri == 0 ? expectedRed[i] : expectedBlue[i]);
            CHECK_NEAR(ring.normal.x, expected.x, 1e-5f);
            CHECK_NEAR(ring.normal.y, expected.y, 1e-5f);
            CHECK_NEAR(ring.normal.z, expected.z, 1e-5f);

            // Area is rotation-invariant: the bars only rotate, they do not
            // rescale. red = 0.4656, blue = 0.7056.
            const float expectedArea = (ri == 0) ? 0.4656f : 0.7056f;
            CHECK_NEAR(ring.area, expectedArea, 1e-4f);

            // 2000 sampled points per ring per angle (distinct seeds).
            // Plane test: normal.dot(p) = (0,0,1).dot(local) = kFrameZ + t/2
            // for any orthonormal R, so it is rotation-invariant in world space.
            // Bar/hole test: done in the ring's LOCAL coordinates (q = R^T * p).
            const Mat3 Rinv = ring.R.transpose();
            const float h = ring.half, inner = h - Scene::kFrameT;
            std::mt19937 rng(0xC0FFEEu + 12345u * (unsigned)(i + 1) + 777u * (unsigned)ri);
            for (int k = 0; k < 2000; ++k) {
                const Vec3 p = ring.samplePoint(rng);
                CHECK_NEAR(ring.normal.dot(p), Scene::kFrameZ + Scene::kFrameT * 0.5f, 1e-4f);
                const Vec3 q = Rinv.mul(p);
                const float ax = std::fabs(q.x), ay = std::fabs(q.y);
                CHECK(ax <= h + 1e-4f && ay <= h + 1e-4f);
                CHECK(!((ax < inner - 1e-4f) && (ay < inner - 1e-4f)));  // on a bar, not in the hole
            }
        }

        // Red bars (boxes[0..3]) carry the red rotation, blue bars (boxes[4..7])
        // the blue one: R * (0,0,1) == that ring's normal (Mat3 has no operator==,
        // so compare the action on a probe vector).
        for (int k = 0; k < 8; ++k) {
            const int ri = k / 4;
            const Vec3 n = s.boxes[k]->R.mul(Vec3(0, 0, 1));
            CHECK_NEAR(n.x, s.rings[ri].normal.x, 1e-5f);
            CHECK_NEAR(n.y, s.rings[ri].normal.y, 1e-5f);
            CHECK_NEAR(n.z, s.rings[ri].normal.z, 1e-5f);
            CHECK(s.boxes[k]->T == Vec3(0, 0, 0));  // pitch about the origin, no shift
        }

        // The cube (boxes[8]) keeps the identity transform.
        const Vec3 cp = s.boxes[8]->R.mul(Vec3(1, 2, 3));
        CHECK_NEAR(cp.x, 1.f, 1e-6f);
        CHECK_NEAR(cp.y, 2.f, 1e-6f);
        CHECK_NEAR(cp.z, 3.f, 1e-6f);
        CHECK(s.boxes[8]->T == Vec3(0, 0, 0));
    }

    // M8: explicit counter-rotation check at a non-zero angle. rotX(a)*(0,1,0)
    // = (0, cos a, sin a) for the red ring; rotX(-a)*(0,1,0) = (0, cos a, -sin a)
    // for the blue one -- the z components are opposite (the rings tilt away
    // from each other), which is what "counter direction" means here.
    {
        Scene s;
        const float a = 0.7f;
        s.setFrameAngle(a);
        const Vec3 up(0, 1, 0);
        const Vec3 redUp = s.rings[0].R.mul(up);
        const Vec3 blueUp = s.rings[1].R.mul(up);
        CHECK_NEAR(redUp.y, std::cos(a), 1e-5f);
        CHECK_NEAR(redUp.z, std::sin(a), 1e-5f);
        CHECK_NEAR(blueUp.y, std::cos(a), 1e-5f);
        CHECK_NEAR(blueUp.z, -std::sin(a), 1e-5f);
        CHECK(std::fabs(redUp.z - blueUp.z) > 0.1f);  // genuinely opposite tilt
    }

    return checkFinish();
}
