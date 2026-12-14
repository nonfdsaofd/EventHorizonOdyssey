#pragma once
#include "math3d.h"
#include <vector>
#include <cmath>
#include <cstdint>

struct Vertex {
    Vec3 pos;
    Vec3 normal;
    Vec3 color;
    Vec2 uv;
    float matType;
};

struct Mesh {
    std::vector<Vertex> verts;
};

inline void addTri(Mesh& m, const Vertex& a, const Vertex& b, const Vertex& c) {
    m.verts.push_back(a);
    m.verts.push_back(b);
    m.verts.push_back(c);
}

inline void addQuad(Mesh& m, const Vec3& p0, const Vec3& p1, const Vec3& p2, const Vec3& p3,
                    const Vec3& n, const Vec3& col, float mat,
                    const Vec2& uv0 = {0,0}, const Vec2& uv1 = {1,0},
                    const Vec2& uv2 = {1,1}, const Vec2& uv3 = {0,1}) {
    addTri(m, {p0, n, col, uv0, mat}, {p1, n, col, uv1, mat}, {p2, n, col, uv2, mat});
    addTri(m, {p0, n, col, uv0, mat}, {p2, n, col, uv2, mat}, {p3, n, col, uv3, mat});
}

inline void addBox(Mesh& m, const Vec3& center, const Vec3& halfSize, const Vec3& col, float mat) {
    float x0 = center.x - halfSize.x, x1 = center.x + halfSize.x;
    float y0 = center.y - halfSize.y, y1 = center.y + halfSize.y;
    float z0 = center.z - halfSize.z, z1 = center.z + halfSize.z;
    addQuad(m, {x0,y0,z1}, {x1,y0,z1}, {x1,y1,z1}, {x0,y1,z1}, {0,0,1}, col, mat);
    addQuad(m, {x1,y0,z0}, {x0,y0,z0}, {x0,y1,z0}, {x1,y1,z0}, {0,0,-1}, col, mat);
    addQuad(m, {x0,y1,z1}, {x1,y1,z1}, {x1,y1,z0}, {x0,y1,z0}, {0,1,0}, col, mat);
    addQuad(m, {x0,y0,z0}, {x1,y0,z0}, {x1,y0,z1}, {x0,y0,z1}, {0,-1,0}, col, mat);
    addQuad(m, {x1,y0,z1}, {x1,y0,z0}, {x1,y1,z0}, {x1,y1,z1}, {1,0,0}, col, mat);
    addQuad(m, {x0,y0,z0}, {x0,y0,z1}, {x0,y1,z1}, {x0,y1,z0}, {-1,0,0}, col, mat);
}

inline void addSphere(Mesh& m, const Vec3& center, float radius, int stacks, int slices,
                      const Vec3& col, float mat) {
    const float PI = 3.14159265359f;
    for (int i = 0; i < stacks; ++i) {
        float phi0 = PI * float(i) / float(stacks);
        float phi1 = PI * float(i + 1) / float(stacks);
        for (int j = 0; j < slices; ++j) {
            float th0 = 2.0f * PI * float(j) / float(slices);
            float th1 = 2.0f * PI * float(j + 1) / float(slices);
            auto pt = [&](float phi, float th) -> Vertex {
                Vec3 n = {std::sin(phi)*std::cos(th), std::cos(phi), std::sin(phi)*std::sin(th)};
                return {center + n * radius, n, col, {th / (2.0f * PI), 1.0f - phi / PI}, mat};
            };
            Vertex v00 = pt(phi0, th0), v10 = pt(phi1, th0), v11 = pt(phi1, th1), v01 = pt(phi0, th1);
            addTri(m, v00, v10, v11);
            addTri(m, v00, v11, v01);
        }
    }
}

inline void addTorus(Mesh& m, const Vec3& center, float R, float r, int segU, int segV,
                     const Vec3& col, float mat) {
    const float PI = 3.14159265359f;
    for (int i = 0; i < segU; ++i) {
        float u0 = 2.0f * PI * float(i) / float(segU);
        float u1 = 2.0f * PI * float(i + 1) / float(segU);
        for (int j = 0; j < segV; ++j) {
            float v0 = 2.0f * PI * float(j) / float(segV);
            float v1 = 2.0f * PI * float(j + 1) / float(segV);
            auto pt = [&](float u, float v) -> Vertex {
                Vec3 c = {R * std::cos(u), 0.0f, R * std::sin(u)};
                Vec3 n = {std::cos(v)*std::cos(u), std::sin(v), std::cos(v)*std::sin(u)};
                return {center + c + n * r, normalize(n), col, {u/(2.0f*PI), v/(2.0f*PI)}, mat};
            };
            Vertex a = pt(u0,v0), b = pt(u1,v0), c = pt(u1,v1), d = pt(u0,v1);
            addTri(m, a, b, c);
            addTri(m, a, c, d);
        }
    }
}

inline void buildUnitSphere(Mesh& out, int stacks = 32, int slices = 48) {
    out.verts.clear();
    addSphere(out, {0, 0, 0}, 1.0f, stacks, slices, {1, 1, 1}, 0.0f);
}

inline void buildUnitRing(Mesh& out, int segs = 64, float rIn = 1.35f, float rOut = 2.35f) {
    out.verts.clear();
    const float PI = 3.14159265359f;
    for (int i = 0; i < segs; ++i) {
        float a0 = 2.0f * PI * float(i) / float(segs);
        float a1 = 2.0f * PI * float(i + 1) / float(segs);
        Vec3 i0 = {rIn * std::cos(a0), 0.0f, rIn * std::sin(a0)};
        Vec3 i1 = {rIn * std::cos(a1), 0.0f, rIn * std::sin(a1)};
        Vec3 o0 = {rOut * std::cos(a0), 0.0f, rOut * std::sin(a0)};
        Vec3 o1 = {rOut * std::cos(a1), 0.0f, rOut * std::sin(a1)};
        addQuad(out, i0, o0, o1, i1, {0, 1, 0}, {1, 1, 1}, 10.0f, {0,0}, {1,0}, {1,1}, {0,1});
        addQuad(out, i1, o1, o0, i0, {0, -1, 0}, {1, 1, 1}, 10.0f, {0,1}, {1,1}, {1,0}, {0,0});
    }
}

inline void buildCockpitMesh(Mesh& opaque, Mesh& glass, Mesh& holo) {
    opaque.verts.clear();
    glass.verts.clear();
    holo.verts.clear();

    Vec3 darkMetal  = {0.14f, 0.16f, 0.20f};
    Vec3 midMetal   = {0.22f, 0.25f, 0.30f};
    Vec3 deckFloor  = {0.10f, 0.12f, 0.15f};
    Vec3 trimCyan   = {0.18f, 0.78f, 1.00f};
    Vec3 trimAmber  = {1.00f, 0.62f, 0.18f};
    Vec3 glassTint  = {0.10f, 0.22f, 0.35f};

    addBox(opaque, {0.0f, -0.08f, 0.5f}, {2.6f, 0.08f, 3.2f}, deckFloor, 0.0f);
    addBox(opaque, {0.0f, 0.04f, -1.6f}, {1.9f, 0.04f, 0.9f}, midMetal, 0.0f);
    addBox(opaque, {-0.85f, 0.005f, 0.7f}, {0.025f, 0.006f, 1.8f}, trimCyan, 2.0f);
    addBox(opaque, { 0.85f, 0.005f, 0.7f}, {0.025f, 0.006f, 1.8f}, trimCyan, 2.0f);

    addBox(opaque, {0.0f, 2.55f, 1.2f}, {2.4f, 0.10f, 2.2f}, darkMetal, 0.0f);
    for (float z : {-1.8f, -0.6f, 0.6f, 1.8f}) {
        addBox(opaque, {0.0f, 2.42f, z}, {2.5f, 0.06f, 0.08f}, midMetal, 0.0f);
        addBox(opaque, {-2.45f, 1.25f, z}, {0.08f, 1.22f, 0.09f}, midMetal, 0.0f);
        addBox(opaque, { 2.45f, 1.25f, z}, {0.08f, 1.22f, 0.09f}, midMetal, 0.0f);
    }
    addBox(opaque, {0.0f, 2.34f, 0.6f}, {0.04f, 0.02f, 2.2f}, trimCyan, 2.0f);

    addBox(opaque, {0.0f, 1.25f, 3.65f}, {2.6f, 1.25f, 0.10f}, darkMetal, 0.0f);
    addBox(opaque, {0.0f, 1.05f, 3.53f}, {0.65f, 1.02f, 0.04f}, midMetal, 0.0f);
    addBox(opaque, {0.0f, 2.12f, 3.50f}, {0.55f, 0.03f, 0.02f}, trimAmber, 2.0f);

    addBox(opaque, {0.0f, 0.42f, -2.55f}, {2.45f, 0.42f, 0.25f}, darkMetal, 0.0f);
    addBox(opaque, {-2.48f, 0.45f, 0.4f}, {0.10f, 0.45f, 3.1f}, darkMetal, 0.0f);
    addBox(opaque, { 2.48f, 0.45f, 0.4f}, {0.10f, 0.45f, 3.1f}, darkMetal, 0.0f);

    addBox(opaque, {-1.15f, 1.65f, -2.45f}, {0.05f, 0.88f, 0.05f}, midMetal, 0.0f);
    addBox(opaque, { 1.15f, 1.65f, -2.45f}, {0.05f, 0.88f, 0.05f}, midMetal, 0.0f);
    addBox(opaque, {0.0f, 2.48f, -2.45f}, {2.45f, 0.07f, 0.10f}, darkMetal, 0.0f);

    addQuad(glass, {-2.40f, 0.85f, -2.45f}, {2.40f, 0.85f, -2.45f},
                   { 2.40f, 2.42f, -2.45f}, {-2.40f, 2.42f, -2.45f}, {0, 0, 1}, glassTint, 1.0f);
    addQuad(glass, {-2.46f, 0.88f,  2.80f}, {-2.46f, 0.88f, -2.45f},
                   {-2.46f, 2.42f, -2.45f}, {-2.46f, 2.42f,  2.80f}, {1, 0, 0}, glassTint, 1.0f);
    addQuad(glass, { 2.46f, 0.88f, -2.45f}, { 2.46f, 0.88f,  2.80f},
                   { 2.46f, 2.42f,  2.80f}, { 2.46f, 2.42f, -2.45f}, {-1, 0, 0}, glassTint, 1.0f);

    float sz = -2.08f;
    addBox(opaque, {0.0f, 0.56f, sz - 0.14f}, {1.65f, 0.30f, 0.24f}, darkMetal, 0.0f);
    for (int i = 0; i < 5; ++i) {
        float cx = -1.24f + float(i) * 0.62f;
        float matId = float(3 + i);
        addBox(opaque, {cx, 0.96f, sz - 0.040f}, {0.26f, 0.18f, 0.015f}, {0.06f, 0.07f, 0.09f}, 0.0f);
        addQuad(opaque,
                {cx - 0.23f, 0.81f, sz - 0.004f},
                {cx + 0.23f, 0.81f, sz - 0.004f},
                {cx + 0.23f, 1.11f, sz - 0.018f},
                {cx - 0.23f, 1.11f, sz - 0.018f},
                {0.0f, 0.045f, 0.999f}, {1, 1, 1}, matId,
                {0, 0}, {1, 0}, {1, 1}, {0, 1});
    }

    addBox(opaque, {-2.15f, 0.52f, 0.4f}, {0.26f, 0.44f, 1.6f}, midMetal, 0.0f);
    addBox(opaque, { 2.15f, 0.52f, 0.4f}, {0.26f, 0.44f, 1.6f}, midMetal, 0.0f);
    addBox(opaque, {-1.92f, 0.95f, 0.4f}, {0.02f, 0.02f, 1.4f}, trimAmber, 2.0f);
    addBox(opaque, { 1.92f, 0.95f, 0.4f}, {0.02f, 0.02f, 1.4f}, trimAmber, 2.0f);

    addBox(opaque, {0.0f, 0.36f, -1.35f}, {0.28f, 0.06f, 0.28f}, midMetal, 0.0f);
    addBox(opaque, {0.0f, 0.18f, -1.35f}, {0.09f, 0.18f, 0.09f}, darkMetal, 0.0f);
    addBox(opaque, {0.0f, 0.72f, -1.12f}, {0.26f, 0.34f, 0.06f}, midMetal, 0.0f);

    addBox(opaque, {0.0f, 0.34f, 0.45f}, {0.34f, 0.34f, 0.34f}, darkMetal, 0.0f);
    addBox(opaque, {0.0f, 0.69f, 0.45f}, {0.38f, 0.03f, 0.38f}, midMetal, 0.0f);
    addTorus(opaque, {0.0f, 0.72f, 0.45f}, 0.28f, 0.015f, 32, 12, trimCyan, 2.0f);

    // A tiny but detailed ocean world replaces the old unlit black sphere.
    addSphere(holo, {0, 0, 0}, 0.085f, 24, 36, {1.0f, 1.0f, 1.0f}, 16.0f);
    // Slightly larger atmosphere shell; the shader only keeps its luminous limb.
    addSphere(holo, {0, 0, 0}, 0.092f, 24, 36, {0.16f, 0.62f, 1.0f}, 17.0f);
    addTorus(holo, {0, 0, 0}, 0.145f, 0.014f, 32, 12, trimAmber, 2.0f);
    addTorus(holo, {0, 0, 0}, 0.205f, 0.008f, 32, 10, trimCyan, 2.0f);
}

struct Asteroid {
    Vec3 pos;
    Vec3 scale;
    Vec3 rotAxis;
    float angle;
    float speed;
};

inline void buildAsteroids(std::vector<Asteroid>& out) {
    out.clear();
    auto rnd = [](uint32_t s) -> float {
        s = (s ^ 61u) ^ (s >> 16);
        s *= 9u;
        s = s ^ (s >> 4);
        s *= 0x27d4eb2du;
        s = s ^ (s >> 15);
        return float(s & 0xFFFFu) / 65535.0f;
    };
    for (int i = 0; i < 36; ++i) {
        uint32_t b = uint32_t(i + 1) * 131u;
        float ang = rnd(b + 1) * 6.28318f;
        float rad = 18.0f + rnd(b + 2) * 55.0f;
        float y = (rnd(b + 3) - 0.5f) * 26.0f;
        float sc = 0.25f + rnd(b + 4) * 0.85f;
        out.push_back({
            {std::cos(ang) * rad, y, -25.0f + std::sin(ang) * rad * 0.75f},
            {sc * (0.8f + rnd(b+5)*0.5f), sc * (0.7f + rnd(b+6)*0.5f), sc * (0.8f + rnd(b+7)*0.5f)},
            normalize({rnd(b+8)-0.5f, rnd(b+9)-0.5f, rnd(b+10)-0.5f}),
            rnd(b + 11) * 6.28f,
            0.15f + rnd(b + 12) * 0.65f
        });
    }
}

inline void buildFontAtlas(unsigned char* tex128x64) {
    for (int i = 0; i < 128 * 64; ++i) tex128x64[i] = 0;

    auto setGlyph = [&](int ch, const uint8_t rows[8]) {
        int idx = ch - 32;
        if (idx < 0 || idx >= 96) return;
        int gx = (idx % 16) * 8;
        int gy = (idx / 16) * 8;
        for (int r = 0; r < 8; ++r) {
            for (int c = 0; c < 8; ++c) {
                tex128x64[(gy + r) * 128 + (gx + c)] = ((rows[r] >> (7 - c)) & 1) ? 255 : 0;
            }
        }
    };

    static const uint8_t glyphs[][8] = {
        {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
        {0x18,0x18,0x18,0x18,0x18,0x00,0x18,0x00},
        {0x6C,0x6C,0x6C,0x00,0x00,0x00,0x00,0x00},
        {0x6C,0x6C,0xFE,0x6C,0xFE,0x6C,0x6C,0x00},
        {0x18,0x3E,0x60,0x3C,0x06,0x7C,0x18,0x00},
        {0x00,0xC6,0xCC,0x18,0x30,0x66,0xC6,0x00},
        {0x38,0x6C,0x38,0x76,0xDC,0xCC,0x76,0x00},
        {0x18,0x18,0x30,0x00,0x00,0x00,0x00,0x00},
        {0x0C,0x18,0x30,0x30,0x30,0x18,0x0C,0x00},
        {0x30,0x18,0x0C,0x0C,0x0C,0x18,0x30,0x00},
        {0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00},
        {0x00,0x18,0x18,0x7E,0x18,0x18,0x00,0x00},
        {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x30},
        {0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00},
        {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00},
        {0x06,0x0C,0x18,0x30,0x60,0xC0,0x80,0x00},
        {0x7C,0xC6,0xCE,0xD6,0xE6,0xC6,0x7C,0x00},
        {0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0x00},
        {0x7C,0xC6,0x06,0x1C,0x30,0x66,0xFE,0x00},
        {0x7C,0xC6,0x06,0x3C,0x06,0xC6,0x7C,0x00},
        {0x1C,0x3C,0x6C,0xCC,0xFE,0x0C,0x1E,0x00},
        {0xFE,0xC0,0xFC,0x06,0x06,0xC6,0x7C,0x00},
        {0x38,0x60,0xC0,0xFC,0xC6,0xC6,0x7C,0x00},
        {0xFE,0xC6,0x0C,0x18,0x30,0x30,0x30,0x00},
        {0x7C,0xC6,0xC6,0x7C,0xC6,0xC6,0x7C,0x00},
        {0x7C,0xC6,0xC6,0x7E,0x06,0x0C,0x78,0x00},
        {0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x00},
        {0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x30},
        {0x0C,0x18,0x30,0x60,0x30,0x18,0x0C,0x00},
        {0x00,0x00,0x7E,0x00,0x00,0x7E,0x00,0x00},
        {0x60,0x30,0x18,0x0C,0x18,0x30,0x60,0x00},
        {0x7C,0xC6,0x0C,0x18,0x18,0x00,0x18,0x00},
        {0x7C,0xC6,0xDE,0xDE,0xDE,0xC0,0x78,0x00},
        {0x38,0x6C,0xC6,0xFE,0xC6,0xC6,0xC6,0x00},
        {0xFC,0x66,0x66,0x7C,0x66,0x66,0xFC,0x00},
        {0x3C,0x66,0xC0,0xC0,0xC0,0x66,0x3C,0x00},
        {0xF8,0x6C,0x66,0x66,0x66,0x6C,0xF8,0x00},
        {0xFE,0x62,0x68,0x78,0x68,0x62,0xFE,0x00},
        {0xFE,0x62,0x68,0x78,0x68,0x60,0xF0,0x00},
        {0x3C,0x66,0xC0,0xC0,0xCE,0x66,0x3E,0x00},
        {0xC6,0xC6,0xC6,0xFE,0xC6,0xC6,0xC6,0x00},
        {0x3C,0x18,0x18,0x18,0x18,0x18,0x3C,0x00},
        {0x1E,0x0C,0x0C,0x0C,0xCC,0xCC,0x78,0x00},
        {0xE6,0x66,0x6C,0x78,0x6C,0x66,0xE6,0x00},
        {0xF0,0x60,0x60,0x60,0x62,0x66,0xFE,0x00},
        {0xC6,0xEE,0xFE,0xFE,0xD6,0xC6,0xC6,0x00},
        {0xC6,0xE6,0xF6,0xDE,0xCE,0xC6,0xC6,0x00},
        {0x7C,0xC6,0xC6,0xC6,0xC6,0xC6,0x7C,0x00},
        {0xFC,0x66,0x66,0x7C,0x60,0x60,0xF0,0x00},
        {0x7C,0xC6,0xC6,0xC6,0xD6,0xDE,0x7C,0x0E},
        {0xFC,0x66,0x66,0x7C,0x6C,0x66,0xE6,0x00},
        {0x7C,0xC6,0x60,0x38,0x0C,0xC6,0x7C,0x00},
        {0x7E,0x7E,0x18,0x18,0x18,0x18,0x3C,0x00},
        {0xC6,0xC6,0xC6,0xC6,0xC6,0xC6,0x7C,0x00},
        {0xC6,0xC6,0xC6,0xC6,0x6C,0x38,0x10,0x00},
        {0xC6,0xC6,0xD6,0xFE,0xFE,0xEE,0xC6,0x00},
        {0xC6,0x6C,0x38,0x38,0x38,0x6C,0xC6,0x00},
        {0x66,0x66,0x66,0x3C,0x18,0x18,0x3C,0x00},
        {0xFE,0xC6,0x8C,0x18,0x32,0x66,0xFE,0x00},
        {0x3C,0x30,0x30,0x30,0x30,0x30,0x3C,0x00},
        {0xC0,0x60,0x30,0x18,0x0C,0x06,0x02,0x00},
        {0x3C,0x0C,0x0C,0x0C,0x0C,0x0C,0x3C,0x00},
        {0x10,0x38,0x6C,0xC6,0x00,0x00,0x00,0x00},
        {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xFF},
        {0x30,0x18,0x0C,0x00,0x00,0x00,0x00,0x00},
        {0x00,0x00,0x78,0x0C,0x7C,0xCC,0x76,0x00},
        {0xE0,0x60,0x7C,0x66,0x66,0x66,0xDC,0x00},
        {0x00,0x00,0x7C,0xC6,0xC0,0xC6,0x7C,0x00},
        {0x1C,0x0C,0x7C,0xCC,0xCC,0xCC,0x76,0x00},
        {0x00,0x00,0x7C,0xC6,0xFE,0xC0,0x7C,0x00},
        {0x38,0x6C,0x60,0xF0,0x60,0x60,0xF0,0x00},
        {0x00,0x00,0x76,0xCC,0xCC,0x7C,0x0C,0xF8},
        {0xE0,0x60,0x6C,0x76,0x66,0x66,0xE6,0x00},
        {0x18,0x00,0x38,0x18,0x18,0x18,0x3C,0x00},
        {0x06,0x00,0x0E,0x06,0x06,0x66,0x66,0x3C},
        {0xE0,0x60,0x66,0x6C,0x78,0x6C,0xE6,0x00},
        {0x38,0x18,0x18,0x18,0x18,0x18,0x3C,0x00},
        {0x00,0x00,0xEC,0xFE,0xD6,0xD6,0xC6,0x00},
        {0x00,0x00,0xDC,0x66,0x66,0x66,0x66,0x00},
        {0x00,0x00,0x7C,0xC6,0xC6,0xC6,0x7C,0x00},
        {0x00,0x00,0xDC,0x66,0x66,0x7C,0x60,0xF0},
        {0x00,0x00,0x76,0xCC,0xCC,0x7C,0x0C,0x1E},
        {0x00,0x00,0xDC,0x76,0x60,0x60,0xF0,0x00},
        {0x00,0x00,0x7C,0xC0,0x7C,0x06,0xFC,0x00},
        {0x30,0x30,0x7C,0x30,0x30,0x34,0x18,0x00},
        {0x00,0x00,0xCC,0xCC,0xCC,0xCC,0x76,0x00},
        {0x00,0x00,0xC6,0xC6,0xC6,0x6C,0x38,0x00},
        {0x00,0x00,0xC6,0xD6,0xFE,0xFE,0x6C,0x00},
        {0x00,0x00,0xC6,0x6C,0x38,0x6C,0xC6,0x00},
        {0x00,0x00,0xC6,0xC6,0xC6,0x7E,0x06,0xFC},
        {0x00,0x00,0xFE,0x0C,0x38,0x60,0xFE,0x00},
        {0x0E,0x18,0x18,0x70,0x18,0x18,0x0E,0x00},
        {0x18,0x18,0x18,0x00,0x18,0x18,0x18,0x00},
        {0x70,0x18,0x18,0x0E,0x18,0x18,0x70,0x00},
        {0x76,0xDC,0x00,0x00,0x00,0x00,0x00,0x00}
    };

    for (int ch = 32; ch <= 126; ++ch) {
        setGlyph(ch, glyphs[ch - 32]);
    }
}
