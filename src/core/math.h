#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>

constexpr float PI = 3.14159265f;
constexpr float DEG = PI / 180.f;

inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
inline float sat(float v) { return clampf(v, 0.f, 1.f); }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline float smooth(float a, float b, float x) { float t = sat((x - a) / (b - a)); return t * t * (3 - 2 * t); }
// framerate independent approach
inline float damp(float a, float b, float k, float dt) { return lerp(a, b, 1.f - std::exp(-k * dt)); }
inline float wrapAngle(float a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }
inline float dampAngle(float a, float b, float k, float dt) { return a + wrapAngle(b - a) * (1.f - std::exp(-k * dt)); }
inline float moveTo(float a, float b, float d) { return a < b ? (a + d > b ? b : a + d) : (a - d < b ? b : a - d); }

struct Vec2 { float x = 0, y = 0; };
struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3 operator+(Vec3 b) const { return {x + b.x, y + b.y, z + b.z}; }
    Vec3 operator-(Vec3 b) const { return {x - b.x, y - b.y, z - b.z}; }
    Vec3 operator-() const { return {-x, -y, -z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3 operator*(Vec3 b) const { return {x * b.x, y * b.y, z * b.z}; }
    Vec3& operator+=(Vec3 b) { x += b.x; y += b.y; z += b.z; return *this; }
};
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(Vec3 a) { return std::sqrt(dot(a, a)); }
inline Vec3 normalize(Vec3 a) { float l = length(a); return l > 1e-8f ? a * (1.f / l) : Vec3{0, 1, 0}; }
inline Vec3 lerp(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }
inline Vec3 damp(Vec3 a, Vec3 b, float k, float dt) { return lerp(a, b, 1.f - std::exp(-k * dt)); }
inline float distXZ(Vec3 a, Vec3 b) { float x = a.x - b.x, z = a.z - b.z; return std::sqrt(x * x + z * z); }
inline Vec3 yawDir(float yaw) { return {std::sin(yaw), 0, std::cos(yaw)}; }

struct Quat {
    float x = 0, y = 0, z = 0, w = 1;
    Quat operator*(Quat b) const {
        return {w * b.x + x * b.w + y * b.z - z * b.y, w * b.y - x * b.z + y * b.w + z * b.x,
                w * b.z + x * b.y - y * b.x + z * b.w, w * b.w - x * b.x - y * b.y - z * b.z};
    }
};
inline Quat axisAngle(Vec3 a, float r) { float s = std::sin(r * .5f); return {a.x * s, a.y * s, a.z * s, std::cos(r * .5f)}; }
// limbs are authored in degrees: x swings fore/aft, z sideways, y twists
inline Quat euler(float x, float y, float z) {
    return axisAngle({0, 1, 0}, y * DEG) * axisAngle({0, 0, 1}, z * DEG) * axisAngle({1, 0, 0}, x * DEG);
}
inline Quat nlerp(Quat a, Quat b, float t) {
    float s = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0 ? -1.f : 1.f;
    Quat q{lerp(a.x, b.x * s, t), lerp(a.y, b.y * s, t), lerp(a.z, b.z * s, t), lerp(a.w, b.w * s, t)};
    float l = 1.f / std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return {q.x * l, q.y * l, q.z * l, q.w * l};
}

struct Mat4 {   // column major
    float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    Mat4 operator*(const Mat4& b) const {
        Mat4 r;
        for (int c = 0; c < 4; c++) for (int i = 0; i < 4; i++)
            r.m[c * 4 + i] = m[i] * b.m[c * 4] + m[4 + i] * b.m[c * 4 + 1] + m[8 + i] * b.m[c * 4 + 2] + m[12 + i] * b.m[c * 4 + 3];
        return r;
    }
    Vec3 point(Vec3 p) const { return {m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12], m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13], m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]}; }
    Vec3 dir(Vec3 p) const { return {m[0] * p.x + m[4] * p.y + m[8] * p.z, m[1] * p.x + m[5] * p.y + m[9] * p.z, m[2] * p.x + m[6] * p.y + m[10] * p.z}; }
};
inline Mat4 translate(Vec3 t) { Mat4 r; r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z; return r; }
inline Mat4 scale(float s) { Mat4 r; r.m[0] = r.m[5] = r.m[10] = s; return r; }
inline Mat4 fromQuat(Quat q, Vec3 t = {}) {
    Mat4 r; float x = q.x, y = q.y, z = q.z, w = q.w;
    r.m[0] = 1 - 2 * (y * y + z * z); r.m[1] = 2 * (x * y + z * w); r.m[2] = 2 * (x * z - y * w);
    r.m[4] = 2 * (x * y - z * w); r.m[5] = 1 - 2 * (x * x + z * z); r.m[6] = 2 * (y * z + x * w);
    r.m[8] = 2 * (x * z + y * w); r.m[9] = 2 * (y * z - x * w); r.m[10] = 1 - 2 * (x * x + y * y);
    r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z; return r;
}
inline Mat4 rotY(float a, Vec3 t = {}) { return fromQuat(axisAngle({0, 1, 0}, a), t); }
inline Mat4 perspective(float fovy, float aspect, float n, float f) {
    Mat4 r; float t = 1.f / std::tan(fovy * .5f); r.m[0] = t / aspect; r.m[5] = t;
    r.m[10] = (f + n) / (n - f); r.m[11] = -1; r.m[14] = 2 * f * n / (n - f); r.m[15] = 0; return r;
}
inline Mat4 lookAt(Vec3 e, Vec3 c, Vec3 up) {
    Vec3 f = normalize(c - e), s = normalize(cross(f, up)), u = cross(s, f); Mat4 r;
    r.m[0] = s.x; r.m[4] = s.y; r.m[8] = s.z; r.m[1] = u.x; r.m[5] = u.y; r.m[9] = u.z; r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z;
    r.m[12] = -dot(s, e); r.m[13] = -dot(u, e); r.m[14] = dot(f, e); return r;
}
// inverse of a rotation+translation
inline Mat4 rigidInverse(const Mat4& a) {
    Mat4 r;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r.m[i * 4 + j] = a.m[j * 4 + i];
    Vec3 t{a.m[12], a.m[13], a.m[14]}; Vec3 o = r.dir(t); r.m[12] = -o.x; r.m[13] = -o.y; r.m[14] = -o.z; return r;
}

struct Rng {
    uint32_t s = 0x9E3779B9u;
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float f() { return (next() >> 8) * (1.f / 16777216.f); }
    float range(float a, float b) { return a + (b - a) * f(); }
    int i(int n) { return n > 0 ? int(next() % uint32_t(n)) : 0; }
};
inline float hash1(float n) { float s = std::sin(n * 127.1f) * 43758.5453f; return s - std::floor(s); }
