#pragma once
#include <cmath>

struct Vec2 { float x = 0, y = 0; };
struct Vec3 { float x = 0, y = 0, z = 0; };

inline Vec3 operator+(const Vec3& a, const Vec3& b) {
    return { a.x + b.x, a.y + b.y, a.z + b.z };
}

struct ViewMatrix { float m[4][4]; };

inline bool WorldToScreen(const Vec3& world, Vec2& screen,
                          const ViewMatrix& vm, int sw, int sh) {
    float w = vm.m[3][0] * world.x + vm.m[3][1] * world.y
            + vm.m[3][2] * world.z + vm.m[3][3];
    if (w < 0.001f) return false;

    float x = vm.m[0][0] * world.x + vm.m[0][1] * world.y
            + vm.m[0][2] * world.z + vm.m[0][3];
    float y = vm.m[1][0] * world.x + vm.m[1][1] * world.y
            + vm.m[1][2] * world.z + vm.m[1][3];

    float inv = 1.0f / w;
    screen.x = (sw * 0.5f) + (x * inv * sw * 0.5f);
    screen.y = (sh * 0.5f) - (y * inv * sh * 0.5f);
    return true;
}