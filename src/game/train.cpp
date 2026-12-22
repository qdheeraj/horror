#include "train.h"
#include <algorithm>
#include <array>

static const float RECT[][4] = {
#define DECAL(n, x, y, w, h) {x / 2048.f, y / 1024.f, (x + w) / 2048.f, (y + h) / 1024.f},
#include "decals.inc"
#undef DECAL
};
const float* decalUv(int d) { return RECT[d]; }
float decalAspect(int d) { return (RECT[d][2] - RECT[d][0]) * 2.f / (RECT[d][3] - RECT[d][1]); }

static const Vec3 NAVY{.80f, .82f, .86f}, CREAM{.86f, .83f, .74f}, GREEN{.52f, .60f, .54f}, DARK{.25f, .25f, .26f};
static Material M(Layer l, Vec3 t = {1, 1, 1}, float gloss = .3f, float uv = .7f, float metal = 0, float emis = 0) { Material m; m.layer = l; m.tint = t; m.gloss = gloss; m.uv = uv; m.metal = metal; m.emis = emis; return m; }
static const Material PANEL = M(L_PANEL, {.84f, .85f, .80f}, .42f, .55f), WALLP = M(L_PANEL, CREAM, .42f, .55f), CEILP = M(L_PANEL, {.92f, .92f, .88f}, .3f, .5f), FLOORM = M(L_FLOOR, {.80f, .78f, .74f}, .5f, .8f),
    STEELM = M(L_STEEL, {.85f, .85f, .85f}, .5f, 1.f, .4f), CHROME = M(L_PLAIN, {.78f, .78f, .76f}, .85f, 1.f, .9f), SEAT = M(L_REXINE, NAVY, .55f, 1.1f), BLUEX = M(L_BLUE, {1, 1, 1}, .35f, .45f), BLACKM = M(L_PLAIN, {.10f, .10f, .11f}, .4f, 1.f);

CoachType Train::typeOf(int c) { static const CoachType t[COACHES] = {T_GUARD, T_SLEEPER, T_SLEEPER, T_SLEEPER, T_PANTRY, T_AC, T_ENGINE}; return t[c]; }

float Train::laneX(float z) {
    int c = coachAt(z); float l = z - coachZ(c); return AISLE_X * smooth(.35f, .95f, l) * smooth(COACH_LEN - .35f, COACH_LEN - .95f, l);
}

static void solid(CoachModel& m, Vec3 a, Vec3 b) { m.solid.push_back({a, b}); }
static void sign(CoachModel& m, int d, Vec3 c, Vec3 right, float w, Vec3 up = {0, 1, 0}) { m.decals.push_back({d, c, right * (w * .5f), up * (w * .5f / decalAspect(d))}); }

// one long side wall with window holes, in both skins
static void sideWall(CoachModel& m, float s, const std::vector<std::pair<float, float>>& win, float y0, float y1, std::vector<std::pair<float, float>> doors, const Material& in, const Material& out, bool bars) {
    MeshBuilder& b = m.mb; float xi = HALF_W * s, xo = (HALF_W + .07f) * s, a = std::min(xi, xo), c = std::max(xi, xo);
    auto piece = [&](float z0, float z1, float ya, float yb) {
        if (z1 - z0 < .005f) return; b.occ.push_back({{a, ya, z0}, {c, yb, z1}});
        Vec3 p[4] = {{xi, ya, z0}, {xi, ya, z1}, {xi, yb, z1}, {xi, yb, z0}}, q[4] = {{xo, ya, z1}, {xo, ya, z0}, {xo, yb, z0}, {xo, yb, z1}};
        if (s < 0) { b.quad(p[1], p[0], p[3], p[2], in, .34f); b.quad(q[1], q[0], q[3], q[2], out, 1.2f); } else { b.quad(p[0], p[1], p[2], p[3], in, .34f); b.quad(q[0], q[1], q[2], q[3], out, 1.2f); }
    };
    float z = 0; std::vector<std::array<float, 3>> cuts;
    for (auto w : win) cuts.push_back({w.first, w.second, 0}); for (auto d : doors) cuts.push_back({d.first, d.second, 1}); std::sort(cuts.begin(), cuts.end());
    for (auto& k : cuts) {
        piece(z, k[0], 0, CEIL); z = k[1];
        if (k[2] > 0) { piece(k[0], k[1], 2.05f, CEIL); continue; }
        piece(k[0], k[1], 0, y0); piece(k[0], k[1], y1, CEIL); Material fr = M(L_PLAIN, {.55f, .55f, .53f}, .6f, 1, .6f); float t = .035f, i = xi - s * .02f;
        Vec3 lo{std::min(i, xo), 0, 0}, hi{std::max(i, xo), 0, 0};
        b.box({lo.x, y0 - t, k[0] - t}, {hi.x, y0, k[1] + t}, fr, 1); b.box({lo.x, y1, k[0] - t}, {hi.x, y1 + t, k[1] + t}, fr, 1); b.box({lo.x, y0, k[0] - t}, {hi.x, y1, k[0]}, fr, 1); b.box({lo.x, y0, k[1]}, {hi.x, y1, k[1] + t}, fr, 1);
        if (bars) for (int j = 1; j < 5; j++) { float y = y0 + (y1 - y0) * j / 5; b.cyl({xi + s * .012f, y, k[0]}, {xi + s * .012f, y, k[1]}, .0065f, .0065f, STEELM, 5, false); }
        MeshBuilder& g = m.glass; float gx = xi + s * .045f; g.quadUv({gx, y0, k[0]}, {gx, y0, k[1]}, {gx, y1, k[1]}, {gx, y1, k[0]}, BLACKM, {k[0], y0}, {k[1], y1});
    }
    piece(z, COACH_LEN, 0, CEIL); solid(m, {a - (s < 0 ? .3f : 0), 0, 0}, {c + (s > 0 ? .3f : 0), CEIL, COACH_LEN});
}

void Train::shell(CoachModel& m, int type) {
    MeshBuilder& b = m.mb; const Material& wall = type == T_ENGINE ? STEELM : WALLP; Material out = BLUEX; if (type == T_ENGINE) out = M(L_STEEL, {.72f, .20f, .13f}, .4f, .5f); if (type == T_GUARD) out = M(L_BLUE, {.62f, .55f, .55f}, .3f, .45f);
    b.quad({-HALF_W, 0, COACH_LEN}, {HALF_W, 0, COACH_LEN}, {HALF_W, 0, 0}, {-HALF_W, 0, 0}, type == T_GUARD || type == T_ENGINE ? M(L_STEEL, {.6f, .6f, .6f}, .45f, .8f, .3f) : FLOORM, .3f); b.occ.push_back({{-HALF_W, -.2f, 0}, {HALF_W, 0, COACH_LEN}});
    float r = .34f; b.quad({-HALF_W + r, CEIL, 0}, {HALF_W - r, CEIL, 0}, {HALF_W - r, CEIL, COACH_LEN}, {-HALF_W + r, CEIL, COACH_LEN}, CEILP, .4f); b.occ.push_back({{-HALF_W, CEIL, 0}, {HALF_W, CEIL + .2f, COACH_LEN}});
    b.quad({-HALF_W, CEIL - r * .7f, 0}, {-HALF_W + r, CEIL, 0}, {-HALF_W + r, CEIL, COACH_LEN}, {-HALF_W, CEIL - r * .7f, COACH_LEN}, CEILP, .5f); b.quad({HALF_W - r, CEIL, 0}, {HALF_W, CEIL - r * .7f, 0}, {HALF_W, CEIL - r * .7f, COACH_LEN}, {HALF_W - r, CEIL, COACH_LEN}, CEILP, .5f);
    // roof, underframe, bogies: only the cutscene cameras ever see these
    Material roof = M(L_STEEL, {.45f, .45f, .47f}, .3f, .4f), iron = M(L_STEEL, {.24f, .21f, .19f}, .3f, .7f); float w = HALF_W + .07f; Vec3 rp[6] = {{-w, CEIL, 0}, {-1.25f, CEIL + .36f, 0}, {-.5f, CEIL + .52f, 0}, {.5f, CEIL + .52f, 0}, {1.25f, CEIL + .36f, 0}, {w, CEIL, 0}};
    for (int i = 0; i < 5; i++) { Vec3 L{0, 0, COACH_LEN}; b.quad(rp[i] + L, rp[i + 1] + L, rp[i + 1], rp[i], roof, 2.5f); b.quad({rp[i].x, CEIL, COACH_LEN}, {rp[i + 1].x, CEIL, COACH_LEN}, rp[i + 1] + L, rp[i] + L, roof); b.quad({rp[i + 1].x, CEIL, 0}, {rp[i].x, CEIL, 0}, rp[i], rp[i + 1], roof); }
    b.box({-w, -.22f, 0}, {w, -.002f, COACH_LEN}, iron, 3, 8);
    for (float bz : {3.4f, 16.6f}) { for (float wz : {-.95f, .95f}) for (float s : {-1.f, 1.f}) { b.cyl({s * .78f, -.75f, bz + wz}, {s * .90f, -.75f, bz + wz}, .46f, .46f, STEELM, 18); b.cyl({s * .90f, -.75f, bz + wz}, {s * 1.05f, -.75f, bz + wz}, .13f, .13f, iron, 8); }
        for (float s : {-1.f, 1.f}) { b.box({s * 1.05f - .07f, -.86f, bz - 1.5f}, {s * 1.05f + .07f, -.62f, bz + 1.5f}, iron, 2); b.cyl({s * 1.05f, -.62f, bz}, {s * 1.05f, -.22f, bz}, .12f, .12f, iron, 8); } }
    b.box({-.7f, -.75f, 7.5f}, {.7f, -.25f, 12.5f}, iron, 3);
    // windows
    std::vector<std::pair<float, float>> win; float y0 = .82f, y1 = 1.56f; bool bars = false; std::vector<std::pair<float, float>> dL, dR; if (type != T_ENGINE) dL = {{.12f, .88f}, {COACH_LEN - .88f, COACH_LEN - .12f}};
    if (type == T_SLEEPER || type == T_AC) { for (int i = 0; i < BAYS; i++) win.push_back({BAY0 + i * BAY_LEN + .50f, BAY0 + i * BAY_LEN + 1.42f}); bars = type == T_SLEEPER; }
    if (type == T_PANTRY) { for (int i = 0; i < 4; i++) win.push_back({3.6f + i * 3.6f, 4.8f + i * 3.6f}); y0 = 1.15f; y1 = 1.7f; bars = true; }
    if (type == T_GUARD) { win = {{4.f, 4.7f}, {15.4f, 16.1f}}; y0 = 1.35f; y1 = 1.75f; bars = true; }
    if (type == T_ENGINE) { win = {{16.2f, 17.4f}}; y0 = 1.05f; y1 = 1.75f; }
    sideWall(m, -1, win, y0, y1, dL, wall, out, bars); sideWall(m, 1, win, y0, y1, dR, wall, out, bars);
    // ends with the gangway opening
    for (int e = 0; e < 2; e++) {
        float z0 = e ? COACH_LEN - .06f : 0, z1 = z0 + .06f; if (type == T_ENGINE && e) break; bool tail = type == T_GUARD && !e;
        b.box({-HALF_W, 0, z0}, {-.44f, CEIL, z1}, wall, .4f); b.box({.44f, 0, z0}, {HALF_W, CEIL, z1}, wall, .4f); b.box({-.44f, 1.98f, z0}, {.44f, CEIL, z1}, wall, .5f); solid(m, {-HALF_W, 0, z0}, {-.44f, CEIL, z1}); solid(m, {.44f, 0, z0}, {HALF_W, CEIL, z1});
        b.box({-.48f, 0, z0 - .01f}, {-.42f, 2.f, z1 + .01f}, STEELM, 1); b.box({.42f, 0, z0 - .01f}, {.48f, 2.f, z1 + .01f}, STEELM, 1);
        if (tail) { b.box({-.44f, 0, 0}, {.44f, 1.98f, .05f}, STEELM, .5f); solid(m, {-.5f, 0, -.3f}, {.5f, CEIL, .06f}); }
        else if (!(type == T_ENGINE)) { float g0 = e ? COACH_LEN : -.3f, g1 = g0 + .3f; Material rub = M(L_CURTAIN, {.16f, .15f, .15f}, .2f, 2); b.box({-.62f, 0, g0}, {-.46f, 2.05f, g1}, rub, 1); b.box({.46f, 0, g0}, {.62f, 2.05f, g1}, rub, 1); b.box({-.62f, 2.f, g0}, {.62f, 2.15f, g1}, rub, 1); b.box({-.46f, -.05f, g0}, {.46f, .012f, g1}, M(L_STEEL, {.7f, .7f, .7f}, .6f, 1.5f, .6f), 1);
            }
        if (!tail) { float g0 = e ? COACH_LEN : -.3f, g1 = g0 + .3f; solid(m, {-.75f, 0, g0}, {-.44f, 2.1f, g1}); solid(m, {.44f, 0, g0}, {.75f, 2.1f, g1}); if (type == T_ENGINE) { b.box({-.46f, -.05f, g0}, {.46f, .012f, g1}, STEELM, 1); b.box({-.62f, 0, g0}, {-.46f, 2.05f, g1}, BLACKM, 1); b.box({.46f, 0, g0}, {.62f, 2.05f, g1}, BLACKM, 1); b.box({-.62f, 2.f, g0}, {.62f, 2.15f, g1}, BLACKM, 1); } }
    }
    // unused offside doors are welded shut: just leaves on the wall
    if (type != T_ENGINE) for (float z : {.12f, COACH_LEN - .88f}) { b.box({HALF_W - .035f, .02f, z}, {HALF_W + .001f, 2.02f, z + .76f}, STEELM, .4f, 2); b.cyl({HALF_W - .07f, .9f, z + .1f}, {HALF_W - .07f, 1.3f, z + .1f}, .012f, .012f, CHROME, 6); b.box({HALF_W + .07f, .0f, z}, {HALF_W + .09f, 2.02f, z + .76f}, out, 1); }
    for (int i = 0; i < 4; i++) { Vec3 p{type == T_ENGINE ? 0 : AISLE_X, CEIL - .035f, 2.5f + i * 5.f}; m.lamps.push_back(p); }
}

void Train::vestibules(CoachModel& m, bool toilets) {
    MeshBuilder& b = m.mb; Material door = M(L_PANEL, {.62f, .66f, .62f}, .45f, .8f);
    for (int e = 0; e < 2; e++) {
        auto Z = [&](float z) { return e ? COACH_LEN - z : z; };
        auto bx = [&](Vec3 a, Vec3 c, const Material& mt, bool sol = true, float cell = .34f) { float z0 = std::min(Z(a.z), Z(c.z)), z1 = std::max(Z(a.z), Z(c.z)); b.box({a.x, a.y, z0}, {c.x, c.y, z1}, mt, cell); if (sol) solid(m, {a.x, a.y, z0}, {c.x, c.y, z1}); };
        bx({-HALF_W, 0, .95f}, {.19f, CEIL, .99f}, WALLP); bx({.15f, 0, .99f}, {.19f, CEIL, BAY0}, WALLP); bx({1.12f, 0, .95f}, {HALF_W, CEIL, .99f}, WALLP); bx({1.12f, 0, .99f}, {1.16f, CEIL, BAY0}, WALLP);
        bx({-HALF_W, 0, BAY0 - .04f}, {.19f, CEIL, BAY0}, WALLP); bx({1.12f, 0, BAY0 - .04f}, {HALF_W, CEIL, BAY0}, WALLP); bx({.19f, 2.02f, BAY0 - .04f}, {1.12f, CEIL, BAY0}, WALLP, false);
        // toilet door leaf, louvre, handle
        float zc = Z(1.64f); b.box({.19f, .03f, zc - .32f}, {.215f, 1.92f, zc + .32f}, door, .4f); for (int i = 0; i < 6; i++) b.box({.214f, .28f + i * .05f, zc - .2f}, {.226f, .305f + i * .05f, zc + .2f}, BLACKM, 1); b.cyl({.24f, .98f, zc + .24f}, {.24f, 1.08f, zc + .24f}, .013f, .013f, CHROME, 6);
        // the cupboard opposite, with the washbasin
        b.box({1.095f, .03f, zc - .4f}, {1.12f, 1.92f, zc + .4f}, M(L_STEEL, {.72f, .76f, .74f}, .5f, 1), .4f); b.box({1.085f, 1.f, zc - .05f}, {1.095f, 1.03f, zc + .05f}, CHROME, 1);
        sign(m, toilets ? D_TOILET : D_LEAN, {.217f, 1.62f, zc}, {0, 0, -1}, toilets ? .30f : .36f); sign(m, D_CHAIN, {.6f, 2.18f, Z(BAY0 - .045f)}, {e ? 1.f : -1.f, 0, 0}, .52f);
    }
    if (toilets) sign(m, D_DEVNOTE, {.2175f, 1.30f, 1.64f}, {0, 0, -1}, .24f);
}

void Train::sleeper(CoachModel& m, bool ac) {
    MeshBuilder& b = m.mb; vestibules(m, true); Rng r; r.s = ac ? 77 : 1234; Material seat = ac ? M(L_REXINE, {.95f, .52f, .42f}, .5f, 1.1f) : SEAT, part = ac ? M(L_PANEL, {.80f, .74f, .62f}, .45f, .6f) : PANEL; float xe = .28f;
    for (int i = 0; i <= BAYS; i++) {
        float z = BAY0 + i * BAY_LEN; if (i < BAYS) {
            for (int s = 0; s < 2; s++) {   // the two facing sets of berths
                float a = s ? z + BAY_LEN - .62f : z + .04f, c = a + .58f, back = s ? z + BAY_LEN - .05f : z + .02f;
                b.rbox({-1.56f, .40f, a}, {xe - .03f, .52f, c}, .035f, seat); b.box({-1.6f, .33f, a}, {xe - .02f, .40f, c}, STEELM, .5f); solid(m, {-1.6f, 0, a - .02f}, {xe, .53f, c + .02f});
                b.rbox({-1.56f, .60f, back}, {xe - .05f, 1.10f, back + .05f + (s ? .02f : .03f)}, .03f, seat);
                b.rbox({-1.56f, 1.72f, a}, {xe - .03f, 1.81f, c}, .03f, seat); b.box({-1.6f, 1.67f, a}, {xe - .02f, 1.72f, c}, STEELM, .5f);
                float ch = s ? a + .03f : c - .03f; b.cyl({xe - .05f, 1.72f, ch}, {xe - .05f, CEIL, ch}, .006f, .006f, CHROME, 4, false); b.cyl({-1.0f, 1.72f, ch}, {-1.0f, CEIL, ch}, .006f, .006f, CHROME, 4, false);
                for (float lx : {-1.45f, xe - .10f}) b.box({lx, 0, a + .05f}, {lx + .05f, .33f, a + .10f}, STEELM, 1);
                if (r.f() < .5f) { float bx = r.range(-1.3f, -.5f); Vec3 t{r.range(.2f, .6f), r.range(.15f, .4f), r.range(.12f, .35f)}; b.rbox({bx, .01f, a + .08f}, {bx + .55f, .30f, c - .06f}, .06f, M(r.f() < .4f ? L_JUTE : L_CURTAIN, t + Vec3{.15f, .15f, .15f}, .2f, 1.4f)); }
                if (r.f() < (ac ? .8f : .45f)) { float bx = r.range(-1.4f, -.7f); b.rbox({bx, 1.81f, a + .04f}, {bx + r.range(.5f, .8f), 2.02f, c - .04f}, .09f, M(L_CURTAIN, ac ? Vec3{1, 1, .95f} : Vec3{r.range(.3f, .8f), .45f, .4f}, .1f, 1.5f)); }
            }
            b.box({-1.6f, .70f, z + .80f}, {-1.28f, .725f, z + 1.12f}, M(L_PLY, {.8f, .75f, .7f}, .4f, 1.6f), 1); b.cyl({-1.3f, .33f, z + .96f}, {-1.3f, .70f, z + .96f}, .012f, .012f, CHROME, 6, false);
            if (r.f() < .5f) { b.cyl({-1.45f, .725f, z + .9f}, {-1.45f, .90f, z + .9f}, .032f, .030f, M(L_PLAIN, {.45f, .60f, .70f}, .9f, 1)); b.cyl({-1.45f, .90f, z + .9f}, {-1.45f, .93f, z + .9f}, .015f, .015f, M(L_PLAIN, {.1f, .25f, .6f}, .5f, 1)); }
            b.box({-1.598f, .60f, z + .93f}, {-1.585f, .68f, z + 1.02f}, M(L_PLAIN, {.9f, .9f, .85f}, .5f, 1), 1);     // charging socket
            b.rbox({1.06f, .40f, z + .07f}, {1.565f, .52f, z + BAY_LEN - .07f}, .035f, seat); b.box({1.05f, .33f, z + .06f}, {1.6f, .40f, z + BAY_LEN - .06f}, STEELM, .5f); solid(m, {1.04f, 0, z + .05f}, {1.6f, .53f, z + BAY_LEN - .05f});
            b.rbox({1.10f, 1.50f, z + .07f}, {1.565f, 1.59f, z + BAY_LEN - .07f}, .03f, seat); b.box({1.09f, 1.45f, z + .06f}, {1.6f, 1.50f, z + BAY_LEN - .06f}, STEELM, .5f); b.cyl({1.11f, 1.5f, z + .12f}, {1.11f, CEIL, z + .12f}, .006f, .006f, CHROME, 4, false);
            sign(m, D_BAY0 + i, {xe - .20f, 1.42f, z + .036f}, {-1, 0, 0}, .26f);
            if (ac) { b.cyl({xe + .02f, 2.05f, z}, {xe + .02f, 2.05f, z + BAY_LEN}, .012f, .012f, CHROME, 6, false); Material cu = M(L_CURTAIN, {1.1f, 1.f, .9f}, .12f, 1); b.curtain({xe + .02f, 2.04f, z + .04f}, {xe + .02f, 2.04f, z + .62f}, 1.75f, .035f, cu); b.curtain({xe + .02f, 2.04f, z + 1.32f}, {xe + .02f, 2.04f, z + 1.88f}, 1.75f, .035f, cu); b.curtain({1.03f, 2.04f, z + .10f}, {1.03f, 2.04f, z + .55f}, 1.45f, .03f, cu); }
        }
        if (i > 0 && i < BAYS) { b.box({-HALF_W, 0, z - .02f}, {xe, 2.22f, z + .02f}, part, .3f); solid(m, {-HALF_W, 0, z - .02f}, {xe, 2.2f, z + .02f}); b.cyl({xe + .01f, .0f, z}, {xe + .01f, 2.22f, z}, .016f, .016f, CHROME, 6); b.box({1.08f, .33f, z - .02f}, {HALF_W, CEIL - .3f, z + .02f}, part, .4f); for (int k = 0; k < 4; k++) b.cyl({xe + .01f, .55f + k * .32f, z}, {xe + .13f, .55f + k * .32f, z}, .010f, .010f, CHROME, 5); }
    }
    for (int i = 0; i < 4; i++) { Vec3 p{-.65f, CEIL - .06f, BAY0 + BAY_LEN * (2 * i + 1)}; if (!ac) { m.fans.push_back(p); for (int k = 0; k < 3; k++) for (int s = 0; s < 12; s++) { float a0 = s * PI / 6, a1 = (s + 1) * PI / 6, rr = .19f - k * .055f, y = p.y - .16f - k * .012f; b.cyl({p.x + rr * std::cos(a0), y, p.z + rr * std::sin(a0)}, {p.x + rr * std::cos(a1), y, p.z + rr * std::sin(a1)}, .003f, .003f, CHROME, 3, false); } b.cyl({p.x, p.y + .06f, p.z}, {p.x, p.y - .06f, p.z}, .05f, .06f, STEELM, 8); } }
    sign(m, D_ROUTE, {1.6f - .474f, 1.75f, BAY0 + .003f}, {-1, 0, 0}, .30f);
}

void Train::pantry(CoachModel& m) {
    MeshBuilder& b = m.mb; vestibules(m, false); Material ss = M(L_STEEL, {1.1f, 1.1f, 1.1f}, .7f, .6f, .7f), pot = M(L_PLAIN, {.62f, .60f, .56f}, .8f, 1, .8f);
    b.box({-HALF_W, 0, 3.2f}, {-.98f, .90f, 16.6f}, ss, .4f); b.box({-HALF_W, .90f, 3.15f}, {-.92f, .94f, 16.65f}, ss, .4f); solid(m, {-HALF_W, 0, 3.2f}, {-.95f, .94f, 16.6f});
    for (float z : {4.6f, 6.0f, 11.2f}) { b.cyl({-1.3f, .94f, z}, {-1.3f, 1.24f, z}, .20f, .22f, pot, 16); b.cyl({-1.3f, 1.24f, z}, {-1.3f, 1.27f, z}, .23f, .05f, pot, 16); }
    for (int i = 0; i < 3; i++) { float z = 8.f + i * .7f; b.cyl({-1.28f, .94f, z}, {-1.28f, .97f, z}, .16f, .16f, BLACKM, 12); b.cyl({-1.28f, .97f, z}, {-1.28f, .975f, z}, .05f, .05f, M(L_PLAIN, {.2f, .35f, .9f}, .2f, 1, 0, .22f), 8); }
    for (float y : {1.78f, 2.05f}) { b.box({-HALF_W, y, 3.2f}, {-1.24f, y + .025f, 16.6f}, ss, .6f); Rng r; r.s = uint32_t(y * 100); for (float z = 3.4f; z < 16.4f; z += r.range(.18f, .42f)) { float h = r.range(.08f, .2f), q = r.range(.045f, .08f); b.cyl({-1.42f, y + .025f, z}, {-1.42f, y + .025f + h, z}, q, q, M(L_PLAIN, {r.range(.3f, .8f), r.range(.25f, .6f), r.range(.2f, .4f)}, .6f, 1, .3f), 9); } }
    // serving island with a gap in the middle, crates on the far side
    for (int i = 0; i < 2; i++) { float z0 = i ? 11.4f : 4.6f; b.box({-.42f, 0, z0}, {.10f, .92f, z0 + 4.f}, ss, .4f); b.box({-.46f, .92f, z0 - .04f}, {.14f, .95f, z0 + 4.04f}, ss, .4f); solid(m, {-.45f, 0, z0}, {.12f, .95f, z0 + 4.f}); }
    for (int i = 0; i < 7; i++) { float z = 3.f + i * 2.f; if (i == 3) continue; int n = 2 + i % 3; for (int k = 0; k < n; k++) b.box({1.16f, k * .32f + .01f, z}, {1.58f, k * .32f + .31f, z + .6f}, M(k % 2 ? L_JUTE : L_PLY, {.8f, .7f, .6f}, .2f, 1.4f), .5f); solid(m, {1.14f, 0, z}, {1.6f, n * .32f, z + .6f}); }
    b.box({1.12f, 0, 9.0f}, {1.6f, 2.0f, 9.9f}, M(L_STEEL, {.66f, .74f, .72f}, .5f, .8f), .4f); solid(m, {1.12f, 0, 9.f}, {1.6f, 2.f, 9.9f}); b.box({1.105f, .1f, 9.44f}, {1.12f, 1.9f, 9.46f}, BLACKM, 1);
    b.cyl({-.16f, .95f, 5.4f}, {-.16f, .965f, 5.4f}, .11f, .11f, CHROME, 14); sign(m, D_PAPER, {-.16f, .953f, 12.2f}, {0, 0, 1}, .34f, {-1, 0, 0}); sign(m, D_LEAN, {1.598f, 1.9f, 7.f}, {0, 0, 1}, .4f);
}

void Train::guard(CoachModel& m) {
    MeshBuilder& b = m.mb; Rng r; r.s = 909; Material cage = M(L_STEEL, {.6f, .6f, .6f}, .5f, 1, .6f);
    for (float z = 5.2f; z < 17.5f; z += r.range(1.0f, 1.45f)) for (int s = 0; s < 2; s++) {
        if (z > 10.f && z < 13.2f && !s) continue; float w = r.range(.7f, 1.15f), d = r.range(.7f, .95f), y = 0; int n = 1 + r.i(3); float x0 = s ? HALF_W - std::min(w, .50f) : -HALF_W + .03f, x1 = s ? HALF_W - .02f : -HALF_W + w;
        for (int k = 0; k < n; k++) { float h = r.range(.38f, .62f), in = r.range(0, .07f); Material c = r.f() < .5f ? M(L_PLY, {.75f, .68f, .6f}, .2f, 1.1f) : M(L_JUTE, {.85f, .78f, .68f}, .1f, 1.6f); if (c.layer == L_PLY) { b.box({x0 + in, y, z + in}, {x1 - in, y + h, z + d - in}, c, .4f); b.box({x0 + in - .012f, y + h * .4f, z + in - .012f}, {x1 - in + .012f, y + h * .4f + .07f, z + d - in + .012f}, M(L_PLY, {.55f, .48f, .42f}, .2f, 2), 1); } else b.rbox({x0 + in, y, z + in}, {x1 - in, y + h, z + d - in}, .09f, c); y += h; }
        solid(m, {x0, 0, z}, {x1, y, z + d});
    }
    // guard's cubicle at the tail
    b.box({-HALF_W, 0, 3.6f}, {-.1f, CEIL, 3.64f}, WALLP, .4f); solid(m, {-HALF_W, 0, 3.6f}, {-.1f, CEIL, 3.64f}); b.box({-HALF_W, .72f, 2.4f}, {-.95f, .76f, 3.6f}, M(L_PLY, {.7f, .6f, .5f}, .3f, 1.2f), .5f); solid(m, {-HALF_W, 0, 2.4f}, {-.95f, .76f, 3.6f}); b.rbox({-1.5f, .02f, 1.6f}, {-1.0f, .46f, 2.1f}, .05f, SEAT); solid(m, {-1.5f, 0, 1.6f}, {-1.f, .46f, 2.1f});
    // the consignment: wire cage, white cold box, one crate torn open from the inside
    for (int i = 0; i <= 14; i++) { float z = 10.1f + i * .21f; b.cyl({-.50f, 0, z}, {-.50f, 2.1f, z}, .006f, .006f, cage, 4, false); if (i % 2 == 0) b.cyl({-.50f, i * .15f, 10.1f}, {-.50f, i * .15f, 11.35f}, .006f, .006f, cage, 4, false); }
    b.box({-1.55f, 0, 10.3f}, {-.95f, .62f, 11.4f}, M(L_PLAIN, {.92f, .92f, .9f}, .5f, 1), .3f); b.box({-1.55f, .63f, 11.38f}, {-.95f, 1.15f, 11.43f}, M(L_PLAIN, {.92f, .92f, .9f}, .5f, 1), .3f); solid(m, {-1.55f, 0, 10.3f}, {-.95f, .62f, 11.4f}); sign(m, D_BIO, {-.949f, .34f, 10.85f}, {0, 0, -1}, .40f);
    b.box({-1.5f, .0f, 12.0f}, {-.8f, .05f, 12.9f}, M(L_PLY, {.6f, .5f, .45f}, .2f, 1.1f), .4f); for (int i = 0; i < 9; i++) { float a = i * .7f; b.box({-1.5f + .08f * i, .05f, 12.f}, {-1.46f + .08f * i, .22f + .3f * std::fabs(std::sin(a * 2)), 12.03f}, M(L_PLY, {.6f, .5f, .45f}, .2f, 2), 1); b.box({-1.5f, .05f, 12.03f + .09f * i}, {-1.47f, .15f + .35f * std::fabs(std::sin(a)), 12.08f + .09f * i}, M(L_PLY, {.6f, .5f, .45f}, .2f, 2), 1); } sign(m, D_BIO, {-1.1f, .052f, 12.5f}, {1, 0, .3f}, .5f, {-.3f, 0, 1});
    sign(m, D_HAND, {-HALF_W + .002f, 1.35f, 12.6f}, {0, 0, 1}, .5f); sign(m, D_SPLAT, {-HALF_W + .002f, 1.5f, 10.9f}, {0, 0, 1}, .7f); sign(m, D_POOL, {-.4f, .004f, 11.8f}, {1, 0, 0}, 1.7f, {0, 0, 1}); sign(m, D_POOL, {.6f, .005f, 15.f}, {0, 0, 1}, 1.3f, {-1, 0, 0}); sign(m, D_SCRAWL, {HALF_W - .002f, 1.95f, 17.f}, {0, 0, -1}, .95f);
    b.box({1.1f, 0, 1.2f}, {1.6f, 1.95f, 2.0f}, M(L_STEEL, {.5f, .58f, .5f}, .5f, .8f), .4f); solid(m, {1.1f, 0, 1.2f}, {1.6f, 1.95f, 2.f});
}

void Train::engine(CoachModel& m) {
    MeshBuilder& b = m.mb; Material mach = M(L_STEEL, {.42f, .50f, .46f}, .5f, .8f, .2f), pipe = M(L_PLAIN, {.55f, .32f, .12f}, .6f, 1, .7f);
    b.box({-HALF_W, 0, 1.4f}, {.12f, 1.75f, 12.8f}, mach, .4f); solid(m, {-HALF_W, 0, 1.4f}, {.12f, 1.75f, 12.8f}); for (int i = 0; i < 9; i++) { float z = 1.9f + i * 1.25f; b.box({.12f, .3f, z}, {.17f, 1.5f, z + .85f}, M(L_STEEL, {.55f, .6f, .58f}, .5f, 1), .4f); for (int k = 0; k < 7; k++) b.box({.165f, .42f + k * .14f, z + .08f}, {.18f, .47f + k * .14f, z + .77f}, BLACKM, 1); }
    for (int i = 0; i < 3; i++) b.cyl({.25f - i * .2f, 2.05f + i * .05f, 1.f}, {.25f - i * .2f, 2.05f + i * .05f, 13.4f}, .035f, .035f, i == 1 ? STEELM : pipe, 8); b.box({1.2f, 0, 2.f}, {HALF_W, 1.9f, 12.6f}, mach, .5f); solid(m, {1.2f, 0, 2.f}, {HALF_W, 1.9f, 12.6f}); for (int i = 0; i < 6; i++) b.sphere({1.19f, 1.55f, 3.f + i * 1.7f}, {.02f, .02f, .02f}, M(L_PLAIN, i % 3 ? Vec3{.2f, .9f, .3f} : Vec3{1, .25f, .1f}, .3f, 1, 0, .5f), 6);
    // bulkhead into the cab
    b.box({-HALF_W, 0, 14.f}, {.22f, CEIL, 14.05f}, STEELM, .4f); b.box({1.08f, 0, 14.f}, {HALF_W, CEIL, 14.05f}, STEELM, .4f); b.box({.22f, 2.0f, 14.f}, {1.08f, CEIL, 14.05f}, STEELM, .5f); solid(m, {-HALF_W, 0, 14.f}, {.22f, CEIL, 14.05f}); solid(m, {1.08f, 0, 14.f}, {HALF_W, CEIL, 14.05f});
    // desk, gauges, handles, seats
    b.box({-1.55f, 0, 18.3f}, {1.55f, .82f, 19.6f}, M(L_STEEL, {.5f, .52f, .5f}, .4f, .8f), .4f); b.quad({1.55f, .82f, 18.2f}, {-1.55f, .82f, 18.2f}, {-1.55f, 1.02f, 18.9f}, {1.55f, 1.02f, 18.9f}, M(L_STEEL, {.22f, .24f, .24f}, .5f, 1), .4f); b.box({-1.55f, .8f, 18.9f}, {1.55f, 1.02f, 19.6f}, BLACKM, .5f); solid(m, {-1.6f, 0, 18.2f}, {1.6f, 2, 20.f});
    for (int i = 0; i < 7; i++) { float x = 1.1f - i * .22f; Vec3 c{x, .955f, 18.62f}, n = normalize({0, .96f, -.27f}); b.cyl(c, c + n * .02f, .075f, .072f, CHROME, 16); b.cyl(c + n * .021f, c + n * .022f, .064f, .064f, M(L_PLAIN, {.95f, .85f, .6f}, .3f, 1, 0, .26f), 16); b.box(c + n * .024f - Vec3{.003f, 0, .0f}, c + n * .026f + Vec3{.003f, .001f, .045f}, BLACKM, 1); }
    for (int i = 0; i < 2; i++) { float x = i ? -.75f : .55f; b.cyl({x, .87f, 18.42f}, {x, 1.02f, 18.35f}, .014f, .014f, CHROME, 8); b.sphere({x, 1.04f, 18.34f}, {.032f, .032f, .032f}, M(L_PLAIN, i ? Vec3{.7f, .08f, .05f} : Vec3{.06f, .06f, .06f}, .8f, 1), 10); b.cyl({i ? -.9f : .7f, 0, 17.3f}, {i ? -.9f : .7f, .45f, 17.3f}, .05f, .05f, STEELM, 8); b.rbox({(i ? -.9f : .7f) - .23f, .45f, 17.08f}, {(i ? -.9f : .7f) + .23f, .54f, 17.52f}, .04f, SEAT); b.rbox({(i ? -.9f : .7f) - .22f, .58f, 17.02f}, {(i ? -.9f : .7f) + .22f, 1.08f, 17.10f}, .04f, SEAT); solid(m, {(i ? -.9f : .7f) - .2f, 0, 17.05f}, {(i ? -.9f : .7f) + .2f, 1.f, 17.5f}); }
    // nose and windscreen
    Material red = M(L_STEEL, {.72f, .20f, .13f}, .4f, .5f); b.box({-1.67f, -.2f, 19.6f}, {1.67f, 1.12f, 20.f}, red, .8f); b.box({-1.67f, 1.85f, 19.6f}, {1.67f, CEIL + .3f, 20.f}, red, .8f); b.box({-1.67f, 1.12f, 19.6f}, {-1.5f, 1.85f, 20.f}, red, 1); b.box({1.5f, 1.12f, 19.6f}, {1.67f, 1.85f, 20.f}, red, 1); b.box({-.05f, 1.12f, 19.6f}, {.05f, 1.85f, 20.f}, red, 1); m.glass.quadUv({1.5f, 1.12f, 19.8f}, {-1.5f, 1.12f, 19.8f}, {-1.5f, 1.85f, 19.8f}, {1.5f, 1.85f, 19.8f}, BLACKM, {0, 0}, {3, .73f});
    b.cyl({0, 2.4f, 19.9f}, {0, 2.4f, 20.06f}, .2f, .2f, CHROME, 16); b.cyl({0, 2.4f, 20.06f}, {0, 2.4f, 20.07f}, .17f, .17f, M(L_PLAIN, {1, .95f, .8f}, .3f, 1, 0, .9f), 16); for (float x : {-1.2f, 1.2f}) b.cyl({x, .5f, 20.f}, {x, .5f, 20.03f}, .08f, .08f, M(L_PLAIN, {1, .2f, .1f}, .3f, 1, 0, .5f), 12); b.box({-1.4f, -.85f, 19.7f}, {1.4f, -.35f, 20.25f}, M(L_STEEL, {.3f, .28f, .27f}, .3f, 1), 1);
}

void Train::buildModel(int t) {
    CoachModel& m = model[t]; m = CoachModel(); shell(m, t);
    switch (t) { case T_SLEEPER: sleeper(m, false); break; case T_AC: sleeper(m, true); break; case T_PANTRY: pantry(m); break; case T_GUARD: guard(m); break; default: engine(m); }
    m.mb.bakeAO(); m.mb.occ.clear();
}

void Train::buildShared() {
    for (auto& s : shared_) s = MeshBuilder(); MeshBuilder* s = shared_;
    for (int i = 0; i < 3; i++) { Material g = i == 0 ? M(L_PLAIN, {1, .96f, .84f}, .2f, 1, 0, .62f) : i == 1 ? M(L_PLAIN, {.55f, .55f, .52f}, .5f, 1) : M(L_PLAIN, {1, .10f, .05f}, .2f, 1, 0, .5f); s[i].box({-.09f, -.0f, -.36f}, {.09f, .04f, .36f}, STEELM, 1); s[i].cyl({0, -.012f, -.31f}, {0, -.012f, .31f}, .022f, .022f, g, 8); }
    for (int i = 0; i < 4; i++) { float a = i * PI / 2; s[3].quad({std::cos(a) * .03f, 0, std::sin(a) * .03f}, {std::cos(a - .35f) * .17f, .015f, std::sin(a - .35f) * .17f}, {std::cos(a + .35f) * .17f, -.015f, std::sin(a + .35f) * .17f}, {std::cos(a + .2f) * .03f, 0, std::sin(a + .2f) * .03f}, STEELM); }
    Material leaf = M(L_STEEL, {.78f, .82f, .80f}, .5f, .8f, .2f); MeshBuilder& d = s[4]; d.box({-.43f, .02f, -.025f}, {.43f, 1.15f, .025f}, leaf, .4f); d.box({-.43f, 1.65f, -.025f}, {.43f, 1.97f, .025f}, leaf, .4f); d.box({-.43f, 1.15f, -.025f}, {-.18f, 1.65f, .025f}, leaf, 1); d.box({.18f, 1.15f, -.025f}, {.43f, 1.65f, .025f}, leaf, 1); d.cyl({-.33f, .95f, .05f}, {-.33f, 1.15f, .05f}, .014f, .014f, CHROME, 6); d.cyl({-.33f, .95f, -.05f}, {-.33f, 1.15f, -.05f}, .014f, .014f, CHROME, 6); d.box({-.40f, 1.04f, .025f}, {-.26f, 1.08f, .045f}, CHROME, 1);
    s[5].box({-.02f, .02f, 0}, {.02f, 2.02f, .76f}, leaf, .4f); s[5].box({-.03f, 1.2f, .2f}, {.03f, 1.6f, .56f}, BLACKM, 1);
    MeshBuilder& rod = s[6]; rod.cyl({0, -.18f, 0}, {0, .52f, 0}, .013f, .013f, M(L_STEEL, {.8f, .6f, .5f}, .5f, 3, .5f), 8); rod.cyl({0, .50f, 0}, {.07f, .57f, 0}, .013f, .010f, STEELM, 6); rod.cyl({0, -.18f, 0}, {0, -.03f, 0}, .016f, .016f, M(L_CURTAIN, {.4f, .35f, .3f}, .1f, 4), 8);
    MeshBuilder& ex = s[7]; Material red = M(L_STEEL, {1.f, .13f, .09f}, .65f, 1.2f); ex.cyl({0, -.30f, 0}, {0, .12f, 0}, .075f, .075f, red, 16); ex.cyl({0, .12f, 0}, {0, .17f, 0}, .075f, .025f, red, 16); ex.cyl({0, .17f, 0}, {0, .22f, 0}, .02f, .02f, CHROME, 8); ex.box({-.012f, .20f, -.02f}, {.012f, .23f, .10f}, BLACKM, 1); ex.cyl({0, .19f, 0}, {.06f, .05f, .07f}, .010f, .010f, BLACKM, 6); ex.cyl({.06f, .05f, .07f}, {.06f, -.02f, .09f}, .012f, .024f, BLACKM, 8); ex.cyl({0, -.12f, 0}, {0, -.02f, 0}, .0765f, .0765f, M(L_PANEL, {1, 1, .95f}, .3f, 2), 16, false);
    MeshBuilder& kn = s[8]; kn.box({-.010f, -.07f, -.014f}, {.010f, .05f, .014f}, M(L_PLY, {.35f, .25f, .2f}, .4f, 5), 1); kn.quad({0, .05f, -.016f}, {0, .05f, .022f}, {0, .20f, .020f}, {0, .26f, -.012f}, CHROME); kn.quad({0, .05f, .022f}, {0, .05f, -.016f}, {0, .26f, -.012f}, {0, .20f, .020f}, CHROME);
    MeshBuilder& ph = s[9]; ph.rbox({-.036f, -.075f, -.005f}, {.036f, .075f, .005f}, .004f, BLACKM); ph.quad({.032f, -.068f, -.0056f}, {-.032f, -.068f, -.0056f}, {-.032f, .068f, -.0056f}, {.032f, .068f, -.0056f}, M(L_PLAIN, {.45f, .62f, .75f}, .3f, 1, 0, .30f)); ph.cyl({.022f, .058f, .005f}, {.022f, .058f, .0065f}, .006f, .006f, M(L_PLAIN, {1, 1, 1}, .3f, 1, 0, .8f), 8);
    MeshBuilder& gu = s[10]; Material gm = M(L_STEEL, {.22f, .22f, .24f}, .7f, 3, .8f); gu.box({-.012f, .02f, 0}, {.012f, .05f, .18f}, gm, 1); gu.cyl({0, .042f, .05f}, {0, .042f, .20f}, .008f, .008f, gm, 8); gu.cyl({0, .032f, .02f}, {0, .032f, .065f}, .021f, .021f, gm, 10); gu.box({-.012f, -.09f, -.035f}, {.012f, .02f, .01f}, M(L_PLY, {.3f, .2f, .15f}, .5f, 5), 1);
    MeshBuilder& cs = s[11]; cs.rbox({-.20f, 0, -.13f}, {.20f, .26f, .13f}, .02f, M(L_PLAIN, {.90f, .91f, .90f}, .6f, 1)); cs.box({-.2f, .15f, -.132f}, {.2f, .165f, .132f}, BLACKM, 1); cs.cyl({-.06f, .29f, 0}, {.06f, .29f, 0}, .01f, .01f, BLACKM, 6); cs.box({-.05f, .05f, .13f}, {.05f, .12f, .134f}, M(L_PLAIN, {.3f, .8f, 1.f}, .3f, 1, 0, .5f), 1); cs.box({-.12f, .19f, .13f}, {.12f, .23f, .134f}, M(L_PLAIN, {.8f, .1f, .08f}, .3f, 1), 1);
    s[12].cyl({0, 0, 0}, {0, .17f, 0}, .032f, .030f, M(L_PLAIN, {.45f, .62f, .72f}, .9f, 1), 10); s[12].cyl({0, .17f, 0}, {0, .20f, 0}, .015f, .015f, M(L_PLAIN, {.1f, .25f, .6f}, .5f, 1), 8);
    Material yel = M(L_PLAIN, {1, .80f, .10f}, .7f, 1); s[13].sphere({0, .035f, 0}, {.045f, .035f, .055f}, yel, 12); s[13].sphere({0, .085f, .025f}, {.028f, .028f, .028f}, yel, 10); s[13].cyl({0, .083f, .048f}, {0, .080f, .070f}, .012f, .004f, M(L_PLAIN, {1, .4f, .05f}, .6f, 1), 6);
    s[14].cyl({0, 0, 0}, {0, .012f, 0}, .05f, .05f, BLACKM, 14); s[14].sphere({0, .012f, 0}, {.045f, .035f, .045f}, M(L_PLAIN, {.9f, .72f, .35f}, .9f, 1, .9f), 12); s[14].cyl({0, .045f, 0}, {0, .06f, 0}, .006f, .009f, CHROME, 6);
    s[15].rbox({-.024f, 0, -.055f}, {.024f, .018f, .055f}, .008f, M(L_PLAIN, {.25f, .32f, .5f}, .5f, 1)); s[15].box({-.017f, .018f, .01f}, {.017f, .0185f, .045f}, M(L_PLAIN, {.6f, .75f, .4f}, .3f, 1, 0, .25f), 1);
    s[16].cyl({0, .01f, 0}, {.09f, .01f, 0}, .005f, .005f, CHROME, 6); s[16].cyl({0, .005f, 0}, {0, .015f, 0}, .022f, .022f, CHROME, 10); s[16].box({.065f, .008f, 0}, {.072f, .012f, .025f}, CHROME, 1); s[16].box({-.05f, .004f, -.02f}, {-.015f, .012f, .02f}, M(L_PLAIN, {.9f, .2f, .1f}, .3f, 1), 1);
    s[17].cyl({0, 0, -.09f}, {0, 0, .05f}, .017f, .017f, BLACKM, 10); s[17].cyl({0, 0, .05f}, {0, 0, .09f}, .017f, .028f, BLACKM, 12); s[17].cyl({0, 0, .089f}, {0, 0, .092f}, .024f, .024f, M(L_PLAIN, {1, .97f, .88f}, .3f, 1, 0, .9f), 12);
}

void Train::uploadAll(Renderer& r) {
    for (auto& m : model) { m.mesh = r.upload(m.mb); m.glassMesh = r.upload(m.glass); }
    Mesh* out[18] = {&lampOn, &lampOff, &lampRed, &fan, &slab, &extLeaf, &propRod, &propExt, &propKnife, &propPhone, &propGun, &propCase, &propBottle, &propDuck, &propBell, &propHandset, &propKey, &propTorch};
    for (int i = 0; i < 18; i++) *out[i] = r.upload(shared_[i]);
}

void Train::reset() {
    items.clear(); hides.clear(); for (auto& d : door) d = Door(); for (auto& l : lamp) l = LAMP_ON; extDoor = 0;
    auto add = [&](Kind k, int c, Vec3 p, int arg = 0) { items.push_back({k, c, p + Vec3{0, 0, coachZ(c)}, arg}); };
    auto hide = [&](int c, Vec3 eye, float yaw, Vec3 entry, int type) { Vec3 o{0, 0, coachZ(c)}; add(K_HIDE, c, {entry.x, type == 0 ? .45f : 1.2f, entry.z}, int(hides.size())); hides.push_back({c, eye + o, yaw, entry + o, type}); };
    for (int j = 0; j < COACHES - 1; j++) items.push_back({K_DOOR, j, {0, 1.1f, doorZ(j)}, j});
    for (int c = 0; c < COACHES; c++) {
        CoachType t = typeOf(c);
        if (t == T_SLEEPER || t == T_AC) {
            for (int i = 0; i < BAYS; i++) {
                float z = BAY0 + i * BAY_LEN; add(K_SEAT, c, {-.5f, .6f, z + .33f}, i * 2); add(K_SEAT, c, {-.5f, .6f, z + BAY_LEN - .33f}, i * 2 + 1);
                if (i % 2 == 0) { if (t == T_AC) hide(c, {-.55f, 1.15f, z + .32f}, PI / 2 - .25f, {.40f, 1.f, z + .75f}, 2); else hide(c, {-.45f, .20f, z + .36f}, PI / 2 - .15f, {.05f, 0, z + .85f}, 0); }
                if (i % 3 == 1) add(K_CHARGE, c, {-1.5f, .66f, z + .97f});
            }
            add(K_CHAIN, c, {.65f, 2.05f, BAY0});
        }
        if (t == T_SLEEPER || t == T_AC) for (int e = 0; e < 2; e++) { float z = e ? COACH_LEN - 1.64f : 1.64f; if (c == C_S3 && e == 1) { add(K_MEERA, c, {.2f, 1.1f, z}); continue; } hide(c, {-.15f, 1.45f, z}, PI / 2, {.62f, 0, z}, 1); }
        if (t != T_ENGINE && t != T_GUARD) for (int e = 0; e < 2; e++) add(K_LOCKER, c, {1.1f, 1.1f, e ? COACH_LEN - 1.64f : 1.64f}, c * 2 + e);
    }
    hide(C_PANTRY, {1.30f, 1.45f, 9.45f}, -PI / 2, {.85f, 0, 9.45f}, 3); hide(C_GUARD, {1.35f, 1.45f, 1.6f}, -PI / 2, {.85f, 0, 1.6f}, 3);
    add(K_BELL, C_PANTRY, {-.16f, .99f, 5.4f}); add(K_WEAPON, C_PANTRY, {-.18f, .97f, 12.9f}, 2); add(K_WEAPON, C_S2, {1.04f, .8f, 19.2f}, 0); add(K_WEAPON, C_S3, {-1.45f, .4f, .5f}, 1); add(K_NOTE, C_PANTRY, {-.16f, 1.0f, 12.2f}, 0);
    add(K_DUCK, C_S4, {1.3f, .56f, BAY0 + 6.5f * BAY_LEN}); add(K_POSTER, C_S2, {1.1f, 1.3f, BAY0 + 1.0f * BAY_LEN - .03f});
    add(K_CASE, C_GUARD, {-1.25f, .66f, 10.8f}); add(K_KEY, C_GUARD, {-1.2f, .78f, 2.9f}); add(K_REVOLVER, C_GUARD, {-1.35f, .78f, 3.2f}); add(K_NOTE, C_GUARD, {-1.1f, .78f, 2.6f}, 1); add(K_CONTROLS, C_ENGINE, {.55f, 1.f, 18.35f});
    // loose food, water and old handsets worth picking up. arg: 0 water 1 handset
    const struct { int c, bay, side, a; } loot[] = {{C_S2, 5, 0, 0}, {C_S2, 7, 1, 1}, {C_S3, 1, 0, 0}, {C_S3, 4, 1, 1}, {C_S3, 6, 0, 0}, {C_S4, 2, 0, 1}, {C_S4, 5, 1, 0}, {C_S4, 7, 0, 1}, {C_B1, 3, 0, 0}, {C_B1, 6, 1, 0}};
    for (auto& l : loot) add(K_LOOT, l.c, {l.side ? 1.3f : -.2f, .53f, BAY0 + l.bay * BAY_LEN + (l.side ? .9f : .3f)}, l.a);
}

void Train::update(float dt, float) {
    for (auto& d : door) { d.shake = std::max(0.f, d.shake - dt * 3); d.open = d.broken ? 1.f : moveTo(d.open, d.want ? 1.f : 0.f, dt * 2.6f); }
}

static void pushOut(Vec3& p, float r, const Box& b) {
    float x = clampf(p.x, b.a.x, b.b.x), z = clampf(p.z, b.a.z, b.b.z), dx = p.x - x, dz = p.z - z, d2 = dx * dx + dz * dz; if (d2 >= r * r) return;
    if (d2 > 1e-8f) { float d = std::sqrt(d2); p.x = x + dx / d * r; p.z = z + dz / d * r; return; }
    float l = p.x - b.a.x, R = b.b.x - p.x, n = p.z - b.a.z, f = b.b.z - p.z, m = std::min(std::min(l, R), std::min(n, f));
    if (m == l) p.x = b.a.x - r; else if (m == R) p.x = b.b.x + r; else if (m == n) p.z = b.a.z - r; else p.z = b.b.z + r;
}

Vec3 Train::collide(Vec3 p, float r, bool, bool plat) const {
    for (int it = 0; it < 3; it++) {
        if (plat && p.x < -HALF_W - .02f) {                 // out on the platform: only the coach side pushes back
            p.x = clampf(p.x, -9.6f, 9.f); p.z = clampf(p.z, 1.f, COACHES * COACH_PITCH - 1.f);
            int c = coachAt(p.z); float l = p.z - coachZ(c); bool gap = typeOf(c) != T_ENGINE && ((l > .12f + r * .8f && l < .88f - r * .8f) || (l > COACH_LEN - .88f + r * .8f && l < COACH_LEN - .12f - r * .8f)); if (!gap && p.x > -1.7f - r) p.x = -1.7f - r; continue;
        }
        int c0 = coachAt(p.z);
        for (int c = std::max(0, c0 - 1); c <= std::min(COACHES - 1, c0 + 1); c++) {
            float z = coachZ(c); if (p.z < z - 1.f || p.z > z + COACH_LEN + 1.f) continue;
            for (const Box& b : model[typeOf(c)].solid) {
                if (plat && b.a.x < -HALF_W - .1f && b.b.z - b.a.z > 15.f) {    // left wall has open doors now
                    float l = p.z - z; bool gap = typeOf(c) != T_ENGINE && ((l > .10f && l < .90f) || (l > COACH_LEN - .90f && l < COACH_LEN - .10f)); if (gap) { if (p.x < -1.3f) { float a = l < 5 ? .12f : COACH_LEN - .88f; p.z = clampf(p.z, z + a + r * .8f, z + a + .76f - r * .8f); } continue; }
                }
                pushOut(p, r, {b.a + Vec3{0, 0, z}, b.b + Vec3{0, 0, z}});
            }
        }
        for (int j = 0; j < COACHES - 1; j++) if (door[j].open < .7f) pushOut(p, r, {{-.45f, 0, doorZ(j) - .04f}, {.45f, 2, doorZ(j) + .04f}});
    }
    return p;
}

bool Train::doorBlocks(float a, float b) const { if (a > b) std::swap(a, b); for (int j = 0; j < COACHES - 1; j++) if (door[j].open < .5f && a < doorZ(j) && b > doorZ(j)) return true; return false; }

bool Train::sees(Vec3 a, Vec3 b) const {
    bool oa = a.x < -1.75f, ob = b.x < -1.75f; if (oa || ob) return oa && ob;      // platform: open ground
    if (doorBlocks(a.z, b.z)) return false; float dz = std::fabs(a.z - b.z); if (dz < 1.2f) return true;
    if (coachAt(a.z) != coachAt(b.z)) return std::fabs(a.x) < .5f && std::fabs(b.x) < .9f && dz < 9.f;
    return a.x > .1f && b.x > .1f;                          // anything inside a bay is behind the partitions
}

float Train::lampLevel(int c, int l, float t) const {
    switch (lamp[c]) {
    case LAMP_ON: return 1.f; case LAMP_OFF: return 0.f; case LAMP_RED: return -.6f;
    default: { float n = hash1(std::floor(t * 11) + l * 17 + c * 5), m = hash1(std::floor(t * 1.3f) + l * 3 + c); return l == 1 ? 0.f : m > .55f ? (n > .45f ? 1.f : .08f) : (n > .97f ? .2f : .85f); }
    }
}

void Train::drawCoach(Renderer& r, int c, float time, bool shadow, bool) {
    CoachModel& m = model[typeOf(c)]; Vec3 o{0, 0, coachZ(c)}; r.draw(m.mesh, translate(o));
    if (c < COACHES - 1) { const Door& d = door[c]; if (d.broken) r.draw(slab, translate({.25f, .02f, doorZ(c) + .9f}) * rotY(.35f) * fromQuat(axisAngle({1, 0, 0}, PI / 2))); else r.draw(slab, translate({d.open * .86f + std::sin(time * 60) * d.shake * .012f, 0, doorZ(c) + std::sin(time * 47) * d.shake * .015f})); }
    if (typeOf(c) != T_ENGINE) for (int e = 0; e < 2; e++) r.draw(extLeaf, translate(o + Vec3{-HALF_W - .035f, 0, e ? COACH_LEN - .88f : .12f}) * rotY(extDoor * 1.75f));
    if (shadow) return;
    for (int i = 0; i < int(m.lamps.size()); i++) { float l = lampLevel(c, i, time); r.draw(l < 0 ? lampRed : l > .3f ? lampOn : lampOff, translate(o + m.lamps[i])); }
    for (Vec3 f : m.fans) r.draw(fan, translate(o + f + Vec3{0, -.1f, 0}) * rotY(lamp[c] == LAMP_OFF ? .4f : time * 17));
}

void Train::drawDecals(Renderer& r, int c) {
    Vec3 o{0, 0, coachZ(c)}; for (auto& d : model[typeOf(c)].decals) r.sprite(d.c + o, d.r, d.u, decalUv(d.d), {1, 1, 1}, 1);
    static const int plate[COACHES] = {D_COACH_GS, D_COACH_S4, D_COACH_S3, D_COACH_S2, D_COACH_PC, D_COACH_B1, D_COACH_ENG};
    for (int e = 0; e < 2; e++) { float z = e ? COACH_LEN - .064f : .064f, s = e ? 1.f : -1.f; if (c == C_ENGINE && e) continue; r.sprite(o + Vec3{0, 2.2f, z}, Vec3{s * .16f, 0, 0}, {0, .107f, 0}, decalUv(plate[c]), {1, 1, 1}, 1); }
    r.sprite(o + Vec3{-1.675f, 1.95f, 1.6f}, {0, 0, .30f}, {0, .2f, 0}, decalUv(plate[c]), {1, 1, 1}, 1); if (c != C_ENGINE) r.sprite(o + Vec3{-1.675f, 1.95f, COACH_LEN - 1.6f}, {0, 0, .30f}, {0, .2f, 0}, decalUv(plate[c]), {1, 1, 1}, 1);
    if (c == C_S2) r.sprite(o + Vec3{1.3f, 1.25f, BAY0 + BAY_LEN - .022f}, {.13f, 0, 0}, {0, .1755f, 0}, decalUv(D_MISSING), {1, 1, 1}, 1);
}
void Train::drawGlass(Renderer& r, int c) { r.draw(model[typeOf(c)].glassMesh, translate({0, 0, coachZ(c)}), true); }
