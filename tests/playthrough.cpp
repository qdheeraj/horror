// Plays the whole night without a GPU. A small bot walks, latches, fights and picks things up through
// the same calls the touch buttons use, so a story step that cannot be reached fails the build.
#include "../src/game/game.h"
#include "../src/platform/platform.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <fstream>
#include <iterator>

static std::string root = "assets/", store; static int logs = 0;
namespace plat {
std::vector<uint8_t> readAsset(const char* p) { std::ifstream f(root + p, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }
std::string loadSave() { return store; }
void storeSave(const std::string& s) { store = s; }
void vibrate(int) {} void quit() {} bool isTouch() { return false; }
void log(const char* m) { printf("log: %s\n", m); logs++; }
}

static Game* g; static float T = 0; static const float DT = 1 / 30.f; static float audioBuf[2048];
static bool finite() { if (!std::isfinite(g->P.pos.x + g->P.pos.z + g->P.yaw + g->P.hp + g->speed)) return false; for (auto& a : g->actors) if (!std::isfinite(a.pos.x + a.pos.z + a.yaw)) return false; return true; }
static void fail(const char* m) { printf("FAIL %s: act %d beat %d at %.1fs pos %.2f %.2f, goal \"%s\"\n", m, g->act(), g->beat(), T, g->P.pos.x, g->P.pos.z, g->objective.c_str()); exit(1); }
static void tick() { g->frame(DT); audio::render(audioBuf, 1024); T += DT; if (!finite()) fail("NaN"); for (float s : audioBuf) if (!std::isfinite(s) || std::fabs(s) > 1.5f) fail("bad audio sample"); }
static void look(Vec3 at) { Vec3 e = g->P.pos + Vec3{0, g->P.eye, 0}, d = at - e; g->P.yaw = std::atan2(d.x, d.z); g->P.pitch = std::atan2(d.y, std::sqrt(d.x * d.x + d.z * d.z)); }

static void fight() {       // hit whatever is close, wriggle out of grabs
    if (g->P.grab >= 0) { g->use(); g->shoveAct(); return; } for (auto& a : g->actors) if (a.zombie && !a.gone && a.mind != Z_DEAD && a.mind != Z_SLEEP && distXZ(a.pos, g->P.pos) < 2.1f) { look(a.pos + Vec3{0, 1.2f, 0}); if (g->P.weapon != W_NONE) g->attack(); else g->shoveAct(); return; }
}
// walk to a point along the aisle, opening doors on the way
static bool go(Vec3 to, float limit = 90, float near = .5f) {
    float t0 = T, stuck = 0; Vec3 last = g->P.pos; int act = g->act();
    while (T - t0 < limit) {
        if (g->act() != act || g->state() != ST_PLAY) { g->axisX = g->axisY = 0; printf("go: act %d->%d\n", act, g->act()); return true; }
        Vec3 p = g->P.pos; if (distXZ(p, to) < near) { g->axisX = g->axisY = 0; return true; }
        g->skipCine(); if (g->P.seat >= 0 || g->P.hide >= 0) g->use();
        int c = Train::coachAt(p.z), dir = to.z > p.z ? 1 : -1, tc = Train::coachAt(to.z); Vec3 aim = to; if (p.x > -1.7f && std::fabs(to.z - p.z) > .9f) aim = {Train::laneX(p.z + dir * .8f), 0, p.z + dir * .8f};
        if (tc != c && p.x > -1.7f) { int j = dir > 0 ? c : c - 1; float dz = Train::doorZ(j); if (std::fabs(dz - p.z) < 1.5f && g->T.door[j].open < .8f) { if (!g->T.door[j].want || g->T.door[j].latched) { look({0, 1.1f, dz}); g->axisX = g->axisY = 0; tick(); g->use(); for (int i = 0; i < 12; i++) tick(); } } }
        fight(); Vec3 d = normalize(Vec3{aim.x - p.x, 0, aim.z - p.z}); if (g->P.grab < 0) { look(p + d * 3 + Vec3{0, 1.6f, 0}); g->axisX = 0; g->axisY = 1; }
        if (stuck > .6f) g->axisX = std::fmod(T, 1.2f) < .6f ? .8f : -.8f; g->runHeld = true; tick(); fight(); if (distXZ(g->P.pos, last) < .02f) stuck += DT; else stuck = 0; last = g->P.pos;
    }
    return false;
}
static void useAt(Vec3 at, const char* what) { for (int i = 0; i < 6; i++) { g->axisX = g->axisY = 0; look(at); tick(); } g->use(); tick(); (void)what; }
static void waitFor(bool (*ok)(), float limit, const char* what) { float t0 = T; while (!ok()) { g->axisX = g->axisY = 0; g->advanceLines(); g->skipCine(); fight(); tick(); if (T - t0 > limit) fail(what); } }
static const Interact* item(Kind k, int arg = -1) { for (auto& i : g->T.items) if (i.kind == k && i.on && (arg < 0 || i.arg == arg)) return &i; return nullptr; }
#define NEED(c, m) do { if (!(c)) fail(m); } while (0)
#define STAGE(n) printf("%7.1fs  act %d beat %d  %s\n", T, g->act(), g->beat(), n)

static void night(bool keepPorter) {
    g->newGame(); g->god = true; for (int i = 0; i < 60; i++) tick(); STAGE("platform");
    NEED(go({-8.6f, 0, 53.f}, 40), "booking window"); useAt(item(K_COUNTER)->p, "ticket"); for (int i = 0; i < 30; i++) tick(); NEED(g->fTicket, "ticket"); STAGE("ticket bought");
    float dz = Train::coachZ(C_S2) + .75f; go({-3.0f, 0, dz}, 40); go({-1.2f, 0, dz}, 20, .3f); go({0.f, 0, dz}, 10, .35f); NEED(g->P.pos.x > -1.7f, "board"); STAGE("boarded");
    const Interact* seat = nullptr; for (auto& i : g->T.items) if (i.kind == K_SEAT && i.coach == C_S2 && i.arg == 2) seat = &i; NEED(seat, "seat 13 missing"); Vec3 sp = seat->p; go({.5f, 0, sp.z + .4f}, 30, .4f); useAt(sp, "seat");
    waitFor([] { return g->act() == 1; }, 5, "seat 13"); STAGE("seated"); waitFor([] { return g->beat() == 3; }, 90, "ticket check"); tick(); g->use(); waitFor([] { return g->beat() >= 6; }, 90, "scream"); STAGE("scream"); waitFor([] { return g->act() == 2; }, 60, "outbreak"); STAGE("outbreak");
    waitFor([] { return g->beat() == 2; }, 20, "porter"); go({0.f, 0, Train::doorZ(2) + .85f}, 20, .3f); useAt({0, 1.1f, Train::doorZ(2)}, "latch"); if (!g->T.door[2].latched) useAt({0, 1.1f, Train::doorZ(2)}, "latch"); NEED(g->T.door[2].latched, "latch S3 door"); STAGE("latched");
    const Interact* rod = item(K_WEAPON, W_ROD); NEED(rod, "rod missing"); Vec3 rp = rod->p; go({Train::laneX(rp.z), 0, rp.z}, 60, .45f); if (g->choiceOn) g->choose(keepPorter ? 1 : 2); useAt(rp, "rod"); NEED(g->P.has[W_ROD], "rod pickup"); STAGE("armed");
    waitFor([] { if (g->choiceOn) g->choose(1); return g->beat() >= 4; }, 80, "door break"); if (!go({.65f, 0, Train::coachZ(C_PANTRY) + 1.6f}, 60)) fail("reach pantry"); for (int n = 0; n < 40 && g->act() == 2; n++) { go({0.f, 0, Train::doorZ(3) + .85f}, 6, .3f); if (!g->T.door[3].latched) useAt({0, 1.1f, Train::doorZ(3)}, "latch"); for (int i = 0; i < 30; i++) { fight(); tick(); } } waitFor([] { return g->act() == 3; }, 60, "pantry"); STAGE("pantry");
    float called = T; while (g->beat() < 4) { g->advanceLines(); if (T - called > 8 && g->beat() == 2) g->key('P', true), g->key('P', false); tick(); if (T - called > 90) fail("control call"); } STAGE("control call"); NEED(go({.65f, 0, Train::coachZ(C_S2) + 16}, 60), "leave pantry"); NEED(g->act() == 4, "going back"); STAGE("going back");
    const Interact* m = item(K_MEERA); NEED(m, "Meera missing"); Vec3 mp = m->p; go({Train::laneX(mp.z), 0, mp.z}, 120, .6f); useAt(mp, "meera"); useAt(mp, "meera"); NEED(g->fMeeraFound, "Meera"); STAGE("Meera found");
    go({.65f, 0, Train::coachZ(C_PANTRY) + 9.f}, 120); for (int i = 0; i < 240 && !g->fMeeraSafe; i++) { fight(); tick(); } NEED(g->fMeeraSafe, "Meera safe"); STAGE("Meera safe");
    const Interact* k = item(K_KEY); NEED(k, "key missing"); Vec3 kp = k->p; if (!go({-.5f, 0, kp.z}, 240, .3f)) fail("reach guard van"); useAt(kp, "key"); NEED(g->fKey, "key pickup"); STAGE("engine key"); const Interact* c = item(K_CASE); NEED(c, "case missing"); Vec3 cp = c->p; if (!go({-.4f, 0, cp.z}, 60, .3f)) fail("reach case"); useAt(cp, "case"); NEED(g->fCase, "case pickup"); STAGE("sample case");
    go({0.f, 0, Train::doorZ(5) - .8f}, 300, .35f); for (int i = 0; i < 8 && g->act() == 4; i++) { useAt({0, 1.1f, Train::doorZ(5)}, "engine"); for (int j = 0; j < 40; j++) { fight(); tick(); } } waitFor([] { return g->act() == 5; }, 10, "engine door"); STAGE("engine");
    go({.1f, 0, Train::coachZ(C_ENGINE) + 15.6f}, 60, .5f); waitFor([] { return g->beat() >= 1; }, 60, "driver"); const Interact* r = item(K_CONTROLS); NEED(r, "radio missing"); Vec3 rr = r->p; go({.2f, 0, Train::coachZ(C_ENGINE) + 17.4f}, 20, .5f); useAt(rr, "radio"); waitFor([] { return g->act() == 6; }, 60, "hold"); STAGE("hold the door");
    waitFor([] { return g->act() == 7; }, 200, "arrival"); STAGE("station"); go({-9.f, 0, 44.f}, 90, .7f); const Interact* e = item(K_EXIT); if (e) useAt(e->p, "gate"); for (int i = 0; i < 400 && g->state() != ST_END; i++) tick(); NEED(g->state() == ST_END, "ending"); for (int i = 0; i < 300; i++) tick(); STAGE("reached Ashapur");
}

static void chaos(int seed, int secs) {     // nonsense input in every act: nothing may crash, stick outside the train or go NaN
    srand(seed); for (int a = -1; a < 8; a++) { g->god = false; g->startAct(a); int hold = 0; for (int i = 0; i < secs * 30; i++) {
        if (hold-- <= 0) { hold = rand() % 40; g->axisX = rand() % 3 - 1; g->axisY = rand() % 3 - 1; g->runHeld = rand() % 2; } g->mouseLook(float(rand() % 60 - 30), float(rand() % 30 - 15)); static const int ks[] = {'E', KEY_MOUSE1, KEY_MOUSE2, 'F', 'P', 'C', 'Q', 'G', 'H', KEY_SPACE, '1', '2'}; int k = ks[rand() % 12]; if (rand() % 4 == 0) { g->key(k, true); g->key(k, false); } if (rand() % 90 == 0) { float x = rand() % g->W, y = rand() % g->H; g->pointer(0, x, y, 0); tick(); g->pointer(0, x + 9, y, 1); g->pointer(0, x, y, 2); } if (g->state() == ST_PAUSE) g->back(); if (g->state() == ST_DEAD && rand() % 60 == 0) g->startAct(g->act()); if (g->choiceOn && rand() % 60 == 0) g->choose(1 + rand() % 2); tick();
        Vec3 p = g->P.pos; if (p.y < -1 || p.x > 1.7f || p.x < -14 || p.z < -12 || p.z > 170) fail("left the world"); } }
}

int main(int argc, char** argv) {
    if (argc > 1) root = std::string(argv[1]) + "/"; audio::init(48000); g = new Game; g->init(1, false); g->resize(1280, 720); int n = 0; while (g->loading() && n++ < 400) g->frame(DT); if (g->loading()) { printf("FAIL loading\n"); return 1; } if (logs) { printf("FAIL %d asset or shader messages\n", logs); return 1; }
    for (int i = 0; i < 90; i++) tick(); night(false); night(true); for (int s = 1; s <= 3; s++) chaos(s, 25); g->setTouch(true); chaos(9, 20);
    printf("ok, %.0f simulated seconds\n", T); return 0;
}
