// Everything the player looks at: scene assembly, the world outside the windows, HUD and menus.
#include "game.h"
#include "../platform/platform.h"
#include <algorithm>
#include <cstdio>

static float cz(int c) { return Train::coachZ(c); }
static const uint32_t INK = 0xe9e3d4ff, DIM = 0xe9e3d499, AMBER = 0xe0a92eff, BLOOD = 0xb3261eff, SHADE = 0x0c0c0db8;
static uint32_t alpha(uint32_t c, float a) { return (c & 0xffffff00u) | uint32_t(sat(a) * (c & 255)); }
static Material mt(Layer l, Vec3 t, float g = .3f, float uv = .7f, float e = 0, float me = 0) { Material m; m.layer = l; m.tint = t; m.gloss = g; m.uv = uv; m.emis = e; m.metal = me; return m; }
static const float TRACK_LEN = 48.f;

void Game::buildOutside() {
    for (auto& m : outMb) m = MeshBuilder(); MeshBuilder& t = outMb[0]; const float L = TRACK_LEN; const float G = -1.21f;     // rail head level under our floor
    Material field = mt(L_FIELD, {.75f, .8f, .7f}, .1f, .22f), bal = mt(L_GRAVEL, {.8f, .78f, .75f}, .25f, .5f), rail = mt(L_STEEL, {.8f, .7f, .62f}, .8f, 1.5f, 0, .8f), slee = mt(L_CONCRETE, {.7f, .7f, .68f}, .2f, .8f);
    t.quad({7.8f, G - .55f, L}, {150, G - 1.2f, L}, {150, G - 1.2f, 0}, {7.8f, G - .55f, 0}, field, 24); t.quad({-150, G - 1.2f, L}, {-3.4f, G - .55f, L}, {-3.4f, G - .55f, 0}, {-150, G - 1.2f, 0}, field, 24);
    t.quad({-2.3f, G - .15f, L}, {6.7f, G - .15f, L}, {6.7f, G - .15f, 0}, {-2.3f, G - .15f, 0}, bal, 4); t.quad({-3.6f, G - .58f, L}, {-2.3f, G - .15f, L}, {-2.3f, G - .15f, 0}, {-3.6f, G - .58f, 0}, bal, 4); t.quad({6.7f, G - .15f, L}, {8.f, G - .58f, L}, {8.f, G - .58f, 0}, {6.7f, G - .15f, 0}, bal, 4);
    for (float x : {0.f, 4.5f}) { for (float s : {-.80f, .80f}) t.box({x + s - .035f, G - .15f, 0}, {x + s + .035f, G, L}, rail, 30); for (float z = .3f; z < L; z += .65f) t.box({x - 1.3f, G - .18f, z}, {x + 1.3f, G - .10f, z + .25f}, slee, 5); }
    Material pole = mt(L_STEEL, {.6f, .6f, .6f}, .3f, 1); for (float s : {-1.f, 1.f}) { float x = s < 0 ? -3.3f : 7.6f; t.box({x - .11f, G - .6f, 20.f}, {x + .11f, 5.8f, 20.22f}, pole, 3); t.cyl({x, 5.2f, 20.1f}, {x - s * 3.1f, 4.7f, 20.1f}, .035f, .035f, pole, 6); t.cyl({x, 4.3f, 20.1f}, {x - s * 3.1f, 4.7f, 20.1f}, .03f, .03f, pole, 6); }
    for (float x : {0.f, 4.5f}) { t.cyl({x, 4.4f, 0}, {x, 4.4f, L}, .012f, .012f, mt(L_PLAIN, {.1f, .1f, .1f}), 4, false); t.cyl({x, 5.1f, 0}, {x, 5.1f, L}, .012f, .012f, mt(L_PLAIN, {.1f, .1f, .1f}), 4, false); }

    // one station, used for both ends of the line and the one we do not stop at
    MeshBuilder& s = outMb[1]; Material con = mt(L_CONCRETE, {.85f, .83f, .8f}, .35f, .4f), wall = mt(L_PANEL, {.78f, .60f, .42f}, .2f, .35f), roof = mt(L_STEEL, {.5f, .55f, .55f}, .3f, .4f), post = mt(L_BLUE, {.8f, .9f, .9f}, .4f, .8f), yel = mt(L_CONCRETE, {1.4f, 1.05f, .22f}, .3f, .8f), wood = mt(L_PLY, {.75f, .62f, .5f}, .3f, 1);
    s.quad({-9.95f, 0, 160}, {-1.80f, 0, 160}, {-1.80f, 0, -8}, {-9.95f, 0, -8}, con, 1.6f); s.quad({-1.80f, -1.4f, 160}, {-1.80f, -1.4f, -8}, {-1.80f, 0, -8}, {-1.80f, 0, 160}, con, 3); s.box({-2.32f, -.01f, -8}, {-2.12f, .006f, 160}, yel, 4); s.occ.push_back({{-10, -.3f, -8}, {-1.8f, 0, 160}});
    // back wall with the booking window at z=53 and the gate at z=44
    auto wl = [&](float a, float b, float y0, float y1) { s.box({-10.1f, y0, a}, {-9.8f, y1, b}, wall, 1.1f); }; wl(-8, 42.4f, 0, 3.5f); wl(45.6f, 52.2f, 0, 3.5f); wl(53.8f, 160, 0, 3.5f); wl(42.4f, 45.6f, 2.7f, 3.5f); wl(52.2f, 53.8f, 0, .95f); wl(52.2f, 53.8f, 1.75f, 3.5f); s.box({-10.3f, .95f, 52.1f}, {-9.6f, 1.0f, 53.9f}, wood, 1); for (int i = 0; i < 9; i++) if (i != 4) s.cyl({-9.95f, 1.f, 52.3f + i * .18f}, {-9.95f, 1.75f, 52.3f + i * .18f}, .012f, .012f, roof, 5, false);
    s.box({-12.6f, 0, 51.f}, {-12.5f, 3.2f, 55.f}, wall, 1); s.box({-12.6f, 3.1f, 51.f}, {-10.1f, 3.2f, 55.f}, wall, 1); s.box({-12.6f, 0, 50.9f}, {-10.1f, 3.2f, 51.f}, wall, 1); s.box({-12.6f, 0, 55.f}, {-10.1f, 3.2f, 55.1f}, wall, 1); s.quad({-12.6f, .01f, 55}, {-10.1f, .01f, 55}, {-10.1f, .01f, 51}, {-12.6f, .01f, 51}, con); s.box({-12.45f, 1.1f, 51.5f}, {-12.2f, 2.3f, 54.5f}, wood, 1);
    s.quad({-9.8f, 3.5f, 160}, {-3.2f, 4.0f, 160}, {-3.2f, 4.0f, -8}, {-9.8f, 3.5f, -8}, roof, 5); s.quad({-9.8f, 3.45f, -8}, {-3.2f, 3.95f, -8}, {-3.2f, 3.95f, 160}, {-9.8f, 3.45f, 160}, roof, 3); s.box({-3.25f, 3.75f, -8}, {-3.18f, 4.05f, 160}, post, 5);
    for (float z = -2; z < 158; z += 10) { s.cyl({-6.2f, 0, z}, {-6.2f, 3.75f, z}, .11f, .09f, post, 10); s.cyl({-6.2f, 0, z}, {-6.2f, .35f, z}, .2f, .16f, con, 10); s.box({-9.7f, 3.40f, z - .05f}, {-3.3f, 3.55f, z + .05f}, post, 2); s.box({-6.0f, 3.52f, z + 4.4f}, {-5.8f, 3.58f, z + 5.6f}, roof, 1); s.cyl({-5.9f, 3.5f, z + 4.45f}, {-5.9f, 3.5f, z + 5.55f}, .024f, .024f, mt(L_PLAIN, {1, .96f, .86f}, .2f, 1, .75f), 8); }
    for (float z = 6; z < 150; z += 16) { if (z > 38 && z < 58) continue; for (int k = 0; k < 4; k++) s.box({-9.5f + k * .13f, .44f, z}, {-9.41f + k * .13f, .47f, z + 1.7f}, wood, 1); for (int k = 0; k < 3; k++) s.box({-9.62f, .62f + k * .14f, z}, {-9.59f, .72f + k * .14f, z + 1.7f}, wood, 1); for (float e : {.1f, 1.5f}) s.box({-9.6f, 0, z + e}, {-9.0f, .44f, z + e + .06f}, post, 1); }
    s.box({-7.4f, 0, 60.f}, {-5.2f, 2.1f, 62.6f}, wood, .8f); s.box({-7.6f, 2.1f, 59.6f}, {-5.0f, 2.2f, 63.f}, roof, 1); s.box({-7.42f, 1.f, 60.4f}, {-7.40f, 1.7f, 62.2f}, mt(L_PLAIN, {1, .85f, .6f}, .3f, 1, .36f), 1);
    Rng r; r.s = 31; for (int i = 0; i < 14; i++) { float z = r.range(2, 150), x = r.range(-8.6f, -7.f); if (z > 36 && z < 66) continue; Vec3 h{r.range(.3f, .5f), r.range(.3f, .6f), r.range(.3f, .5f)}; s.rbox({x, 0, z}, {x + h.x * 1.6f, h.y, z + h.z * 1.6f}, .05f, mt(i % 2 ? L_JUTE : L_CURTAIN, {.7f, .65f, .6f}, .1f, 1.3f)); }
    s.bakeAO(1.1f); s.occ.clear();
}

int Game::keyLamp() {       // which ceiling lamp throws the shadows while the torch is off
    int c = Train::coachAt(P.pos.z); auto& l = T.model[Train::typeOf(c)].lamps; int b = -1; float bd = 1e9f; for (int i = 0; i < int(l.size()); i++) { float lv = T.lampLevel(c, i, time); if (std::fabs(lv) < .3f) continue; float d = std::fabs(l[i].z + cz(c) - P.pos.z) - (i == lampKey ? 1.f : 0); if (d < bd) { bd = d; b = i; } } if (b >= 0) lampKey = b; return b < 0 ? -1 : c * 8 + b;
}

static Vec3 lampColor(int c, float lv) { if (lv < 0) return Vec3{1.5f, .10f, .05f} * -lv * 1.5f; Vec3 w = c == C_B1 ? Vec3{1.45f, 1.18f, .82f} : c == C_ENGINE ? Vec3{1.2f, 1.1f, .8f} : Vec3{1.22f, 1.30f, 1.02f}; return w * (lv * 1.75f); }

void Game::coachLights(int c, std::vector<Light>& o, int skip) {
    o.clear(); auto lamps = [&](int k, int from, int to) { if (k < 0 || k >= COACHES) return; auto& l = T.model[Train::typeOf(k)].lamps; for (int i = from; i <= to && i < int(l.size()); i++) { if (k * 8 + i == skip) continue; float lv = T.lampLevel(k, i, time); if (std::fabs(lv) < .02f) continue; o.push_back({l[i] + Vec3{0, -.08f, cz(k)}, 6.8f, lampColor(k, lv)}); } };
    lamps(c, 0, 3); if (c > 0 && T.door[c - 1].open > .4f) lamps(c - 1, 3, 3); if (c < COACHES - 1 && T.door[c].open > .4f) lamps(c + 1, 0, 0);
    // platform lamps sweep through the windows as they go by
    float off = stationAt - dist; if (std::fabs(off) < 260) { float z0 = cz(c) + 10, k = std::floor((z0 - off + 2 - 5) / 10 + .5f); for (int j = -1; j <= 1 && o.size() < 8; j++) { float z = (k + j) * 10 - 2 + 5 + off; if (z - off > -8 && z - off < 158) o.push_back({{-5.9f, 3.4f, z}, 13.f, Vec3{1.5f, 1.35f, 1.05f} * (std::fabs(speed) > 1 ? 1.3f : 2.2f)}); } }
    if (c == C_GUARD && T.lamp[c] == LAMP_RED && o.size() < 8 && !fCase) o.push_back({{-1.25f, .9f, cz(c) + 10.85f}, 2.4f, {.15f, .5f, .7f}});
}

void Game::drawActor(int i, const Vec3& eye, bool shadow) {
    Actor& a = actors[i]; const CharModel& m = models[a.model]; if (m.v.empty()) return; Pose p, q; float t = time + a.seed * 20; bool still = a.anim == A_DEAD; makePose(a.anim, a.anim == A_DEAD || a.anim == A_STAGGER ? a.phase : a.phase, t, a.seed, p);
    if (a.mix < 1) { makePose(a.last, a.last == A_DEAD ? 1.f : a.phase, t, a.seed, q); float k = a.mix * a.mix * (3 - 2 * a.mix); if (!still || a.mix < .4f) { mixPose(q, p, still ? a.mix * 2.5f : k); p = q; } }
    if (a.wind > 0 && a.anim == A_ZREACH) p.shift.z += .16f * (1 - a.wind / .42f);
    sk.solve(m, p, rotY(a.yaw, a.pos)); float d = length(a.pos - eye); int l = d < 4.2f ? 0 : d < 10 ? 1 : 2; if (shadow) l = std::min(2, l + 1); if (!shadow && R.quality() == 0) l = std::min(2, l + 1);
    float ey = a.zombie && a.mind != Z_DEAD && P.torch ? 1.f : a.zombie && a.mind != Z_DEAD ? .22f : 0; Vec3 tint{1, 1, 1}; if (a.role == R_GHOST) tint = {.05f, .05f, .06f}; R.drawSkin(m.mesh, m.first[l], m.count[l], m.tex, sk.rows, tint, a.flash, ey);
    if (a.sitPhone && !shadow && a.mind == H_SIT) R.draw(T.propPhone, sk.grip(false) * fromQuat(axisAngle({0, 0, 1}, PI)) * translate({0, .03f, 0}));
}

void Game::drawArms(const Frame& f) {
    if (P.hide >= 0 || P.seat >= 0 || !shots.empty() || state_ == ST_DEAD || state_ == ST_MENU || state_ == ST_END) return; bool wep = P.weapon != W_NONE, tor = P.torch; if (!wep && !tor && P.shove > .5f && !fCase) return;
    Pose p; float t = time, bobx = std::sin(P.bob) * .012f, boby = std::fabs(std::cos(P.bob)) * .012f, br = std::sin(t * 1.5f) * .6f, sw = P.swing, k = 0; auto cv = [](float x) { return x * x * (3 - 2 * x); };
    float dur = P.weapon == W_EXT ? .6f : P.weapon == W_KNIFE ? .30f : .46f; if (sw < dur && P.weapon != W_GUN) k = sw / dur; float raise = k > 0 ? (k < .30f ? cv(k / .30f) : 0) : 0, hit = k >= .30f ? (k < .55f ? cv((k - .30f) / .25f) : 1 - cv((k - .55f) / .45f)) : 0; float rec = P.weapon == W_GUN && sw < .3f ? (1 - sw / .3f) : 0;
    // right hand, resting low and forward
    float ux = -46 + br, uz = -4, uy = 0, el = -58; if (P.weapon == W_GUN) { ux = -66 - rec * 10; el = -24 - rec * 14; uy = -14; } if (P.weapon == W_EXT) { ux = -40; el = -64; }
    if (P.weapon == W_KNIFE) { ux -= 14 * raise + 34 * hit; el += 40 * hit - 24 * raise; } else { ux -= 62 * raise + 26 * hit; el += -34 * raise + 42 * hit; uy += 16 * raise - 30 * hit; }
    p.q[B_UPARM_R] = euler(ux, uy, uz); p.q[B_LOARM_R] = euler(el, -8, 0); p.q[B_HAND_R] = euler(P.weapon == W_GUN ? 0 : 14 - 30 * hit, 0, 0); p.q[B_FINGA_R] = euler(0, 0, 62); p.q[B_FINGB_R] = euler(0, 0, 74);
    float sv = P.shove < .4f ? std::sin(P.shove / .4f * PI) : 0; if (!wep) { p.q[B_UPARM_R] = euler(-54 - 30 * sv, 0, -4); p.q[B_LOARM_R] = euler(-70 + 58 * sv, 0, 0); p.q[B_HAND_R] = euler(-50 * sv, 0, 0); p.q[B_FINGA_R] = p.q[B_FINGB_R] = euler(0, 0, 8); if (sv <= 0) p.q[B_UPARM_R] = euler(30, 0, -4); }
    p.q[B_UPARM_L] = tor ? euler(-52 - br, 6, 2) : euler(30, 0, 4); p.q[B_LOARM_L] = euler(-52, 12, 0); p.q[B_FINGA_L] = euler(0, 0, -58); p.q[B_FINGB_L] = euler(0, 0, -64); if (P.weapon == W_EXT && !tor) { p.q[B_UPARM_L] = euler(ux + 4, 12, 0); p.q[B_LOARM_L] = euler(el - 6, 34, 0); } if (sv > 0 && !tor) { p.q[B_UPARM_L] = euler(-84, 0, 4); p.q[B_LOARM_L] = euler(-12, 0, 0); p.q[B_HAND_L] = euler(-50, 0, 0); p.q[B_FINGA_L] = p.q[B_FINGB_L] = euler(0, 0, -8); }
    const CharModel& m = models[M_ARMS]; if (m.v.empty()) return; Vec3 l = normalize(f.look); float yaw = std::atan2(l.x, l.z), pit = std::asin(clampf(l.y, -1, 1)); Mat4 cam = fromQuat(axisAngle({0, 1, 0}, yaw) * axisAngle({1, 0, 0}, -pit), f.eye);
    Mat4 root = cam * translate({bobx, -.115f - boby, .02f + sv * .06f}) * translate(-m.head[B_HEAD] + Vec3{0, .06f, 0}); sk.solve(m, p, root); R.drawSkin(m.mesh, m.first[0], m.count[0], m.tex, sk.rows, {1, 1, 1}, 0, 0);
    if (wep) { const Mesh* pr[] = {&T.propRod, &T.propExt, &T.propKnife, &T.propGun}; Mat4 g = sk.grip(false); if (P.weapon == W_GUN) g = g * fromQuat(axisAngle({1, 0, 0}, -PI / 2)) * translate({0, .02f, .01f}) * fromQuat(axisAngle({1, 0, 0}, PI / 2)); if (P.weapon == W_EXT) g = g * fromQuat(axisAngle({1, 0, 0}, -.5f)) * translate({0, -.02f, 0}); R.draw(*pr[P.weapon], g); }
    if (tor) R.draw(T.propPhone, sk.grip(true) * translate({0, .035f, 0}) * rotY(PI));
}

void Game::sprites() {
    for (auto& s : stains) if (std::fabs(s.p.z - P.pos.z) < 26) { Vec3 n = normalize(cross(s.r, s.u)); (void)n; R.sprite(s.p, s.r * s.grow, s.u * s.grow, decalUv(s.d), {1, 1, 1}, 1, .85f); }
}

void Game::drawOutside(const Frame& f, bool outside) {
    std::vector<Light> l; coachLights(Train::coachAt(f.eye.z), l, -1); if (!outside && f.eye.x > -1.7f) { std::vector<Light> k; for (auto& x : l) if (x.p.x < -3) k.push_back(x); l = k; } float off = stationAt - dist; if (std::fabs(off) < 260) { l.clear(); float z0 = f.eye.z - off, k = std::floor((z0 + 2 - 5) / 10 + .5f); for (int j = -3; j <= 4; j++) { float z = (k + j) * 10 + 3; if (z > -8 && z < 158) l.push_back({{-5.9f, 3.35f, z + off}, 14.f, Vec3{1.5f, 1.35f, 1.05f} * 2.1f}); } }
    if (outside && std::fabs(off) >= 260) { float hz = cz(C_ENGINE) + 24; l.push_back({{0, 1.5f, hz}, 26, {5, 4.6f, 3.6f}}); } R.lights(l.data(), std::min(8, int(l.size())));
    double d = dist; float o = -float(std::fmod(d, TRACK_LEN)); for (int i = -3; i < 6; i++) { float z = o + i * TRACK_LEN + std::floor(f.eye.z / TRACK_LEN) * TRACK_LEN; R.draw(trackMesh, translate({0, 0, z})); }
    if (std::fabs(off) < 330) { R.draw(stationMesh, translate({0, 0, off})); int name = station2 ? D_ASHAPUR : D_RANIPUR; for (float z : {30.f, 84.f, 132.f}) { R.sprite({-9.77f, 2.35f, z + off}, {0, 0, 1.5f}, {0, .466f, 0}, decalUv(name), {1, 1, 1}, 1); } R.sprite({-9.6f, 2.2f, 53.f + off}, {0, 0, .8f}, {0, .2f, 0}, decalUv(D_TICKETS), {1, 1, 1}, 1); }
    if (ghost) for (int i = 0; i < 9; i++) { float z = ghostZ + i * COACH_PITCH; if (std::fabs(z - f.eye.z) < 120) R.draw(T.model[T_SLEEPER].mesh, translate({4.6f, 0, z})); }
    // trees and far lights, placed by a hash of their world cell so they never pop
    int cell = int(std::floor((d + f.eye.z - 60) / 9)); const float* tr = decalUv(D_TREE); const float* bl = decalUv(D_BLOB); static std::vector<std::pair<float, int>> order; order.clear(); for (int i = 0; i < 30; i++) for (int s = 0; s < 3; s++) { int k = (cell + i) * 3 + s; float h = hash1(float(k % 9973)), z = float((cell + i) * 9.0 - d) + h * 9; float x = s == 0 ? -(10 + 40 * hash1(k * 1.7f)) : s == 1 ? 13 + 40 * hash1(k * 2.3f) : (h > .5f ? -1 : 1) * (60 + 70 * hash1(k * 3.1f)); if (h > .62f && s != 2) continue; if (std::fabs(off) < 330 && x < 0 && x > -14.f && z - off > -20 && z - off < 170) continue; order.push_back({-((x - f.eye.x) * (x - f.eye.x) + (z - f.eye.z) * (z - f.eye.z)), k}); }
    std::sort(order.begin(), order.end()); for (auto& q : order) { int k = q.second, s = ((k % 3) + 3) % 3; float h = hash1(float(k % 9973)); int ci = (k - s) / 3; float z = float(ci * 9.0 - d) + h * 9; float x = s == 0 ? -(10 + 40 * hash1(k * 1.7f)) : s == 1 ? 13 + 40 * hash1(k * 2.3f) : (h > .5f ? -1 : 1) * (60 + 70 * hash1(k * 3.1f)); Vec3 r = normalize(cross({0, 1, 0}, {x - f.eye.x, 0, z - f.eye.z}));
        if (s == 2) { if (h > .35f && h < .65f) continue; Vec3 c = hash1(k * 5.f) > .3f ? Vec3{1, .72f, .35f} : Vec3{.7f, .85f, 1}; float tw = .55f; R.sprite({x, 1.2f + 2 * hash1(k * 7.f), z}, r * tw, {0, tw, 0}, bl, c, .9f, 0, .5f); } else { float H = 4 + 5 * hash1(k * 4.4f); R.sprite({x, -1.9f + H, z}, r * H, {0, H, 0}, tr, {.8f, .9f, .75f}, 1, .05f); } }
    R.flushSprites();
}

void Game::drawWorldAll(Frame& f, Vec3 eye, bool outside) {
    int pc = Train::coachAt(eye.z), c0 = std::max(0, pc - 2), c1 = std::min(COACHES - 1, pc + 2); bool plat = eye.x < -1.75f; if (outside || plat) { c0 = std::max(0, pc - 4); c1 = std::min(COACHES - 1, pc + 4); }
    auto hidden = [&](int c) { if (outside || plat) return false; if (c < pc - 1) return T.door[pc - 1].open < .1f || T.door[c].open < .1f; if (c > pc + 1) return T.door[pc].open < .1f || T.door[c - 1].open < .1f; return false; };
    int kl = f.spot.on && !P.torch ? keyLamp() : -1; R.beginShadow(f, time);
    if (f.spot.on) { int sc = Train::coachAt(f.spot.p.z); for (int c = std::max(0, sc - 1); c <= std::min(COACHES - 1, sc + 1); c++) { float z = f.spot.p.z; if (z > cz(c) - 14 && z < cz(c) + 34) T.drawCoach(R, c, time, true, false); } for (int i = 0; i < int(actors.size()); i++) if (!actors[i].gone && length(actors[i].pos - f.spot.p) < 11) drawActor(i, eye, true); }
    R.beginMain(f, time); std::vector<Light> l; Vec3 look = normalize(f.look);
    for (int c = c0; c <= c1; c++) {
        if (hidden(c)) continue; if (dot(Vec3{0, 0, cz(c) + 10} - eye, look) < -14) continue; coachLights(c, l, kl); R.lights(l.data(), std::min(8, int(l.size()))); T.drawCoach(R, c, time, false, false);
        for (int i = 0; i < int(actors.size()); i++) { Actor& a = actors[i]; if (a.gone || Train::coachAt(a.pos.z) != c) continue; Vec3 v = a.pos + Vec3{0, .9f, 0} - eye; if (dot(v, look) < -1.2f || (length(v) > 34 && !outside)) continue; drawActor(i, eye, false); }
        for (auto& it : T.items) if (it.on && it.coach == c) { Mat4 at = translate(it.p); switch (it.kind) { case K_WEAPON: if (it.arg == 0) R.draw(T.propRod, at * fromQuat(axisAngle({1, 0, 0}, .18f))); else if (it.arg == 1) R.draw(T.propExt, at); else R.draw(T.propKnife, at * fromQuat(axisAngle({0, 0, 1}, PI / 2))); break; case K_BELL: R.draw(T.propBell, translate(it.p + Vec3{0, -.025f, 0})); break; case K_DUCK: R.draw(T.propDuck, translate(it.p + Vec3{0, -.035f, 0}) * rotY(-1.2f)); break; case K_LOOT: R.draw(it.arg ? T.propHandset : T.propBottle, at * rotY(it.p.z)); break; case K_CASE: R.draw(T.propCase, translate(it.p + Vec3{0, -.035f, 0}) * rotY(PI / 2)); break; case K_KEY: R.draw(T.propKey, translate(it.p + Vec3{0, -.018f, 0})); break; case K_REVOLVER: R.draw(T.propGun, translate(it.p + Vec3{0, 0, 0}) * fromQuat(axisAngle({0, 0, 1}, PI / 2))); break; default: break; } }
        for (auto& lu : lures) if (Train::coachAt(lu.p.z) == c) R.draw(T.propHandset, translate(lu.p) * rotY(lu.t));
        T.drawDecals(R, c); if (c == pc) sprites(); const float* bl = decalUv(D_BLOB); if (P.torch || kl < 0) for (auto& a : actors) if (!a.gone && Train::coachAt(a.pos.z) == c && a.mind != H_SIT) R.sprite(a.pos + Vec3{0, .010f, 0}, {.36f, 0, 0}, {0, 0, -.36f}, bl, {0, 0, 0}, .55f);
        R.flushSprites(); if (c == pc) drawArms(f);
    }
    drawOutside(f, outside); coachLights(pc, l, kl); R.lights(l.data(), std::min(8, int(l.size()))); for (int c = c0; c <= c1; c++) if (!hidden(c) && std::abs(c - pc) < (outside ? 5 : 2)) T.drawGlass(R, c);
    Vec3 r = normalize(cross(look, {0, 1, 0})), u = cross(r, look); for (auto& p : parts) { float k = p.life / p.max; R.sprite(p.p, r * p.size * (1.4f - .4f * k), u * p.size * (1.4f - .4f * k), decalUv(p.decal), p.col, sat(k * 1.6f) * (p.decal == D_BLOB ? .9f : 1), .1f, p.glow); } R.flushSprites();
}

void Game::render() {
    Frame f; f.eye = P.pos + Vec3{0, P.eye, 0}; f.look = {std::sin(P.yaw) * std::cos(P.pitch), std::sin(P.pitch), std::cos(P.yaw) * std::cos(P.pitch)}; bool outside = false; float t = time; f.fov = W < H ? 78 : 64;
    if (speed > 1 && set.bob) { float k = speed / 22; f.eye += Vec3{std::sin(t * 1.9f) * .006f + std::sin(t * 7.3f) * .0016f, std::sin(t * 11.1f) * .0022f + std::sin(t * 5.3f) * .0025f, 0} * k; f.roll = std::sin(t * 1.9f + .6f) * .0055f * k; }
    if (set.bob && P.seat < 0 && P.hide < 0 && state_ == ST_PLAY) { f.eye.y += -std::fabs(std::sin(P.bob)) * .032f; Vec3 rt{-std::cos(P.yaw), 0, std::sin(P.yaw)}; f.eye += rt * (std::sin(P.bob) * .014f); }
    if (P.shake > 0) { float s = P.shake * P.shake * .03f; f.look += Vec3{std::sin(t * 71) * s, std::sin(t * 83 + 1) * s, std::sin(t * 67 + 2) * s}; }
    if (state_ == ST_MENU) { f.eye = {.70f + std::sin(t * .21f) * .03f, 1.42f + std::sin(t * 3.f) * .003f, cz(C_S4) + 16.6f}; f.look = {-.10f + std::sin(t * .13f) * .03f, -.05f, -1}; f.fov = 50; }
    if (!shots.empty()) { const Shot& s = shots[0]; float k = sat(shotT / s.dur); k = k * k * (3 - 2 * k) * .6f + k * .4f; f.eye = lerp(s.p0, s.p1, k) + Vec3{std::sin(t * 1.3f) * .008f, std::sin(t * 1.7f) * .008f, 0}; f.look = lerp(s.l0, s.l1, k) - f.eye; f.fov = s.fov; outside = s.outside; f.blur = .003f; f.roll *= .4f; }
    if (state_ == ST_DEAD) { f.roll = smooth(0, 1.2f, P.dead) * .9f; f.desat = smooth(0, 2, P.dead) * .5f; }
    f.letterbox = letter; f.hurt = std::max(P.hurt * .8f, state_ == ST_PLAY ? sat((40 - P.hp) / 60) : 0); f.fade = fade * (state_ == ST_PAUSE ? .35f : 1); f.aberration = P.grab >= 0 ? .02f : 0; if (phoneOpen) f.blur = .004f; if (state_ == ST_END) f.fade = 0;
    bool plat = f.eye.x < -1.75f; if (outside || plat) { f.ambUp = {.030f, .036f, .055f}; f.ambDn = {.012f, .012f, .014f}; f.fog = {.0055f, .007f, .012f}; f.fogK = .011f; } else { int c = Train::coachAt(f.eye.z); float on = 0; for (int i = 0; i < 4; i++) on += std::max(0.f, T.lampLevel(c, i, t)) * .25f; f.ambUp = lerp(Vec3{.010f, .012f, .018f}, Vec3{.105f, .108f, .092f}, on); f.ambDn = lerp(Vec3{.005f, .005f, .007f}, Vec3{.075f, .068f, .054f}, on); if (T.lamp[c] == LAMP_RED) { f.ambUp = {.045f, .010f, .009f}; f.ambDn = {.028f, .006f, .005f}; } f.fogK = .018f; }
    f.exposure = 1.05f; Vec3 d = normalize(f.look);
    if (P.torch && state_ == ST_PLAY && shots.empty()) { Vec3 r = normalize(cross(d, {0, 1, 0})); f.spot.on = true; f.spot.p = f.eye - r * .16f - Vec3{0, .16f, 0} + d * .12f; f.spot.d = normalize(d + Vec3{std::sin(t * 1.4f) * .012f, std::sin(t * 1.9f) * .012f - .02f, 0}); f.spot.cosOuter = .80f; f.spot.r = 17; f.spot.falloff = .10f; float low = P.battery < 12 ? (hash1(std::floor(t * 14)) > .35f ? 1.f : .25f) : 1.f; f.spot.c = Vec3{2.7f, 2.65f, 2.45f} * low; }
    else { P.torch = P.torch && state_ != ST_MENU; bool pt = P.torch; P.torch = false; Vec3 keep = P.pos; P.pos.z = f.eye.z; int k = outside ? -1 : keyLamp(); P.pos = keep; if (k >= 0) { int c = k / 8, i = k % 8; f.spot.on = true; f.spot.p = T.model[Train::typeOf(c)].lamps[i] + Vec3{0, -.05f, cz(c)}; f.spot.d = {0, -1, 0}; f.spot.cosOuter = .36f; f.spot.r = 6.8f; f.spot.falloff = 1.05f; f.spot.c = lampColor(c, T.lampLevel(c, i, t)); } drawWorldAll(f, f.eye, outside); P.torch = pt; R.endMain(f, t); hud(); R.uiFlush(); return; }
    drawWorldAll(f, f.eye, outside); R.endMain(f, t); hud(); R.uiFlush();
}

// ---- hud ----
void Game::bar(float x, float y, float w, float h, float v, uint32_t c) { R.uiRect(x, y, w, h, 0x00000088, h * .5f); if (v > .01f) R.uiRect(x, y, std::max(h, w * sat(v)), h, c, h * .5f); }

bool Game::button(float x, float y, float w, float h, const char* s, bool pri, float size) {
    bool over = false; for (auto& p : ptr) if (p.id >= 0 && p.x >= x && p.x <= x + w && p.y >= y && p.y <= y + h) over = true; float z = size > 0 ? size : h * .52f; if (pri) R.uiRect(x, y, w, h, over ? 0xf0bd48ff : AMBER, 3 * ui); else R.uiRect(x, y, w, h, over ? 0x3a3936e0 : 0x1a1a1acc, 3 * ui); if (!pri) R.uiRect(x, y, w, h, 0xe9e3d433, 3 * ui, 1.2f * ui); R.uiText(x + w * .5f, y + (h - z) * .5f, z, s, pri ? 0x15130fff : INK, 1, 1); bool hit = tapped && tapX >= x && tapX <= x + w && tapY >= y && tapY <= y + h; if (hit) { tapped = false; audio::play(S_CLICK, .6f); } return hit;
}

void Game::icon(int k, float x, float y, float s, uint32_t c) {     // drawn from strokes, s = half size
    float w = std::max(1.6f, s * .15f); auto L = [&](float a, float b, float d, float e) { R.uiLine(x + a * s, y + b * s, x + d * s, y + e * s, w, c); };
    switch (k) {
    case 0: L(-.5f, .1f, -.5f, -.45f); L(-.18f, 0, -.18f, -.7f); L(.14f, 0, .14f, -.7f); L(.46f, .05f, .46f, -.5f); L(-.5f, .1f, -.35f, .65f); L(-.35f, .65f, .35f, .65f); L(.35f, .65f, .46f, 0); L(-.5f, .15f, -.8f, -.1f); break;             // hand
    case 1: L(-.6f, .7f, .45f, -.5f); L(.45f, -.5f, .75f, -.42f); L(.45f, -.5f, .38f, -.8f); L(-.72f, .5f, -.4f, .82f); break;    // bar
    case 2: L(-.7f, 0, .4f, 0); L(.1f, -.35f, .45f, 0); L(.1f, .35f, .45f, 0); L(.75f, -.6f, .75f, .6f); break;                  // shove
    case 3: R.uiCircle(x - .1f * s, y - .55f * s, .2f * s, c); L(-.1f, -.25f, -.3f, .2f); L(-.3f, .2f, .3f, .15f); L(.3f, .15f, .1f, .7f); L(-.1f, -.15f, .4f, -.1f); break;   // crouch
    case 4: R.uiCircle(x + .2f * s, y - .65f * s, .18f * s, c); L(.1f, -.4f, -.12f, .1f); L(-.12f, .1f, .3f, .35f); L(.3f, .35f, .15f, .8f); L(-.12f, .1f, -.4f, .4f); L(-.4f, .4f, -.75f, .4f); L(.05f, -.25f, .5f, -.05f); L(.05f, -.3f, -.4f, -.15f); break;  // run
    case 5: R.uiRect(x - .4f * s, y - .75f * s, .8f * s, 1.5f * s, c, .14f * s, w); L(-.12f, .55f, .12f, .55f); break;           // phone
    case 6: L(-.75f, .5f, -.05f, -.05f); L(-.2f, -.3f, .2f, .12f); L(.25f, -.35f, .5f, -.6f); L(.38f, -.12f, .78f, -.2f); L(.1f, -.55f, .16f, -.85f); break;      // torch
    case 7: L(-.6f, -.25f, .5f, -.25f); L(.2f, -.5f, .5f, -.25f); L(.6f, .25f, -.5f, .25f); L(-.2f, .5f, -.5f, .25f); break;       // swap
    case 8: L(-.25f, -.5f, -.25f, .5f); L(.25f, -.5f, .25f, .5f); break;
    case 9: R.uiRect(x - .26f * s, y - .35f * s, .52f * s, 1.1f * s, c, .12f * s, w); L(-.1f, -.6f, .1f, -.6f); L(0, -.6f, 0, -.35f); break;      // water
    default: R.uiRect(x - .3f * s, y - .5f * s, .6f * s, 1.15f * s, c, .1f * s, w); L(.2f, -.5f, .2f, -.85f); L(-.1f, 0, .1f, 0); L(-.1f, .3f, .1f, .3f); break;    // handset
    }
}

void Game::touchControls() {
    tbtn.clear(); if (!touch || state_ != ST_PLAY || !shots.empty() || phoneOpen || choiceOn) return; float u = ui; bool sit = P.seat >= 0, hid = P.hide >= 0; auto B = [&](int k, float x, float y, float r, bool on, uint32_t c = INK, bool lit = false) { tbtn.push_back({x, y, r, k, on}); if (!on) return; R.uiCircle(x, y, r, lit ? 0xe0a92e55 : 0x10101070); R.uiCircle(x, y, r, lit ? AMBER : 0xe9e3d455, 1.5f * u); icon(k, x, y, r * .55f, c); };
    float r = 78 * u, bx = 150 * u, by = H - 150 * u; bool act = axisX || axisY; if (act) { bx = joyX; by = joyY; } if (!hid) { R.uiCircle(bx, by, r, 0x10101050); R.uiCircle(bx, by, r, 0xe9e3d440, 1.5f * u); R.uiCircle(bx + axisX * r * .72f, by - axisY * r * .72f, 30 * u, runHeld ? 0xe0a92eaa : 0xe9e3d488); }
    bool canUse = curUse >= 0 || hid || (sit && act_ != 0); float X = float(W), Y = float(H); B(0, X - 210 * u, Y - 96 * u, 46 * u, canUse, AMBER, true); B(1, X - 92 * u, Y - 168 * u, 52 * u, act_ >= 2 && !hid && !sit); B(2, X - 86 * u, Y - 62 * u, 36 * u, act_ >= 2 && !hid && !sit); B(3, X - 306 * u, Y - 62 * u, 32 * u, !sit && !hid, INK, P.crouch); B(4, X - 206 * u, Y - 206 * u, 32 * u, !sit && !hid, INK, runHeld);
    B(5, X - 52 * u, 170 * u, 28 * u, true, unread ? AMBER : INK, unread); B(6, X - 52 * u, 238 * u, 28 * u, true, INK, P.torch); int nw = 0; for (bool h : P.has) nw += h; B(7, X - 52 * u, 306 * u, 28 * u, nw > 0); B(8, X - 40 * u, 40 * u, 24 * u, true); B(9, X - 122 * u, 238 * u, 26 * u, P.water > 0 && P.hp < 100); B(10, X - 122 * u, 306 * u, 26 * u, P.handsets > 0);
}

void Game::marker3d() {
    if (!markerOn || !shots.empty()) return; Vec3 p = R.project(marker); float d = length(marker - P.pos - Vec3{0, P.eye, 0}), u = ui, m = 46 * u; if (d < 1.3f) return; float x = p.x, y = p.y; bool off = p.z < 0 || x < m || x > W - m || y < m * 2 || y > H - m * 2;
    if (off) { Vec3 v = marker - P.pos; float a = wrapAngle(std::atan2(v.x, v.z) - P.yaw); x = a > 0 ? m : W - m; if (std::fabs(a) < .5f) x = clampf(p.x, m, W - m); y = H * .45f; }
    float s = 6 * u; R.uiLine(x - s, y, x, y - s, 2 * u, AMBER); R.uiLine(x, y - s, x + s, y, 2 * u, AMBER); R.uiLine(x + s, y, x, y + s, 2 * u, AMBER); R.uiLine(x, y + s, x - s, y, 2 * u, AMBER); char b[16]; snprintf(b, sizeof b, "%dm", int(d + .5f)); R.uiText(x, y + 9 * u, 17 * u, b, alpha(AMBER, .85f), 1);
}

void Game::phoneUi() {
    float u = ui, h = std::min(H * .86f, 560 * u), w = h * .52f, x = W * .5f - w * .5f, y = (H - h) * .5f, p = 16 * u; R.uiRect(0, 0, W, H, 0x00000066); R.uiRect(x - 9 * u, y - 9 * u, w + 18 * u, h + 18 * u, 0x0a0a0bff, 26 * u); R.uiRect(x, y, w, h, 0x16191dff, 18 * u); int mins = 1324 + int(act_ * 24 + act_t / 60); char b[64]; if (act_ == 0) mins = 1324; snprintf(b, sizeof b, "%02d:%02d", (mins / 60) % 24, mins % 60); R.uiText(x + p, y + 10 * u, 20 * u, b, INK); snprintf(b, sizeof b, "%s   %d%%", act_ >= 2 && act_ != 3 ? "no signal" : "1 bar", int(P.battery)); R.uiText(x + w - p, y + 10 * u, 20 * u, b, P.battery < 15 ? BLOOD : DIM, 2);
    float cy = y + 42 * u, bh = 44 * u; snprintf(b, sizeof b, "Torch: %s", P.torch ? "on" : "off"); if (button(x + p, cy, w - 2 * p, bh, b, P.torch, 22 * u)) tbtnPress(6); cy += bh + 8 * u; snprintf(b, sizeof b, "Ringer: %s", P.silent ? "silent" : "loud"); if (button(x + p, cy, w - 2 * p, bh, b, P.silent, 22 * u)) P.silent = !P.silent; cy += bh + 14 * u;
    R.uiText(x + p, cy, 18 * u, "Messages", DIM); cy += 26 * u; int n = int(msgs.size()); for (int i = n - 1; i >= 0 && cy < y + h - 100 * u; i--) { std::string s = msgs[i], ln; float yy = cy + 7 * u; std::vector<std::string> out; std::string word; for (size_t k = 0; k <= s.size(); k++) { if (k == s.size() || s[k] == ' ') { std::string t = ln.empty() ? word : ln + " " + word; if (R.textWidth(19 * u, t.c_str()) > w - 2 * p - 20 * u && !ln.empty()) { out.push_back(ln); ln = word; } else ln = t; word.clear(); } else word += s[k]; } out.push_back(ln); float bhh = 14 * u + out.size() * 22 * u; R.uiRect(x + p, cy, w - 2 * p, bhh, 0x23282eff, 8 * u); for (auto& t : out) { R.uiText(x + p + 10 * u, yy, 19 * u, t.c_str(), INK); yy += 22 * u; } cy += bhh + 8 * u; } if (!n) R.uiText(x + p, cy, 19 * u, "Nothing new", DIM);
    if (button(x + p, y + h - 58 * u, w - 2 * p, 42 * u, "Put away", false, 21 * u)) phoneOpen = false;
}

void Game::menu() {
    float u = ui, x = 64 * u; if (settingsOpen) {
        R.uiRect(0, 0, W, H, 0x0a0a0bd0); R.uiText(x, 56 * u, 44 * u, "Settings", INK, 0, 1); float y = 140 * u; char b[48]; auto row = [&](const char* n, const char* v, int& d) { R.uiText(x, y + 10 * u, 26 * u, n, INK); d = 0; if (button(x + 330 * u, y, 52 * u, 46 * u, "-", false, 30 * u)) d = -1; R.uiText(x + 460 * u, y + 10 * u, 26 * u, v, AMBER, 1); if (button(x + 540 * u, y, 52 * u, 46 * u, "+", false, 30 * u)) d = 1; y += 66 * u; }; int d;
        snprintf(b, sizeof b, "%.1f", set.look); row("Look speed", b, d); set.look = clampf(set.look + d * .1f, .2f, 3); snprintf(b, sizeof b, "%d%%", int(set.volume * 100 + .5f)); row("Volume", b, d); set.volume = clampf(set.volume + d * .1f, 0, 1); const char* q[] = {"Low", "Medium", "High"}; row("Picture", q[set.quality], d); if (d) { int n = set.quality + d; n = n < 0 ? 0 : n > 2 ? 2 : n; if (n != set.quality) { set.quality = n; R.setQuality(n); } } row("Invert look", set.invert ? "On" : "Off", d); if (d) set.invert = d > 0; row("Camera sway", set.bob ? "On" : "Off", d); if (d) set.bob = d > 0;
        if (button(x, y + 14 * u, 200 * u, 52 * u, "Done", true, 26 * u)) { settingsOpen = false; save(); } R.uiText(x + 230 * u, y + 28 * u, 18 * u, "Picture detail for textures applies the next time the game starts.", DIM); return; }
    if (state_ == ST_PAUSE) { R.uiText(x, 110 * u, 52 * u, "Paused", INK, 0, 1); float y = 210 * u; if (button(x, y, 260 * u, 56 * u, "Resume", true, 28 * u)) { state_ = ST_PLAY; } if (button(x, y + 70 * u, 260 * u, 56 * u, "Restart from checkpoint", false, 24 * u)) { if (act_ == 0) newGame(); else { state_ = ST_DEAD; startAct(act_); } } if (button(x, y + 140 * u, 260 * u, 56 * u, "Settings", false, 26 * u)) settingsOpen = true; if (button(x, y + 210 * u, 260 * u, 56 * u, "Leave to title", false, 26 * u)) { state_ = ST_MENU; startAct(-1); } return; }
    // title
    R.uiText(x, H * .15f, 92 * u, "TRAIN", INK, 0, 1); R.uiText(x, H * .15f + 78 * u, 92 * u, "APPOLOCAUSE", INK, 0, 1); R.uiRect(x + 2 * u, H * .15f + 178 * u, 54 * u, 4 * u, AMBER); float y = H * .52f; if (saved_) { static const char* n[] = {"", "Night Mail", "Kilometre 61", "Pantry car", "Going back", "Engine", "Distant signal", "Ashapur Jn"}; if (button(x, y, 280 * u, 58 * u, "Continue", true, 30 * u)) { state_ = ST_MENU; startAct(saveAct_); return; } R.uiText(x + 296 * u, y + 18 * u, 22 * u, n[saveAct_ < 0 || saveAct_ > 7 ? 0 : saveAct_], DIM); y += 72 * u; } if (button(x, y, 280 * u, 58 * u, "New journey", !saved_, 30 * u)) { newGame(); return; } y += 72 * u; if (button(x, y, 280 * u, 58 * u, "Settings", false, 28 * u)) settingsOpen = true;
    if (!touch) { R.uiText(W - 40 * u, H - 100 * u, 19 * u, "WASD move   Shift run   C crouch   Mouse look", DIM, 2); R.uiText(W - 40 * u, H - 74 * u, 19 * u, "E use   Left click hit   Right click shove   F torch   P phone", DIM, 2); R.uiText(W - 40 * u, H - 48 * u, 19 * u, "Q or 1-4 weapon   G throw handset   H drink   Esc pause", DIM, 2); } else R.uiText(W - 40 * u, H - 48 * u, 19 * u, "Headphones help", DIM, 2);
}

void Game::hud() {
    float u = ui; tbtn.clear(); if (state_ == ST_MENU || state_ == ST_PAUSE) { menu(); return; }
    if (state_ == ST_DEAD) { float a = smooth(.6f, 1.8f, P.dead); R.uiRect(0, 0, W, H, uint32_t(a * 170)); R.uiText(W * .5f, H * .36f, 64 * u, "You did not reach Ashapur", alpha(INK, a), 1, 1); if (P.dead > 1.2f) { if (button(W * .5f - 130 * u, H * .56f, 260 * u, 58 * u, touch ? "Try again" : "Try again  [Enter]", true, 27 * u)) startAct(act_); else if (button(W * .5f - 130 * u, H * .56f + 72 * u, 260 * u, 50 * u, "Leave to title", false, 24 * u)) { state_ = ST_MENU; startAct(-1); } } return; }
    if (state_ == ST_END) {
        float a = act_t, x = W * .12f; auto ln = [&](float at, float y, float s, const char* t, uint32_t c, int f = 0) { R.uiText(x, y * u + H * .08f, s * u, t, alpha(c, smooth(at, at + 1.2f, a)), 0, f); }; const char* t1 = fCase ? "The case reached the district hospital at 02:40." : "Nobody brought the case. By sunrise three districts had closed their roads."; const char* t2 = fMeeraSafe ? "Meera slept on her grandfather's shoulder the whole way through the checkpoint." : "The old man is still on platform one. He says she will be on the next train.";
        ln(.3f, 20, 60, fCase && fMeeraSafe ? "You reached Ashapur" : fCase || fMeeraSafe ? "You got off the train" : "You survived. That is all", INK, 1); ln(1.8f, 116, 27, t1, INK); ln(3.2f, 152, 27, t2, INK); ln(4.6f, 188, 27, fCase && fMeeraSafe ? "They have a name for it now. You were on the first page of the report." : "The Night Mail was towed to the sand siding. It hums at night.", INK); char b[96]; snprintf(b, sizeof b, "Left the train alive   %d", alive); ln(6, 260, 24, b, AMBER); snprintf(b, sizeof b, "Put down   %d", kills); ln(6.3f, 292, 24, b, AMBER); snprintf(b, sizeof b, "Time   %d:%02d", int(clock) / 60, int(clock) % 60); ln(6.6f, 324, 24, b, AMBER); snprintf(b, sizeof b, "Secrets   %d of 6", secrets); ln(6.9f, 356, 24, b, AMBER); if (a > 7 && button(x, H * .08f + 420 * u, 260 * u, 56 * u, "Back to title", true, 26 * u)) startAct(-1); return; }
    // captions sit under the letterbox line, no box behind them
    if (!lines.empty()) { const Line& l = lines[0]; float a = smooth(0, .18f, lineT), s = 27 * u, y = H - (shots.empty() ? 128 : 74) * u; float tw = R.textWidth(s, l.text.c_str()); std::string s1 = l.text, s2; float mx = W * (touch ? .50f : .66f); if (tw > mx) { size_t m = l.text.size() / 2; while (m < l.text.size() && l.text[m] != ' ') m++; s1 = l.text.substr(0, m); if (m < l.text.size()) s2 = l.text.substr(m + 1); s = std::min(s, s * mx * 1.05f / std::max(R.textWidth(s, s1.c_str()), R.textWidth(s, s2.c_str()))); } auto T2 = [&](float yy, const std::string& t, uint32_t c, float z, int f) { R.uiText(W * .5f + 1.5f * u, yy + 1.5f * u, z, t.c_str(), alpha(0x000000ff, a * .9f), 1, f); R.uiText(W * .5f, yy, z, t.c_str(), alpha(c, a), 1, f); }; if (!s2.empty()) y -= 30 * u; T2(y - 25 * u, l.who, AMBER, 20 * u, 1); T2(y, s1, INK, s, 0); if (!s2.empty()) T2(y + 30 * u, s2, INK, s, 0); }
    if (cardT > 0 && shots.empty()) { float a = smooth(4.5f, 3.8f, cardT) * smooth(0, .8f, cardT); R.uiText(W * .5f, H * .30f, 58 * u, cardA.c_str(), alpha(INK, a), 1, 1); R.uiText(W * .5f, H * .30f + 60 * u, 25 * u, cardB.c_str(), alpha(AMBER, a), 1); }
    if (!shots.empty()) { if (shotT > .8f) R.uiText(W - 24 * u, 14 * u, 18 * u, touch ? "Tap to skip" : "Space to skip", DIM, 2); return; }
    marker3d(); if (phoneOpen) { phoneUi(); return; }
    // objective, set like a berth ticket stub
    if (!objective.empty()) { float w = R.textWidth(23 * u, objective.c_str()) + 34 * u; R.uiRect(18 * u, 18 * u, w, 38 * u, SHADE, 2 * u); R.uiRect(18 * u, 18 * u, 4 * u, 38 * u, AMBER); R.uiText(34 * u, 25 * u, 23 * u, objective.c_str(), INK); }
    if (act_ >= 1 && act_ < 7) { char b[64]; int km = act_ == 6 ? int(holdLeft * .06f) + 1 : std::max(4, 96 - act_ * 14 - int(act_t / 25)); if (act_ == 6) snprintf(b, sizeof b, "Ashapur %d km   %d:%02d", km, int(std::max(0.f, holdLeft)) / 60, int(std::max(0.f, holdLeft)) % 60); else snprintf(b, sizeof b, "Ashapur %d km", km); R.uiText(20 * u, 62 * u, 19 * u, b, DIM); }
    if (toastT > 0) R.uiText(W * .5f, 84 * u, 23 * u, toast.c_str(), alpha(INK, smooth(0, .5f, toastT)), 1);
    if (act_ >= 2) { float x = touch ? W * .5f - 80 * u : 22 * u, y = H - (touch ? 30 : 48) * u; bar(x, y, 160 * u, 6 * u, P.hp / 100, P.hp < 35 ? BLOOD : INK); bar(x, y + 11 * u, 160 * u, 3 * u, P.stamina / 100, DIM); if (P.noise > .08f) bar(x, y + 18 * u, 160 * u, 2 * u, P.noise / 1.2f, AMBER); }
    if (!touch && act_ >= 1) { char b[96] = {}; const char* n[] = {"Iron rod", "Extinguisher", "Knife", "Revolver"}; float y = H - 58 * u; if (P.weapon >= 0) { if (P.weapon == W_GUN) snprintf(b, sizeof b, "%s  %d", n[P.weapon], P.ammo); else if (P.weapon == W_EXT) snprintf(b, sizeof b, "%s  %d", n[P.weapon], P.charge); else snprintf(b, sizeof b, "%s", n[P.weapon]); R.uiText(W - 24 * u, y, 24 * u, b, INK, 2); } snprintf(b, sizeof b, "Phone %d%%%s%s%s", int(P.battery), P.water ? "   Water x" : "", P.water ? std::to_string(P.water).c_str() : "", P.handsets ? ("   Handset x" + std::to_string(P.handsets)).c_str() : ""); R.uiText(W - 24 * u, y + 28 * u, 18 * u, b, P.battery < 15 ? BLOOD : DIM, 2); }
    else if (touch && P.weapon == W_GUN) { char b[16]; snprintf(b, sizeof b, "%d", P.ammo); R.uiText(W - 92 * u, H - 252 * u, 22 * u, b, INK, 1); }
    if (P.grab >= 0) { R.uiText(W * .5f, H * .62f, 34 * u, touch ? "Tap to break free" : "[E] [E] [E] break free", INK, 1, 1); bar(W * .5f - 120 * u, H * .62f + 46 * u, 240 * u, 8 * u, P.grabN / 7.f, AMBER); tbtn.push_back({W * .5f, H * .5f, float(W), 0, touch}); return; }
    if (choiceOn) { float w = 300 * u, y = H * .54f; if (button(W * .5f - w - 10 * u, y, w, 60 * u, choiceA, false, 25 * u)) choose(1); else if (button(W * .5f + 10 * u, y, w, 60 * u, choiceB, false, 25 * u)) choose(2); return; }
    if (P.hide >= 0) R.uiText(W * .5f, H - 84 * u, 22 * u, touch ? "Hidden. Hand button to leave" : "Hidden   [E] leave", DIM, 1); else if (curUse >= 0) { std::string s = curUse >= 10000 ? "Show ticket" : usePrompt(T.items[curUse]); if (!s.empty()) { float w = R.textWidth(24 * u, s.c_str()) + (touch ? 0 : 34 * u), x = W * .5f - w * .5f, y = H * .60f; if (!touch) { R.uiRect(x, y, 26 * u, 28 * u, INK, 3 * u); R.uiText(x + 13 * u, y + 3 * u, 22 * u, "E", 0x15130fff, 1, 1); x += 34 * u; } R.uiText(x, y + 1 * u, 24 * u, s.c_str(), INK); } } else if (P.seat >= 0 && act_ == 1 && beat_ >= 2) R.uiText(W * .5f, H - 84 * u, 22 * u, touch ? "Hand button to stand up" : "[E] stand up", DIM, 1);
    R.uiCircle(W * .5f, H * .5f, 2.2f * u, 0xe9e3d4aa); touchControls();
}
