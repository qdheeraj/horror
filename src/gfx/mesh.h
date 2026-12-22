#pragma once
#include "../core/math.h"
#include <vector>

// surface layers, same order as assets/tex/NN_*.jpg
enum Layer : uint8_t { L_REXINE, L_PANEL, L_FLOOR, L_STEEL, L_BLUE, L_CONCRETE, L_GRAVEL, L_CURTAIN, L_PLY, L_JUTE, L_PLAIN, L_FIELD, L_COUNT };

struct Material { uint8_t layer = L_PLAIN; Vec3 tint{1, 1, 1}; float gloss = .3f, metal = 0, emis = 0, uv = .7f; };   // uv: repeats per metre

struct Vertex { Vec3 p; int8_t n[4]; float u, v; uint8_t col[4]; uint8_t mat[4]; };
struct Box { Vec3 a, b; };

struct MeshBuilder {
    std::vector<Vertex> v;
    std::vector<uint32_t> idx;
    std::vector<Box> occ;          // for the AO bake
    Mat4 xf;                       // applied to everything added
    bool useXf = false;

    void quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, const Material& m, float maxCell = 9.f);        // ccw
    void quadUv(Vec3 a, Vec3 b, Vec3 c, Vec3 d, const Material& m, Vec2 u0, Vec2 u1);
    void box(Vec3 a, Vec3 b, const Material& m, float cell = .34f, int skip = 0);             // skip bits: 1 -x 2 +x 4 -y 8 +y 16 -z 32 +z
    void rbox(Vec3 a, Vec3 b, float r, const Material& m);                                   // soft edges, for cushions and bags
    void cyl(Vec3 a, Vec3 b, float r0, float r1, const Material& m, int seg = 8, bool caps = true);
    void sphere(Vec3 c, Vec3 r, const Material& m, int seg = 10);
    void curtain(Vec3 a, Vec3 b, float h, float wave, const Material& m);                    // hangs between two rail points
    void bakeAO(float reach = .8f);
private:
    uint32_t vert(Vec3 p, Vec3 n, float u, float v, const Material& m);
};

struct Mesh { unsigned vao = 0, vbo = 0, ibo = 0; int count = 0; };
