#include "mesh.h"
#include <algorithm>

uint32_t MeshBuilder::vert(Vec3 p, Vec3 n, float u, float w, const Material& m) {
    if (useXf) { p = xf.point(p); n = xf.dir(n); }
    auto b = [](float f) { return uint8_t(sat(f) * 255.f + .5f); };
    Vertex x; x.p = p; x.n[0] = int8_t(n.x * 127); x.n[1] = int8_t(n.y * 127); x.n[2] = int8_t(n.z * 127); x.n[3] = 0; x.u = u; x.v = w;
    x.col[0] = b(m.tint.x); x.col[1] = b(m.tint.y); x.col[2] = b(m.tint.z); x.col[3] = 255;
    x.mat[0] = m.layer; x.mat[1] = b(m.gloss); x.mat[2] = b(m.emis); x.mat[3] = b(m.metal);
    v.push_back(x); return uint32_t(v.size() - 1);
}

void MeshBuilder::quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, const Material& m, float cell) {
    Vec3 n = normalize(cross(b - a, d - a)); float w = length(b - a), h = length(d - a);
    int nx = std::max(1, int(std::ceil(w / cell))), ny = std::max(1, int(std::ceil(h / cell)));
    Vec3 an{std::fabs(n.x), std::fabs(n.y), std::fabs(n.z)}; uint32_t base = uint32_t(v.size());
    for (int j = 0; j <= ny; j++) for (int i = 0; i <= nx; i++) {
        Vec3 p = lerp(lerp(a, b, float(i) / nx), lerp(d, c, float(i) / nx), float(j) / ny); float u, t;   // planar uv keeps texel density constant
        if (an.y > an.x && an.y > an.z) { u = p.x; t = p.z; } else if (an.x > an.z) { u = p.z; t = -p.y; } else { u = p.x; t = -p.y; }
        vert(p, n, u * m.uv, t * m.uv, m);
    }
    for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) {
        uint32_t k = base + j * (nx + 1) + i; uint32_t q[6] = {k, k + 1, k + nx + 2, k, k + nx + 2, k + nx + 1}; idx.insert(idx.end(), q, q + 6);
    }
}

void MeshBuilder::quadUv(Vec3 a, Vec3 b, Vec3 c, Vec3 d, const Material& m, Vec2 u0, Vec2 u1) {
    Vec3 n = normalize(cross(b - a, d - a));
    uint32_t k = vert(a, n, u0.x, u1.y, m); vert(b, n, u1.x, u1.y, m); vert(c, n, u1.x, u0.y, m); vert(d, n, u0.x, u0.y, m);
    uint32_t q[6] = {k, k + 1, k + 2, k, k + 2, k + 3}; idx.insert(idx.end(), q, q + 6);
}

void MeshBuilder::box(Vec3 a, Vec3 b, const Material& m, float c, int skip) {
    occ.push_back({a, b});
    if (!(skip & 1)) quad({a.x, a.y, a.z}, {a.x, a.y, b.z}, {a.x, b.y, b.z}, {a.x, b.y, a.z}, m, c);
    if (!(skip & 2)) quad({b.x, a.y, b.z}, {b.x, a.y, a.z}, {b.x, b.y, a.z}, {b.x, b.y, b.z}, m, c);
    if (!(skip & 4)) quad({a.x, a.y, a.z}, {b.x, a.y, a.z}, {b.x, a.y, b.z}, {a.x, a.y, b.z}, m, c);
    if (!(skip & 8)) quad({a.x, b.y, b.z}, {b.x, b.y, b.z}, {b.x, b.y, a.z}, {a.x, b.y, a.z}, m, c);
    if (!(skip & 16)) quad({b.x, a.y, a.z}, {a.x, a.y, a.z}, {a.x, b.y, a.z}, {b.x, b.y, a.z}, m, c);
    if (!(skip & 32)) quad({a.x, a.y, b.z}, {b.x, a.y, b.z}, {b.x, b.y, b.z}, {a.x, b.y, b.z}, m, c);
}

void MeshBuilder::rbox(Vec3 a, Vec3 b, float r, const Material& m) {
    // cube sphere stretched over an inner box
    occ.push_back({a, b}); Vec3 c = (a + b) * .5f, h = (b - a) * .5f; r = std::min(r, std::min(h.x, std::min(h.y, h.z)));
    Vec3 in = h - Vec3{r, r, r}; const float g[6] = {-1.f, -.62f, -.25f, .25f, .62f, 1.f}; const int N = 6;
    for (int f = 0; f < 6; f++) {
        uint32_t base = uint32_t(v.size()); int ax = f / 2; float s = f & 1 ? 1.f : -1.f;
        for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) {
            float q[3]; q[ax] = s; q[(ax + 1) % 3] = g[i]; q[(ax + 2) % 3] = g[j];
            // inner grid rows belong to the flat part
            Vec3 e{q[0], q[1], q[2]}; auto edge = [&](float k) { return std::fabs(k) < .3f ? 0.f : k; };
            Vec3 n = normalize({ax == 0 ? s : edge(e.x), ax == 1 ? s : edge(e.y), ax == 2 ? s : edge(e.z)});
            auto sg = [](float k) { return k < 0 ? -1.f : 1.f; };
            Vec3 p = c + Vec3{sg(e.x) * in.x, sg(e.y) * in.y, sg(e.z) * in.z} + n * r; float u, t;
            if (ax == 1) { u = p.x; t = p.z; } else if (ax == 0) { u = p.z; t = -p.y; } else { u = p.x; t = -p.y; }
            vert(p, n, u * m.uv, t * m.uv, m);
        }
        for (int j = 0; j < N - 1; j++) for (int i = 0; i < N - 1; i++) {
            uint32_t k = base + j * N + i; uint32_t q[6] = {k, k + 1, k + N + 1, k, k + N + 1, k + N};
            if (s < 0) { std::swap(q[1], q[2]); std::swap(q[4], q[5]); }
            idx.insert(idx.end(), q, q + 6);
        }
    }
}

void MeshBuilder::cyl(Vec3 a, Vec3 b, float r0, float r1, const Material& m, int seg, bool caps) {
    Vec3 d = normalize(b - a), s = normalize(cross(std::fabs(d.y) > .9f ? Vec3{1, 0, 0} : Vec3{0, 1, 0}, d)), t = cross(d, s); float L = length(b - a);
    uint32_t base = uint32_t(v.size());
    for (int i = 0; i <= seg; i++) {
        float an = 2 * PI * i / seg; Vec3 n = s * std::cos(an) + t * std::sin(an); float u = an * std::max(r0, r1) * m.uv;
        vert(a + n * r0, n, u, 0, m); vert(b + n * r1, n, u, L * m.uv, m);
    }
    for (int i = 0; i < seg; i++) { uint32_t k = base + i * 2; uint32_t q[6] = {k, k + 2, k + 3, k, k + 3, k + 1}; idx.insert(idx.end(), q, q + 6); }
    if (caps) for (int e = 0; e < 2; e++) {
        Vec3 c = e ? b : a, n = e ? d : -d; float r = e ? r1 : r0; if (r < 1e-4f) continue; uint32_t k = vert(c, n, 0, 0, m);
        for (int i = 0; i <= seg; i++) { float an = 2 * PI * i / seg; Vec3 q = s * std::cos(an) + t * std::sin(an); vert(c + q * r, n, std::cos(an) * r * m.uv, std::sin(an) * r * m.uv, m); }
        for (int i = 0; i < seg; i++) { uint32_t q[3] = {k, k + 1 + i, k + 2 + i}; if (!e) std::swap(q[1], q[2]); idx.insert(idx.end(), q, q + 3); }
    }
}

void MeshBuilder::sphere(Vec3 c, Vec3 r, const Material& m, int seg) {
    uint32_t base = uint32_t(v.size()); int st = seg / 2 + 1;
    for (int j = 0; j <= st; j++) for (int i = 0; i <= seg; i++) {
        float a = PI * j / st, b = 2 * PI * i / seg; Vec3 n{std::sin(a) * std::cos(b), std::cos(a), std::sin(a) * std::sin(b)};
        vert(c + n * r, normalize({n.x / r.x, n.y / r.y, n.z / r.z}), float(i) / seg * 3 * m.uv, float(j) / st * 2 * m.uv, m);
    }
    for (int j = 0; j < st; j++) for (int i = 0; i < seg; i++) {
        uint32_t k = base + j * (seg + 1) + i; uint32_t q[6] = {k, k + 1, k + seg + 2, k, k + seg + 2, k + seg + 1}; idx.insert(idx.end(), q, q + 6);
    }
}

void MeshBuilder::curtain(Vec3 a, Vec3 b, float h, float wave, const Material& m) {
    float L = length(b - a); int n = std::max(8, int(L / .035f)); Vec3 d = (b - a) * (1.f / L), s{d.z, 0, -d.x};
    for (int side = 0; side < 2; side++) {
        uint32_t base = uint32_t(v.size());
        for (int j = 0; j <= 4; j++) for (int i = 0; i <= n; i++) {
            float t = float(i) / n * L, y = float(j) / 4, ph = t * 34.f + std::sin(t * 9) * 1.2f, amp = wave * (.35f + .65f * y);
            Vec3 p = a + d * t + s * (std::sin(ph) * amp) + Vec3{0, -h * y, 0}; Vec3 nn = normalize(s - d * (std::cos(ph) * amp * 34.f)); if (side) nn = -nn;
            vert(p + nn * .002f, nn, t * m.uv * 1.5f, y * h * m.uv, m);
        }
        for (int j = 0; j < 4; j++) for (int i = 0; i < n; i++) {
            uint32_t k = base + j * (n + 1) + i; uint32_t q[6] = {k, k + n + 1, k + n + 2, k, k + n + 2, k + 1};
            if (side) { std::swap(q[1], q[2]); std::swap(q[4], q[5]); }
            idx.insert(idx.end(), q, q + 6);
        }
    }
}

void MeshBuilder::bakeAO(float reach) {
    static Vec3 dirs[20]; static bool init = false;
    if (!init) { for (int i = 0; i < 20; i++) { float y = 1 - (i + .5f) / 10.f, r = std::sqrt(1 - y * y), a = i * 2.399963f; dirs[i] = {r * std::cos(a), y, r * std::sin(a)}; } init = true; }
    std::vector<int> near;
    for (Vertex& x : v) {
        Vec3 n = normalize({x.n[0] / 127.f, x.n[1] / 127.f, x.n[2] / 127.f}), p = x.p + n * .012f; near.clear();
        for (int i = 0; i < int(occ.size()); i++) {
            const Box& o = occ[i];
            if (p.x + reach > o.a.x && p.x - reach < o.b.x && p.y + reach > o.a.y && p.y - reach < o.b.y && p.z + reach > o.a.z && p.z - reach < o.b.z) near.push_back(i);
        }
        float open = 0, tot = 0;
        for (Vec3 d : dirs) {
            float w = dot(d, n); if (w <= .05f) continue; tot += w; float hit = reach;
            for (int i : near) {
                const Box& o = occ[i]; float t0 = 0, t1 = hit; const float *pp = &p.x, *dd = &d.x, *aa = &o.a.x, *bb = &o.b.x; bool in = true;
                for (int k = 0; k < 3 && in; k++) {
                    float inv = 1.f / (std::fabs(dd[k]) < 1e-6f ? 1e-6f : dd[k]), a = (aa[k] - pp[k]) * inv, b = (bb[k] - pp[k]) * inv; if (a > b) std::swap(a, b);
                    t0 = std::max(t0, a); t1 = std::min(t1, b); if (t0 > t1) in = false;
                }
                if (in) hit = std::min(hit, t0);
            }
            open += w * std::sqrt(hit / reach);
        }
        x.col[3] = uint8_t(255 * (tot > 0 ? .12f + .88f * open / tot : 1.f));
    }
}
