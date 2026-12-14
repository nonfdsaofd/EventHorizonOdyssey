#pragma once
#include "cockpit_mesh.h"

// A stylized colony ark built from procedural geometry: no external assets.
inline void buildColonyArk(Mesh& out) {
    out.verts.clear();
    const Vec3 hull = {0.24f, 0.31f, 0.39f};
    const Vec3 trim = {0.16f, 0.78f, 0.95f};
    const Vec3 gold = {0.95f, 0.57f, 0.23f};
    addBox(out, {0,0,0}, {0.48f,0.34f,2.40f}, hull, 0.0f);
    addBox(out, {0,0.08f,-1.9f}, {0.72f,0.24f,0.65f}, hull, 0.0f);
    addBox(out, {-1.05f,-0.05f,0.15f}, {0.85f,0.08f,1.12f}, hull, 0.0f);
    addBox(out, { 1.05f,-0.05f,0.15f}, {0.85f,0.08f,1.12f}, hull, 0.0f);
    addBox(out, {-0.62f,0.02f,1.42f}, {0.10f,0.10f,1.35f}, trim, 2.0f);
    addBox(out, { 0.62f,0.02f,1.42f}, {0.10f,0.10f,1.35f}, trim, 2.0f);
    addBox(out, {0,0.37f,-0.8f}, {0.32f,0.10f,1.0f}, gold, 2.0f);
    addBox(out, {-0.28f,0.02f,2.38f}, {0.12f,0.13f,0.18f}, gold, 2.0f);
    addBox(out, { 0.28f,0.02f,2.38f}, {0.12f,0.13f,0.18f}, gold, 2.0f);
    for (int side : {-1,1}) {
        addBox(out, {side*0.31f,0.02f,-2.38f}, {0.12f,0.20f,0.13f}, trim, 2.0f);
    }
}
