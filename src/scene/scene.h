#pragma once
#include <algorithm>
#include <memory>
#include <random>
#include <vector>

#include "../math/mat3.h"
#include "../math/vec3.h"
#include "geometry.h"
#include "material.h"

struct Scene {
    // Ring plane passes through the cube center (frame center == cube center == pivot).
    static constexpr float kFrameZ = 0.0f;
    static constexpr float kFrameHalf = 1.0f;
    static constexpr float kFrameT = 0.06f;
    // M8: the blue ring is LARGER (half-extent 1.5 vs the red ring's 1.0), so
    // the two counter-rotating rings never intersect: the blue ring's closest
    // approach to the origin (its inner bar edge, 1.5 - 0.06 = 1.44) stays
    // outside the red ring's farthest point (corner, sqrt(2) * 1.0 ~= 1.4145)
    // for every pair of pitch angles. Equal-size rings would coincide at
    // theta = 0 and pass through each other as they counter-rotate.
    static constexpr float kFrame2Half = 1.5f;

    // M4: cube = white rough plastic (white diffuse + soft GGX sheen, satin);
    // frame = neon glow (pure emission). M6: the ring's red channel is 8x
    // brighter (4.0 -> 32.0) so its cast on the cube reads as a distinct red
    // glow. M7: the cube is now WHITE GLOSSY PLASTIC (pearl-level F0 = 0.15,
    // sheen roughness 0.30, was 0.04/0.40) -- a reflective surface that
    // mirrors the scene: the ring's cast concentrates into a strong red
    // reflection band across the top face (tone-mapped R-G ~ 30 levels, was
    // ~10) while the faces stay bright white. The ring red is 3x brighter
    // (32.0 -> 96.0, G/B unchanged -- the hue stays a deep saturated red and
    // the frame still tone-maps to a clamped bright red) so that reflection
    // band reads clearly. (True point mirrors of the ring on the cube are
    // geometrically impossible here -- every face's mirror ray points into
    // the void, the ring girdles the cube at its equator -- so the ring's
    // "reflection" is this sheen band; see docs/plan-reflections.md.)
    // M8: a second, BLUE neon ring (frame2Mat) counter-rotates around the
    // cube -- symmetric to the red (same 96.0 dominant channel, hue rotated:
    // (0.12, 0.18, 96.0)) and larger (kFrame2Half) so the rings never
    // intersect. Its cast adds a blue sheen to the cube's faces.
    Material cubeMat = Material::glossyWhite();
    Material frameMat = Material::neon({96.0f, 0.18f, 0.12f});
    Material frame2Mat = Material::neon({0.12f, 0.18f, 96.0f});

    // M5: ambient fill light -- a strong, neutral, vertical-gradient light that
    // illuminates the scene's surfaces so the cube reads as a BRIGHT WHITE
    // object. It is a light, not a visible sky: the tracer estimates its
    // contribution by NEE (cosine-sampled, low-variance; also lights the
    // plastic's sheen), while the camera's escape rays return black, because in
    // this empty scene nothing but the cube (and the glowing rings) reflects
    // light -- the void stays black. The gentle zenith->nadir grade gives the
    // cube form shading (bright top, darker base). Neutral on purpose, so the
    // cube reads white and the neon rings stay the only saturated (red/blue)
    // sources. M6: scaled to ~0.75x so the 8x-stronger ring light is visible
    // on the cube instead of washing it out.
    Vec3 envZenith  = {3.4f, 3.4f, 3.4f}; // dir.y = +1 (straight up)
    Vec3 envHorizon = {2.6f, 2.6f, 2.6f}; // dir.y =  0
    Vec3 envNadir   = {1.9f, 1.9f, 1.9f}; // dir.y = -1 (straight down)

    Vec3 envRadiance(const Vec3& dir) const {
        const float y = std::clamp(dir.y, -1.f, 1.f);
        if (y >= 0.f) return envHorizon + (envZenith - envHorizon) * y;
        return envHorizon + (envNadir - envHorizon) * (-y);
    }

    // One emissive ring light: four bars forming a square hoop in the local
    // x-y plane (bar thickness along local z), rigidly pitched about the world
    // X axis through the origin (= cube center). rings[0] = red (pitch +a),
    // rings[1] = blue (pitch -a): the two counter-rotate (M8). The bars'
    // materials are frameMat / frame2Mat; the ring carries a copy of the
    // emission for NEE.
    struct LightRing {
        float half = 1.f;        // ring half-extent (square hoop)
        float thick = kFrameT;   // bar thickness
        Vec3 emission{0, 0, 0};  // neon emission color (copy of the material's)
        float barArea[4] = {0.f, 0.f, 0.f, 0.f};
        float area = 0.f;        // total emissive area (rotation-invariant)
        Vec3 normal{0, 0, 1};    // world ring normal = R * (0,0,1)
        Mat3 R = Mat3::identity();

        void setAngle(float a) {
            R = Mat3::rotX(a);
            normal = R.mul(Vec3(0, 0, 1));
        }

        // Uniform point on one of the four bars (area-weighted), in world space.
        Vec3 samplePoint(std::mt19937& rng) const {
            std::uniform_real_distribution<float> uni(0.f, 1.f);
            float pick = uni(rng) * area;
            int bar = 3;
            for (int i = 0; i < 4; ++i) {
                if (pick < barArea[i]) { bar = i; break; }
                pick -= barArea[i];
            }
            const float h = half, t = thick;
            const float u0 = uni(rng), u1 = uni(rng);
            float x, y;
            switch (bar) {
                case 0: x = -h + 2.f * h * u0; y = -h + t * u1; break;
                case 1: x = -h + 2.f * h * u0; y = h - t + t * u1; break;
                case 2: x = -h + t * u0; y = -h + t + (2.f * h - 2.f * t) * u1; break;
                default: x = h - t + t * u0; y = -h + t + (2.f * h - 2.f * t) * u1; break;
            }
            return R.mul(Vec3(x, y, kFrameZ + 0.5f * t));
        }
    };

    // Box layout: boxes[0..3] = red ring bars, boxes[4..7] = blue ring bars,
    // boxes[8] = the cube (identity transform).
    std::vector<std::unique_ptr<Box>> boxes;
    LightRing rings[2];      // rings[0] = red, rings[1] = blue (counter-rotating)
    float frameAngle = 0.f;  // red ring pitch; the blue ring is at -frameAngle

    // Pitches the RED ring by +a and the BLUE ring by -a about the world X
    // axis through the origin (= cube center = both ring centers), so the two
    // counter-rotate (M8). The cube keeps the identity transform. Call on the
    // main thread before rendering a frame; the scene is read-only while the
    // parallel pass runs.
    void setFrameAngle(float a) {
        frameAngle = a;
        rings[0].setAngle(a);
        rings[1].setAngle(-a);
        for (auto& b : boxes) {
            if (b->mat == &frameMat) b->R = rings[0].R;
            else if (b->mat == &frame2Mat) b->R = rings[1].R;
        }
    }

    Scene() {
        rings[0].half = kFrameHalf;
        rings[0].emission = frameMat.emission;
        rings[1].half = kFrame2Half;
        rings[1].emission = frame2Mat.emission;

        const float z0 = kFrameZ - 0.5f * kFrameT, z1 = kFrameZ + 0.5f * kFrameT;
        const auto addRing = [this, z0, z1](int ri, float h) {
            LightRing& ring = rings[ri];
            const auto addBar = [&](int idx, float x0, float y0, float x1, float y1) {
                boxes.emplace_back(std::make_unique<Box>(
                    Vec3(x0, y0, z0), Vec3(x1, y1, z1), ri == 0 ? frameMat : frame2Mat));
                ring.barArea[idx] = (x1 - x0) * (y1 - y0);
                ring.area += ring.barArea[idx];
            };
            addBar(0, -h, -h, h, -h + kFrameT);
            addBar(1, -h, h - kFrameT, h, h);
            addBar(2, -h, -h + kFrameT, -h + kFrameT, h - kFrameT);
            addBar(3, h - kFrameT, -h + kFrameT, h, h - kFrameT);
        };
        addRing(0, kFrameHalf);
        addRing(1, kFrame2Half);

        boxes.emplace_back(std::make_unique<Box>(Vec3(-0.5f, -0.5f, -0.5f), Vec3(0.5f, 0.5f, 0.5f), cubeMat));
        setFrameAngle(0.f);
    }
};
