#include "game.h"
#include "../platform/platform.h"
#include <algorithm>
#include <cstdio>

static const char* LAYERS[L_COUNT] = {"tex/00_rexine.jpg", "tex/01_panel.jpg", "tex/02_floor.jpg", "tex/03_steel.jpg", "tex/04_bluepaint.jpg", "tex/05_concrete.jpg", "tex/06_gravel.jpg", "tex/07_curtain.jpg", "tex/08_ply.jpg", "tex/09_jute.jpg", "tex/10_plain.jpg", "tex/11_field.jpg"};
static const float REACH = 1.75f;
static bool isZ(Mind m) { return m >= Z_IDLE; }

void Game::init(int q, bool t) {
    touch = t; load(); if (q >= 0) set.quality = q; if (!R.init()) plat::log("renderer init failed"); R.setQuality(set.quality); rng.s = 0xC0FFEE; state_ = ST_LOAD; loadI = 0; fade = 1;
}
void Game::contextLost() { State keep = state_; if (!R.init()) return; R.setQuality(set.quality); R.resize(W, H); if (keep == ST_LOAD) { loadI = 0; return; } loadI = 0; uploaded_ = true; while (state_ == keep && loadI < 1000) { loadStep(); if (loadI >= 1000) break; } state_ = keep; }

// one item per frame so the loading screen stays alive
void Game::loadStep() {
    int i = loadI++;
    if (i < L_COUNT) { R.loadLayer(i, LAYERS[i]); return; } i -= L_COUNT;
    if (i == 0) { R.finishLayers(); R.decalTex = R.loadTexture("tex/decals.png", nullptr, 0, 0); return; } i--;
    if (i < MODELS) { if (models[i].v.empty()) models[i].load(MODEL_FILES[i]); models[i].upload(R, MODEL_FILES[i]); return; } i -= MODELS;
    if (i < T_COUNT) { if (T.model[i].mb.v.empty()) T.buildModel(i); return; } i -= T_COUNT;
    if (i == 0) { if (!uploaded_) { T.buildShared(); buildOutside(); } T.uploadAll(R); trackMesh = R.upload(outMb[0]); stationMesh = R.upload(outMb[1]); wireMesh = R.upload(outMb[2]); return; }
    loadI = 1000; if (!uploaded_) { uploaded_ = true; state_ = ST_MENU; startAct(-1); }
}

void Game::suspend() { if (state_ == ST_PLAY) state_ = ST_PAUSE; for (auto& p : ptr) p.id = -1; for (bool& k : keys) k = false; axisX = axisY = 0; runHeld = false; audio::stopAll(); }

void Game::frame(float dt) {
    dt = clampf(dt, 0, .1f); time += dt; ui = H / 720.f; if (W < H) ui = W / 720.f;
    if (state_ == ST_LOAD) { loadStep(); if (state_ == ST_LOAD) { R.uiRect(0, 0, W, H, 0x0b0b0cff); float w = 260 * ui; int n = L_COUNT + 1 + MODELS + T_COUNT + 1; R.uiText(W * .5f, H * .5f - 44 * ui, 30 * ui, "Coupling coaches", 0xd8d2c2ff, 1); R.uiRect((W - w) / 2, H * .5f + 8 * ui, w, 3 * ui, 0x3a3833ff); R.uiRect((W - w) / 2, H * .5f + 8 * ui, w * sat(float(loadI) / n), 3 * ui, 0xd8a52bff); Frame f; f.fade = 0; R.beginMain(f, 0); R.endMain(f, 0); R.uiFlush(); return; } }
    if (state_ == ST_PLAY || state_ == ST_MENU || state_ == ST_DEAD || state_ == ST_END) update(dt);
    render(); tapped = false;
    AudioMix m; m.volume = state_ == ST_PAUSE ? 0 : set.volume; m.speed = speed; bool out = !shots.empty() ? shots[0].outside : P.pos.x < -1.75f; m.interior = out ? .1f : .85f; m.murmur = murmur * (out ? .5f : 1); m.tension = tension; m.heart = state_ == ST_PLAY ? sat((45 - P.hp) / 45) + (P.hide >= 0 ? .35f : 0) + (P.grab >= 0 ? .8f : 0) : 0; m.breath = state_ == ST_PLAY ? sat((60 - P.stamina) / 60) : 0; audio::mix(m);
}

void Game::update(float dt) {
    clock += state_ == ST_PLAY ? dt : 0; act_t += dt; bt_ += dt; T.update(dt, time); fade = moveTo(fade, fadeTo, dt * 1.1f); cardT = std::max(0.f, cardT - dt); toastT = std::max(0.f, toastT - dt); bellT -= dt; danceT = std::max(0.f, danceT - dt); ghostSeat = std::max(0.f, ghostSeat - dt);
    speed = moveTo(speed, targetSpeed, dt * (targetSpeed < speed ? 1.05f : 2.1f)); dist += speed * dt; if (ghost) { ghostZ -= (speed + 24) * dt; if (ghostZ < -330) ghost = false; }
    letter = moveTo(letter, shots.empty() ? 0.f : 1.f, dt * 2.2f);
    if (!shots.empty()) { shotT += dt; if (shotT >= shots[0].dur) { shots.erase(shots.begin()); shotT = 0; } }
    if (!lines.empty()) { lineT += dt; if (lineT >= lines[0].dur) { lines.pop_front(); lineT = 0; } }
    for (size_t i = 0; i < parts.size();) { auto& p = parts[i]; p.life -= dt; p.v.y -= p.grav * dt; p.p += p.v * dt; if (p.p.y < .01f && p.grav > 0) { p.p.y = .01f; p.v = {}; } if (p.life <= 0) { parts[i] = parts.back(); parts.pop_back(); } else i++; }
    for (auto& s : stains) s.grow = std::min(1.f, s.grow + dt * .35f);
    for (size_t i = 0; i < lures.size();) { auto& l = lures[i]; l.t += dt; if (l.p.y > .02f) { l.v.y -= 9.8f * dt; l.p += l.v * dt; l.p = T.collide(l.p, .06f, false, false); if (l.p.y <= .02f) { l.p.y = .02f; audio::playAt(S_FALL, l.p, .4f, 1.8f); } } else { float a = std::fmod(l.t, 1.8f), b = std::fmod(l.t - dt, 1.8f); if (a < b || !l.on) { l.on = true; audio::playAt(S_PHONE, l.p, 1.2f); makeNoise(l.p, 15); } } if (l.t > 12) lures.erase(lures.begin() + i); else i++; }
    if (ringing > 0) { float a = std::fmod(ringing, 1.8f); ringing -= dt; if (std::fmod(std::max(ringing, 0.f), 1.8f) > a || ringing <= 0) { if (P.silent) audio::play(S_BUZZ, .5f); else { audio::play(S_PHONE, .9f); makeNoise(P.pos, 18); } } }
    if (state_ == ST_PLAY || state_ == ST_DEAD) updatePlayer(dt);
    for (int i = 0; i < int(actors.size()); i++) if (!actors[i].gone) updateActor(i, dt);
    story(dt); audio::setListener(P.pos + Vec3{0, P.eye, 0}, P.yaw);
    if (state_ == ST_DEAD) P.dead += dt;
}

// ---- noise, particles ----
void Game::makeNoise(Vec3 p, float r, bool scream) {
    P.noise = std::max(P.noise, r * .06f);
    for (auto& a : actors) if (a.zombie && !a.gone && a.mind != Z_DEAD && a.mind != Z_DANCE && a.mind != Z_RISE) {
        float d = distXZ(a.pos, p); if (T.doorBlocks(a.pos.z, p.z)) d *= 2.2f; if (d > r) continue;
        if (a.mind == Z_SLEEP) { if (d < r * .6f) { a.mind = Z_RISE; a.t = 0; } continue; }
        if (a.mind == Z_IDLE || a.mind == Z_WANDER || a.mind == Z_SEARCH || a.mind == Z_EAT) { a.mind = Z_SEARCH; a.goal = p; a.t = 0; if (scream) a.maxSpeed = std::max(a.maxSpeed, 2.6f); }
    }
}
void Game::puff(Vec3 p, int n, Vec3 col, float spd, float size, int d, float life, float g, float glow) {
    for (int i = 0; i < n && parts.size() < 220; i++) { Vec3 v{rng.range(-1, 1), rng.range(-.4f, 1), rng.range(-1, 1)}; float l = life * rng.range(.5f, 1.2f); parts.push_back({p + v * .05f, v * spd, l, l, size * rng.range(.5f, 1.3f), col, d, g, glow}); }
}
void Game::stain(int d, Vec3 p, float s, bool wall, Vec3 n) {
    if (stains.size() > 40) stains.erase(stains.begin()); float a = rng.f() * 6.28f; Vec3 r, u; if (wall) { r = cross({0, 1, 0}, n) * s; u = {0, s, 0}; } else { r = Vec3{std::cos(a), 0, std::sin(a)} * s; u = Vec3{std::sin(a), 0, -std::cos(a)} * s; p.y = .006f + .0006f * stains.size(); } stains.push_back({p, r, u, d, wall ? 1.f : .25f});
}

// ---- actors ----
int Game::spawn(int model, Vec3 p, float yaw, Mind m, Role r) { Actor a; a.model = model; a.pos = p; a.yaw = a.wantYaw = yaw; a.mind = m; a.role = r; a.seed = rng.f(); a.goal = p; a.maxSpeed = rng.range(2.5f, 3.3f); actors.push_back(a); setAnim(actors.back(), m == H_SIT ? A_SIT : m == H_COWER ? A_COWER : A_IDLE); return int(actors.size()) - 1; }
int Game::spawnZ(int model, Vec3 p, float yaw, Mind m) { int i = spawn(model, p, yaw, m); Actor& a = actors[i]; a.zombie = true; a.maxSpeed = rng.range(1.25f, 2.0f); a.hp = model == M_SALIM_Z ? 150 : 100; if (m == Z_SLEEP) { a.anim = a.last = A_DEAD; a.animT = 1; a.phase = 1; } return i; }
Actor* Game::byRole(Role r) { for (auto& a : actors) if (a.role == r && !a.gone) return &a; return nullptr; }
int Game::countZ(int c0, int c1, bool awake) { int n = 0; for (auto& a : actors) if (a.zombie && !a.gone && a.mind != Z_DEAD && (!awake || a.mind != Z_SLEEP)) { int c = Train::coachAt(a.pos.z); if (c >= c0 && c <= c1) n++; } return n; }

void Game::sitCrowd(int c, int n, uint32_t seed, int skipBay) {
    Rng r; r.s = seed; const int who[] = {M_ARUN, M_PRIYA, M_SALIM, M_KAMLA, M_DADAJI, M_WORKER, M_PRIYA, M_ARUN}; std::vector<int> used;
    for (int k = 0, tries = 0; k < n && tries < 90; tries++) {
        int bay = r.i(BAYS), side = r.i(3), spot = r.i(2); int id = bay * 6 + side * 2 + spot; if (bay == skipBay || std::find(used.begin(), used.end(), id) != used.end()) continue; used.push_back(id); used.push_back(id ^ 1);
        float z = Train::coachZ(c) + BAY0 + bay * BAY_LEN; Vec3 p; float yaw; if (side < 2) { p = {spot ? -.25f : -1.05f, 0, side ? z + BAY_LEN - .27f : z + .27f}; yaw = side ? PI : 0; } else { p = {1.36f, 0, z + (spot ? .55f : 1.35f)}; yaw = -PI / 2; }
        int i = spawn(who[r.i(8)], p, yaw, H_SIT); actors[i].sitPhone = r.f() < .35f; setAnim(actors[i], actors[i].sitPhone ? A_SIT_PHONE : A_SIT); k++;
    }
}

void Game::setAnim(Actor& a, Anim n) { if (a.anim == n) return; a.last = a.anim; a.anim = n; a.mix = 0; a.animT = 0; }

// Everybody but the player walks the lane: sideways only where the coach is open. returns the shut door in the way, or -1
int Game::walkTo(Actor& a, Vec3 g, float sp, float dt) {
    float dz = g.z - a.pos.z, dir = dz > 0 ? 1.f : -1.f; bool far = std::fabs(dz) > .30f; bool plat = a.pos.x < -1.9f || g.x < -1.9f; Vec3 want{0, 0, 0}; int door = -1;
    if (plat) { want = g - a.pos; want.y = 0; }
    else if (far) { float lane = Train::laneX(a.pos.z + dir * .25f), off = a.pos.x - lane; bool inBay = a.pos.x < .22f && Train::laneX(a.pos.z) > .6f; if (inBay || std::fabs(off) > .5f) want = {-off, 0, 0}; else want = {-off * 3, 0, dir * 1.f}; }
    else want = {g.x - a.pos.x, 0, dz};
    float l = length(want); if (l < .04f) { a.speed = damp(a.speed, 0, 10, dt); return -1; }
    want = want * (1 / l); Vec3 n = a.pos + want * (sp * dt); if (!far && !plat && l < sp * dt) n = {g.x, 0, g.z};
    if (!plat) for (int j = 0; j < COACHES - 1; j++) { float d = Train::doorZ(j); if (T.door[j].open < .6f && (a.pos.z - d) * (n.z + dir * .28f - d) <= 0 && std::fabs(a.pos.x) < .7f) { door = j; n.z = a.pos.z; } }
    a.pos = n; a.speed = damp(a.speed, door >= 0 ? 0 : sp, 8, dt); a.wantYaw = std::atan2(want.x, want.z); a.phase += a.speed * dt * (a.zombie ? 4.4f : a.speed > 2.2f ? 3.6f : 4.5f); return door;
}

void Game::updateActor(int i, float dt) {
    Actor& a = actors[i]; a.t += dt; a.cool -= dt; a.flash = std::max(0.f, a.flash - dt * 5); a.mix = std::min(1.f, a.mix + dt * 5); a.animT += dt;
    if (isZ(a.mind)) updateZombie(i, dt); else updateHuman(i, dt);
    a.yaw = dampAngle(a.yaw, a.wantYaw, a.zombie ? 6.f : 9.f, dt);
    // nobody shares a spot in the aisle
    if (a.mind != Z_DEAD && a.mind != Z_SLEEP && a.mind != H_SIT && a.mind != H_DOWN && a.mind != H_COWER) for (int j = 0; j < int(actors.size()); j++) if (j != i) {
        Actor& b = actors[j]; if (b.gone || b.mind == Z_DEAD || b.mind == H_SIT || b.mind == H_DOWN || b.mind == Z_SLEEP || b.mind == H_COWER) continue; float dx = a.pos.x - b.pos.x, dz = a.pos.z - b.pos.z, d2 = dx * dx + dz * dz; if (d2 < .24f && d2 > 1e-6f) { float d = std::sqrt(d2), k = (.49f - d) * 3.f * dt; a.pos.z += dz / d * k; if (a.pos.x < -1.9f || (Train::laneX(a.pos.z) > .6f && a.pos.x > .3f)) a.pos.x = clampf(a.pos.x + dx / d * k * .5f, a.pos.x < -1.9f ? -9.4f : .45f, .85f); }
    }
}

void Game::updateHuman(int i, float dt) {
    Actor& a = actors[i];
    switch (a.mind) {
    case H_SIT: a.speed = 0; break;
    case H_STAND: a.speed = damp(a.speed, 0, 9, dt); if (a.anim != A_TALK && a.anim != A_PLEAD) setAnim(a, A_IDLE); break;
    case H_WALK: { if (distXZ(a.pos, a.goal) < .22f) { a.mind = H_STAND; a.t = 0; break; } walkTo(a, a.goal, 1.25f, dt); setAnim(a, a.speed > .15f ? A_WALK : A_IDLE); break; }
    case H_FLEE: { if (std::fabs(a.pos.z - a.goal.z) < .3f && std::fabs(a.pos.x - a.goal.x) < .25f) { a.mind = H_COWER; a.t = 0; a.wantYaw = a.seed > .5f ? PI / 2 : PI * .7f; break; }
        int d = walkTo(a, a.goal, a.maxSpeed, dt); if (d >= 0) { bool z = countZ(d + 1, d + 1, true) > 0; if (!z && !T.door[d].latched && a.pos.z < Train::doorZ(d)) T.door[d].want = true; else if (a.t > 3) { a.mind = H_COWER; a.pos.z -= .8f; } } setAnim(a, a.speed > .4f ? A_RUN : A_PLEAD); break; }
    case H_COWER: setAnim(a, A_COWER); a.speed = 0; break;
    case H_FOLLOW: { float d = distXZ(a.pos, P.pos); if (P.hide >= 0) { setAnim(a, A_COWER); a.speed = 0; break; } if (d > 1.25f) { int k = walkTo(a, P.pos, d > 4 ? 3.4f : d > 2.2f ? 2.5f : 1.5f, dt); if (k >= 0 && d < 4 && !T.door[k].latched) T.door[k].want = true; } else { a.speed = damp(a.speed, 0, 9, dt); a.wantYaw = std::atan2(P.pos.x - a.pos.x, P.pos.z - a.pos.z); } setAnim(a, a.speed > 2.f ? A_RUN : a.speed > .2f ? A_WALK : P.crouch ? A_COWER : A_IDLE); break; }
    case H_DOWN: setAnim(a, A_DEAD); a.phase = sat(a.animT / .8f); if (a.bitten && a.t > 7) { a.zombie = true; a.model += INFECT; a.hp = 90; a.mind = Z_RISE; a.t = 0; a.maxSpeed = rng.range(1.5f, 2.3f); a.role = a.role == R_WORKER ? R_WORKER : R_NONE; audio::playAt(S_GROWL, a.pos, 1.2f, .9f); } break;
    default: break;
    }
}

void Game::infect(int i) { Actor& a = actors[i]; if (a.zombie || a.mind == H_DOWN) return; a.mind = H_DOWN; a.t = 0; a.bitten = a.role != R_MEERA; bool f = a.model == M_PRIYA || a.model == M_KAMLA || a.model == M_MEERA; audio::playAt(f ? S_SCREAM : S_SCREAM_M, a.pos, 1.3f, rng.range(.9f, 1.15f)); audio::playAt(S_BITE, a.pos, 1); puff(a.pos + Vec3{0, 1.3f, 0}, 9, {.12f, .008f, .006f}, 1.4f, .06f, D_BLOB, .6f, 5); stain(D_POOL, a.pos, .6f); }

void Game::updateZombie(int i, float dt) {
    Actor& a = actors[i]; Vec3 eye = a.pos;
    if (danceT > 0 && a.mind != Z_DEAD && a.mind != Z_SLEEP && a.mind != Z_RISE) { setAnim(a, A_DANCE); a.speed = 0; a.mind = Z_DANCE; return; } if (a.mind == Z_DANCE) { a.mind = Z_IDLE; a.t = 0; }
    if (a.mind == Z_DEAD) { setAnim(a, A_DEAD); a.phase = sat(a.animT / .7f); return; }
    if (a.mind == Z_SLEEP) { a.anim = A_DEAD; a.phase = 1; if (state_ == ST_PLAY && P.hide < 0 && distXZ(a.pos, P.pos) < (P.crouch ? .5f : 1.05f) && length(P.vel) > .3f) { a.mind = Z_RISE; a.t = 0; } return; }
    if (a.mind == Z_RISE) { a.anim = A_DEAD; a.phase = 1 - smooth(.2f, 1.7f, a.t); if (a.t > .2f && a.t - dt <= .2f) audio::playAt(S_GROWL, a.pos, 1.3f, .8f); if (a.t > 1.8f) { a.mind = Z_HUNT; a.prey = P.hide >= 0 ? -2 : -1; a.t = 0; setAnim(a, A_ZIDLE); } return; }
    if (a.mind == Z_STAGGER) { setAnim(a, A_STAGGER); a.phase = sat(a.t / a.wind); a.speed = 0; if (a.t > a.wind) { a.mind = Z_HUNT; a.t = 0; a.prey = -1; } return; }

    // who can it get at? the player first, passengers if they are nearer
    int prey = -2; float best = 1e9f; bool playable = state_ == ST_PLAY && shots.empty();
    if (playable && P.hide < 0) { float d = distXZ(a.pos, P.pos), range = P.torch ? 13.f : P.crouch ? 4.2f : 8.5f; if (T.lamp[Train::coachAt(P.pos.z)] >= LAMP_OFF && !P.torch) range *= .6f; float ang = std::fabs(wrapAngle(std::atan2(P.pos.x - a.pos.x, P.pos.z - a.pos.z) - a.yaw)); bool feel = d < (P.crouch ? .8f : 1.7f); if (T.sees(eye, P.pos) && (feel || (d < range && ang < (a.mind == Z_HUNT ? 2.4f : 1.15f)))) { prey = -1; best = d; } }
    if (playable && P.hide >= 0 && P.seenHide > 0 && distXZ(a.pos, T.hides[P.hide].entry) < 6 && T.sees(eye, T.hides[P.hide].entry)) { prey = -1; best = distXZ(a.pos, T.hides[P.hide].entry); }
    for (int j = 0; j < int(actors.size()); j++) { Actor& h = actors[j]; if (h.zombie || h.gone || h.mind == H_DOWN || h.role == R_CLERK || h.role == R_GHOST || h.role == R_DADAJI || h.role == R_TTE || (h.role == R_MEERA && act_ != 4) || (h.role == R_MEERA && h.mind == H_FOLLOW) || (act_ >= 3 && h.mind == H_COWER)) continue; float d = distXZ(a.pos, h.pos); if (d < best - 1 && d < 9 && T.sees(eye, h.mind == H_SIT ? Vec3{.6f, 0, h.pos.z} : h.pos)) { best = d; prey = j; } }

    if (a.mind != Z_BANG && prey > -2 && a.mind != Z_HUNT) { a.mind = Z_HUNT; a.t = 0; audio::playAt(prey == -1 && best < 7 ? S_ZSCREAM : S_GROWL, a.pos, 1.1f, .85f + .3f * a.seed); if (prey == -1) for (auto& b : actors) if (&b != &a && b.zombie && (b.mind == Z_IDLE || b.mind == Z_WANDER) && distXZ(a.pos, b.pos) < 7 && !T.doorBlocks(a.pos.z, b.pos.z)) { b.mind = Z_SEARCH; b.goal = P.pos; b.t = 0; } }
    if (a.mind != Z_DEAD && a.cool < -rng.range(4, 9) && a.wind <= 0) { a.cool = 0; audio::playAt(S_GROWL, a.pos, a.mind == Z_HUNT ? 1.f : .55f, .8f + .4f * a.seed, T.doorBlocks(a.pos.z, P.pos.z)); }

    switch (a.mind) {
    case Z_IDLE: a.speed = damp(a.speed, 0, 6, dt); setAnim(a, A_ZIDLE); if (a.t > 4 + 6 * a.seed) { a.t = 0; if (rng.f() < .6f) { int c = Train::coachAt(a.pos.z); a.goal = {AISLE_X, 0, clampf(a.pos.z + rng.range(-5, 5), Train::coachZ(c) + 1.2f, Train::coachZ(c) + 18.8f)}; a.mind = Z_WANDER; } else a.wantYaw = rng.f() < .5f ? 0 : PI; } break;
    case Z_WANDER: if (walkTo(a, a.goal, .55f, dt) >= 0 || distXZ(a.pos, a.goal) < .35f || a.t > 14) { a.mind = Z_IDLE; a.t = 0; } setAnim(a, A_ZWALK); break;
    case Z_SEARCH: { int d = walkTo(a, a.goal, a.maxSpeed * .8f, dt); setAnim(a, a.speed > .15f ? A_ZWALK : A_ZIDLE); if (d >= 0) { a.mind = Z_BANG; a.t = 0; a.prey = d; } else if (distXZ(a.pos, a.goal) < .7f) { if (a.speed < .2f || a.t > 6) { a.mind = Z_IDLE; a.t = 0; } } else if (a.t > 25) { a.mind = Z_IDLE; a.t = 0; } break; }
    case Z_EAT: setAnim(a, A_COWER); a.speed = 0; if (int(a.t * 1.2f) != int((a.t - dt) * 1.2f)) audio::playAt(S_BITE, a.pos, .5f, .8f); if (a.t > 6) { a.mind = Z_IDLE; a.t = 0; } break;
    case Z_BANG: {
        int d = a.prey; if (d < 0 || d >= COACHES - 1 || T.door[d].open > .6f) { a.mind = Z_HUNT; a.t = 0; break; } float dz = Train::doorZ(d) - a.pos.z; a.wantYaw = dz > 0 ? 0 : PI; if (std::fabs(dz) > .42f) walkTo(a, {0, 0, Train::doorZ(d) - (dz > 0 ? .38f : -.38f)}, a.maxSpeed, dt); else { a.speed = 0; }
        setAnim(a, A_ZBANG); if (a.cool < 0) { a.cool = rng.range(.55f, .95f); Door& D = T.door[d]; D.shake = 1; audio::playAt(S_BANG, {0, 1, Train::doorZ(d)}, 1.1f, rng.range(.85f, 1.15f)); if (!D.latched) D.want = true; else if (D.hp < 900) { D.hp -= 3.2f; if (D.hp <= 0 && !D.broken) { D.broken = true; D.open = 1; D.latched = false; audio::playAt(S_CRASH, {0, 1, Train::doorZ(d)}, 1.6f); P.shake = 1; puff({0, 1.2f, Train::doorZ(d)}, 24, {.3f, .3f, .3f}, 2.4f, .05f, D_BLOB, 1, 3); } } }
        if (a.t > 16 && T.door[d].hp >= 900) { a.mind = Z_WANDER; a.goal = {AISLE_X, 0, a.pos.z - (dz > 0 ? 6.f : -6.f)}; a.t = 0; } break; }
    case Z_HUNT: {
        Vec3 tp; bool pl = false; if (prey == -1) { a.goal = P.hide >= 0 ? T.hides[P.hide].entry : P.pos; a.goal.y = 0; a.t = 0; pl = true; } else if (prey >= 0) { a.goal = actors[prey].pos; a.t = 0; } tp = a.goal;
        float d = distXZ(a.pos, tp);
        if (a.wind > 0) {     // committed to a lunge
            a.wind -= dt; setAnim(a, A_ZREACH); a.wantYaw = std::atan2(tp.x - a.pos.x, tp.z - a.pos.z); if (a.wind <= 0) { a.cool = rng.range(.9f, 1.5f); a.wind = 0; if (pl && d < 1.25f && P.grab < 0) { if (P.hide >= 0) { leaveHide(); bitePlayer(i, 18); } else if (rng.f() < .38f) { P.grab = i; P.grabT = 0; P.grabN = 0; audio::playAt(S_ZSCREAM, a.pos, 1, 1.1f); } else bitePlayer(i, rng.range(9, 15)); } else if (prey >= 0 && d < 1.3f) { infect(prey); a.mind = Z_EAT; a.t = 0; } } break; }
        if (P.grab == i) { setAnim(a, A_ZREACH); a.speed = 0; a.wantYaw = std::atan2(P.pos.x - a.pos.x, P.pos.z - a.pos.z); break; }
        if (prey > -2 && d < (prey >= 0 ? 1.1f : .95f)) { a.speed = damp(a.speed, 0, 12, dt); setAnim(a, A_ZREACH); a.wantYaw = std::atan2(tp.x - a.pos.x, tp.z - a.pos.z); if (a.cool <= 0) a.wind = .42f; break; }
        float sp = a.maxSpeed * (d > 6 ? 1.25f : 1.f); int door = walkTo(a, tp, sp, dt); if (door >= 0) { a.mind = Z_BANG; a.prey = door; a.t = 0; a.cool = .2f; break; }
        setAnim(a, a.speed > 1.9f ? A_ZRUN : A_ZWALK); if (prey == -2 && (d < .5f || a.t > 9)) { a.mind = Z_SEARCH; a.t = 0; } break; }
    default: break;
    }
}

void Game::hitZombie(int i, float dmg, Vec3 from, float stag) {
    Actor& a = actors[i]; if (a.mind == Z_DEAD) return; a.hp -= dmg; a.flash = .25f; if (P.grab == i) P.grab = -1; Vec3 d = a.pos - from; float dir = d.z > 0 ? 1.f : -1.f, nz = a.pos.z + dir * (.22f + dmg * .004f); bool blocked = false; for (int j = 0; j < COACHES - 1; j++) if (T.door[j].open < .6f && (a.pos.z - T.doorZ(j)) * (nz + dir * .3f - T.doorZ(j)) <= 0) blocked = true; if (!blocked) a.pos.z = nz;
    if (dmg > 1) { puff(a.pos + Vec3{0, 1.45f, 0} - normalize(d) * .15f, 10, {.10f, .008f, .005f}, 1.8f, .05f, D_BLOB, .55f, 6); if (rng.f() < .5f) stain(D_SPLAT, a.pos + Vec3{rng.range(-.3f, .3f), 0, dir * rng.range(.2f, .8f)}, .32f); }
    if (a.hp <= 0) { a.mind = Z_DEAD; a.t = 0; a.wind = 0; setAnim(a, A_DEAD); a.phase = 0; kills++; audio::playAt(S_FALL, a.pos, 1); stain(D_POOL, a.pos + Vec3{0, 0, dir * .5f}, .62f); int dead = 0; for (auto& b : actors) if (b.mind == Z_DEAD && !b.gone) dead++; if (dead > 9) for (auto& b : actors) if (b.mind == Z_DEAD && !b.gone && distXZ(b.pos, P.pos) > 9) { b.gone = true; break; } }
    else { if (stag > 0) { a.mind = Z_STAGGER; a.t = 0; a.wind = stag; } }
}
void Game::bitePlayer(int i, float dmg) {
    if (state_ != ST_PLAY) return; audio::play(S_BITE, .9f); audio::play(S_HURT, .8f, 0, rng.range(.9f, 1.1f)); P.hurt = 1; P.shake = 1; plat::vibrate(120); if (!god) P.hp -= dmg; actors[i].cool = 1.3f; if (P.seat >= 0) P.seat = -1; if (P.hp <= 0) die();
}
void Game::die() { P.hp = 0; state_ = ST_DEAD; P.dead = 0; P.grab = -1; phoneOpen = false; choiceOn = false; shots.clear(); lines.clear(); audio::play(S_STING, .9f); audio::play(S_HURT, 1, 0, .7f); plat::vibrate(400); }

// ---- player ----
void Game::applyLook(float dx, float dy) {
    if (state_ != ST_PLAY || !shots.empty()) return; float s = .0042f * set.look; P.yaw = wrapAngle(P.yaw - dx * s); P.pitch = clampf(P.pitch - dy * s * (set.invert ? -1 : 1), -1.35f, 1.35f);
    if (P.hide >= 0) { float y = T.hides[P.hide].yaw; P.yaw = y + clampf(wrapAngle(P.yaw - y), -.75f, .75f); P.pitch = clampf(P.pitch, -.4f, .4f); }
}
void Game::mouseLook(float dx, float dy) { applyLook(dx, dy); }

void Game::updatePlayer(float dt) {
    P.hurt = std::max(0.f, P.hurt - dt * .9f); P.shake = std::max(0.f, P.shake - dt * 1.8f); P.noise = std::max(0.f, P.noise - dt * 1.2f); P.swing += dt; P.shove += dt; P.seenHide -= dt;
    if (state_ == ST_DEAD) { P.eye = damp(P.eye, .25f, 4, dt); P.pitch = damp(P.pitch, .35f, 3, dt); return; }
    if (P.torch) { P.battery -= dt * .16f; if (P.battery <= 0) { P.battery = 0; P.torch = false; audio::play(S_CLICK, .5f); } }
    float ax = axisX, ay = axisY; if (keys['A'] || keys[KEY_LEFT]) ax -= 1; if (keys['D'] || keys[KEY_RIGHT]) ax += 1; if (keys['W'] || keys[KEY_UP]) ay += 1; if (keys['S'] || keys[KEY_DOWN]) ay -= 1; float al = std::sqrt(ax * ax + ay * ay); if (al > 1) { ax /= al; ay /= al; al = 1; }
    bool locked = !shots.empty() || phoneOpen || choiceOn; if (locked) { ax = ay = al = 0; } bool run = (runHeld || keys[KEY_SHIFT]) && al > .3f && ay > -.2f;
    if (P.grab >= 0) {
        Actor& z = actors[P.grab]; P.grabT += dt; P.shake = .5f; float want = std::atan2(z.pos.x - P.pos.x, z.pos.z - P.pos.z); P.yaw = dampAngle(P.yaw, want, 9, dt); P.pitch = damp(P.pitch, .02f, 9, dt); P.vel = {};
        if (P.grabN >= 7) { int g = P.grab; P.grab = -1; hitZombie(g, 4, P.pos, 1.3f); audio::play(S_HIT, .8f); P.stamina = std::max(0.f, P.stamina - 12); } else if (P.grabT > 2.6f) { int g = P.grab; P.grab = -1; bitePlayer(g, 30); if (state_ == ST_PLAY) hitZombie(g, 1, P.pos, .9f); } return;
    }
    if (P.hide >= 0) { P.vel = {}; const Hide& h = T.hides[P.hide]; P.eye = damp(P.eye, h.eye.y, 9, dt); P.pos = damp(P.pos, {h.eye.x, 0, h.eye.z}, 10, dt); P.stamina = std::min(100.f, P.stamina + dt * 12); curUse = -1; if (al > .5f && !locked && P.seenHide < -1) leaveHide(); return; }
    if (P.seat >= 0) { P.vel = {}; P.eye = damp(P.eye, 1.16f, 5, dt); if (al > .4f && act_ != 0 && !(act_ == 1 && beat_ < 2)) { P.seat = -1; P.pos.x = .1f; } curUse = findUse(); return; }
    if (run && P.crouch) P.crouch = false; if (run && P.stamina <= 1) runHeld = false; run = run && P.stamina > 1; float sp = P.crouch ? 1.05f : run ? 3.75f : 1.95f; if (P.hp < 30) sp *= .88f;
    Vec3 f = yawDir(P.yaw), r{-f.z, 0, f.x}; Vec3 want = (f * ay + r * ax) * sp; P.vel = damp(P.vel, want, want.x || want.z ? 11.f : 14.f, dt); Vec3 old = P.pos; bool plat = T.extDoor > .5f; P.pos = T.collide(P.pos + P.vel * dt, .23f, P.crouch, plat);
    // living bodies are solid too
    for (auto& a : actors) if (!a.gone && a.mind != Z_DEAD && a.mind != H_DOWN && a.mind != H_SIT && a.mind != Z_SLEEP && a.role != R_MEERA && a.mind != H_COWER) { float dx = P.pos.x - a.pos.x, dz = P.pos.z - a.pos.z, d = std::sqrt(dx * dx + dz * dz), rr = a.zombie ? .46f : .34f; if (d < rr && d > 1e-3f) { P.pos.x += dx / d * (rr - d); P.pos.z += dz / d * (rr - d); P.pos = T.collide(P.pos, .23f, P.crouch, plat); if (!a.zombie && a.mind == H_STAND && act_ != 0) a.pos.x += (a.pos.x > P.pos.x ? 1 : -1) * dt * .4f; } }
    float moved = distXZ(old, P.pos); P.stepD += moved; P.bob += moved * (run ? 3.1f : 3.6f); P.stamina = run && moved > .001f ? std::max(0.f, P.stamina - dt * 13) : std::min(100.f, P.stamina + dt * (al < .1f ? 17 : 9));
    float stride = P.crouch ? .75f : run ? 1.25f : .85f; if (P.stepD > stride) { P.stepD = 0; int c = Train::coachAt(P.pos.z); bool metal = c == C_GUARD || c == C_ENGINE; audio::play(metal ? S_STEP_METAL : S_STEP, P.crouch ? .10f : run ? .55f : .27f, rng.range(-.1f, .1f), rng.range(.85f, 1.15f)); if (act_ >= 2) makeNoise(P.pos, P.crouch ? 1.1f : run ? 9.f : 3.6f); }
    P.eye = damp(P.eye, P.crouch ? .92f : 1.58f, 9, dt);
    // swing lands a moment after the button
    if (P.swing > .16f && !P.swung && P.swing < .4f) {
        P.swung = true; Vec3 d = yawDir(P.yaw); int hit = -1; float best = P.weapon == W_KNIFE ? 1.35f : 1.6f; for (int i = 0; i < int(actors.size()); i++) { Actor& a = actors[i]; if (!a.zombie || a.gone || a.mind == Z_DEAD) continue; Vec3 v = a.pos - P.pos; float l = distXZ(a.pos, P.pos); if (l < best && (l < .5f || dot(normalize({v.x, 0, v.z}), d) > .74f) && !T.doorBlocks(P.pos.z, a.pos.z)) { best = l; hit = i; } }
        if (hit >= 0) { const float dm[3] = {36, 44, 27}, st[3] = {.75f, 1.f, .4f}; bool low = actors[hit].mind == Z_SLEEP || (actors[hit].mind == Z_IDLE && P.crouch); float d = dm[P.weapon] * rng.range(.9f, 1.15f) * (low ? 2.6f : 1.f) * (P.stamina < 8 ? .6f : 1.f); hitZombie(hit, d, P.pos, st[P.weapon]); audio::play(P.weapon == W_KNIFE ? S_BITE : S_HIT, 1, 0, rng.range(.9f, 1.1f)); if (P.weapon != W_KNIFE) audio::play(S_CLANG, .28f, 0, rng.range(.9f, 1.2f)); plat::vibrate(45); P.shake = .35f; makeNoise(P.pos, P.weapon == W_KNIFE ? 3.f : 8.f); }
    }
    curUse = findUse();
}

int Game::findUse() {
    if (!shots.empty() || choiceOn) return -1; Vec3 e = P.pos + Vec3{0, P.eye, 0}, d{std::sin(P.yaw) * std::cos(P.pitch), std::sin(P.pitch), std::cos(P.yaw) * std::cos(P.pitch)}; int b = -1; float bs = 0; int c = Train::coachAt(P.pos.z);
    for (int i = 0; i < int(T.items.size()); i++) { const Interact& it = T.items[i]; if (!it.on || std::abs(it.coach - c) > 1) continue; Vec3 v = it.p - e; float l = length(v); float reach = it.kind == K_SEAT || it.kind == K_COUNTER ? 2.1f : REACH; if (l > reach || l < .01f) continue; float k = dot(v * (1 / l), d); if (k < (l < .8f ? .45f : .74f)) continue; std::string s = usePrompt(it); if (s.empty()) continue; float score = k * 2 - l * .35f + (it.kind == K_SEAT ? -.5f : it.kind == K_HIDE ? -.12f : 0); if (b < 0 || score > bs) { b = i; bs = score; } }
    for (int i = 0; i < int(actors.size()); i++) { Actor& a = actors[i]; if (a.gone || a.zombie || !(a.role == R_TTE && act_ == 1 && beat_ == 3)) continue; if (distXZ(a.pos, P.pos) < 2.4f) return 10000 + i; }
    return b;
}

std::string Game::usePrompt(const Interact& it) {
    bool danger = act_ >= 2; switch (it.kind) {
    case K_SEAT: if (act_ == 0 && fTicket && it.coach == C_S2 && it.arg == 2) return "Sit down (13)"; return act_ == 1 && P.seat < 0 && it.arg == 2 && it.coach == C_S2 ? "Sit down" : "";
    case K_DOOR: { const Door& d = T.door[it.arg]; if (d.broken) return ""; if (it.arg == C_B1) { if (!fKey) return act_ >= 3 ? "Engine door (locked)" : ""; if (act_ == 4) return "Unlock engine"; } if (act_ < 2) return d.want ? "Close door" : "Open door"; return d.latched ? "Unlatch door" : d.open > .5f ? "Shut and latch" : "Latch door"; }
    case K_HIDE: { static const char* n[4] = {"Hide under berth", "Hide in toilet", "Hide behind curtain", "Hide in locker"}; return danger ? n[T.hides[it.arg].type] : ""; }
    case K_CHARGE: return P.battery < 92 ? "Charge phone" : ""; case K_COUNTER: return act_ == 0 && !fTicket ? "Buy a ticket" : ""; case K_BELL: return "Ring bell"; case K_DUCK: return "Squeeze"; case K_POSTER: return "Look at poster"; case K_NOTE: return it.arg ? "Read waybill" : "Read newspaper";
    case K_LOOT: return it.arg ? "Take old handset" : "Take water"; case K_WEAPON: { static const char* n[] = {"Take iron rod", "Take extinguisher", "Take knife"}; return act_ >= 1 ? n[it.arg] : ""; }
    case K_CASE: return act_ == 4 && !fCase ? "Take sample case" : ""; case K_KEY: return act_ == 4 && !fKey ? "Take engine key" : ""; case K_REVOLVER: return act_ == 4 ? "Take guard's revolver" : ""; case K_MEERA: return act_ == 4 && !fMeeraFound ? "Knock on the door" : "";
    case K_CONTROLS: return act_ == 5 && countZ(C_ENGINE, C_ENGINE) == 0 && beat_ >= 1 ? "Answer the radio" : ""; case K_EXIT: return act_ == 7 ? "Leave the station" : ""; case K_LOCKER: return hatch[it.arg & 15] ? "" : "Open cupboard"; case K_CHAIN: return act_ >= 1 ? "Pull emergency chain" : ""; default: return ""; }
}

void Game::use() { if (state_ != ST_PLAY) return; if (P.grab >= 0) { tapGrab(); return; } if (P.hide >= 0) { leaveHide(); return; } if (P.seat >= 0 && curUse < 0 && act_ != 0 && !(act_ == 1 && beat_ < 2)) { P.seat = -1; P.pos.x = .1f; return; } int u = findUse(); if (u >= 10000) { next(); return; } if (u >= 0) doUse(T.items[u]); }
void Game::tapGrab() { P.grabN += 1; audio::play(S_GASP, .5f, 0, rng.range(.9f, 1.2f)); plat::vibrate(20); }
void Game::leaveHide() { if (P.hide < 0) return; const Hide& h = T.hides[P.hide]; P.pos = h.entry; P.hide = -1; P.crouch = h.type == 0; audio::play(S_SLIDE, .25f, 0, 1.3f); }
void Game::secret(const char* t) { secrets++; toast = std::string(t) + "   (" + std::to_string(secrets) + "/6)"; toastT = 4; }

void Game::doUse(Interact& it) {
    auto note = [&](const char* s) { toast = s; toastT = 5; };
    switch (it.kind) {
    case K_SEAT: P.seat = it.arg; P.pos = {-.55f, 0, it.p.z + (it.arg % 2 ? .05f : -.05f)}; P.yaw = it.arg % 2 ? PI : 0; P.pitch = 0; P.crouch = false; audio::play(S_FALL, .3f); if (it.arg == 2 && it.coach == C_S2 && secretGot[2] && !secretGot[5]) { secretGot[5] = true; secret("Somebody has been sitting here since 1994"); audio::play(S_STING, .3f, 0, .7f); } break;
    case K_DOOR: {
        Door& d = T.door[it.arg]; if (it.arg == C_B1 && !fKey) { note("Locked. The guard carries the key."); audio::play(S_LATCH, .6f); break; }
        if (act_ < 2) { d.want = !d.want; audio::play(S_SLIDE, .6f); break; }
        if (d.latched) { d.latched = false; d.want = true; audio::play(S_LATCH, .7f); audio::play(S_SLIDE, .6f); makeNoise(P.pos, 4); }
        else if (d.open > .5f) { d.want = false; d.latched = true; if (std::fabs(P.pos.z - T.doorZ(it.arg)) < .3f) P.pos.z = T.doorZ(it.arg) + (P.yaw > -PI / 2 && P.yaw < PI / 2 ? -.35f : .35f); audio::play(S_SLIDE, .8f); audio::play(S_LATCH, .9f); makeNoise(P.pos, 4); }
        else { d.latched = true; d.want = false; audio::play(S_LATCH, .9f); } if (act_ == 4 && it.arg == C_B1) { d.latched = false; d.want = true; } break; }
    case K_HIDE: { bool seen = false; for (auto& a : actors) if (a.zombie && a.mind == Z_HUNT && !a.gone && distXZ(a.pos, P.pos) < 5 && T.sees(a.pos, P.pos)) seen = true; P.hide = it.arg; P.seenHide = seen ? 2.5f : 0; P.yaw = T.hides[it.arg].yaw; P.pitch = 0; P.torch = false; audio::play(S_SLIDE, .35f, 0, 1.2f); break; }
    case K_CHARGE: P.battery = std::min(100.f, P.battery + 35); it.on = false; audio::play(S_CLICK, .8f); note("Phone charged a little. The socket sparks and dies."); break;
    case K_COUNTER: fTicket = true; it.on = false; say("Clerk", "Where to?"); say("You", "Ashapur. One sleeper."); say("Clerk", "Last berth on the train. Coach S2, seat 13. Two hundred and ten."); say("Clerk", "They loaded the guard's van late tonight. If it smells back there, that is why."); goal("Board coach S2 and find seat 13", true, {-.5f, 1.1f, Train::coachZ(C_S2) + BAY0 + BAY_LEN + .4f}); audio::play(S_CLICK, .6f); break;
    case K_BELL: audio::play(S_BELL, .8f); makeNoise(P.pos, 6); bellN = bellT > 0 ? bellN + 1 : 1; bellT = 2.5f; if (bellN == 7 && danceT <= 0) { danceT = 14; if (!secretGot[0]) { secretGot[0] = true; secret("Last orders at the pantry car"); } bellN = 0; } break;
    case K_DUCK: audio::play(S_QUACK, 1); makeNoise(P.pos, 3); if (!secretGot[1]) { secretGot[1] = true; secret("Inspector Batakh reports for duty"); } break;
    case K_POSTER: if (!secretGot[2]) { secretGot[2] = true; secret("Seat 13, 1994"); ghostSeat = 6; for (int i = 0; i < 4; i++) audio::play(S_CLICK, .4f); audio::play(S_STING, .35f, 0, .7f); } else note("Last seen boarding this same train. The face has been rubbed out."); break;
    case K_NOTE: note(it.arg ? "WAYBILL: 12 vials, 2-8 C, Ranipur Lab to Ashapur District Hospital. 'Porter bitten by a dog at loading.' Dog is crossed out." : "RANIPUR TIMES: lab stock moving by the night mail. Two porters missing."); if (it.arg && !secretGot[3]) { secretGot[3] = true; secret("It was never a dog"); } break;
    case K_LOOT: it.on = false; audio::play(S_PICK, .8f); if (it.arg) { P.handsets++; note(touch ? "Old handset. Throw it: they go to the ringing." : "Old handset. [G] throws it: they go to the ringing."); } else { P.water++; note(touch ? "Water bottle. Tap the bottle to drink." : "Water bottle. [H] to drink."); } break;
    case K_WEAPON: it.on = false; P.has[it.arg] = true; P.weapon = it.arg; P.swing = 9; audio::play(S_CLANG, .35f); if (it.arg == W_EXT) note(touch ? "Extinguisher. Shove sprays it while it lasts." : "Extinguisher. Right mouse sprays it while it lasts."); break;
    case K_CASE: fCase = true; it.on = false; audio::play(S_PICK, 1); audio::play(S_LATCH, .5f); break;
    case K_KEY: fKey = true; it.on = false; audio::play(S_PICK, 1, 0, 1.5f); break;
    case K_REVOLVER: it.on = false; P.has[W_GUN] = true; P.weapon = W_GUN; P.ammo = 6; audio::play(S_LATCH, .6f); note("Six rounds. Every one of them will hear it."); break;
    case K_MEERA: { fMeeraFound = true; it.on = false; int i = spawn(M_MEERA, {.55f, 0, it.p.z}, -PI / 2, H_FOLLOW, R_MEERA); actors[i].maxSpeed = 3; audio::play(S_LATCH, .6f); say("Meera", "Who is it?"); say("You", "Your grandfather sent me. Stay behind me and stay quiet."); say("Meera", "They don't look up. They only listen."); break; }
    case K_CONTROLS: next(); it.on = false; break;
    case K_EXIT: if (beat_ < 90) { beat_ = 90; bt_ = 0; } break;
    case K_LOCKER: { hatch[it.arg & 15] = true; audio::play(S_SLIDE, .5f, 0, 1.3f); makeNoise(P.pos, 2.5f); int k = (it.arg * 7 + 3) % 5; if (k == 0) { P.water++; note("A sealed bottle of water."); } else if (k == 1) { P.handsets++; note("Somebody's old handset, still on."); } else if (k == 2 && P.has[W_GUN]) { P.ammo += 2; note("Two loose rounds."); } else if (k == 3 && !secretGot[4]) { secretGot[4] = true; secret("A half-finished chess game, white to move"); } else note("Mops, a bucket, bleach."); break; }
    case K_CHAIN: it.on = false; audio::play(S_CLUNK, 1); note("The chain comes away in your hand. Somebody cut the cable."); makeNoise(P.pos, 5); break;
    default: break; }
}

void Game::attack() {
    if (state_ != ST_PLAY || !shots.empty() || phoneOpen || choiceOn) return; if (P.grab >= 0) { tapGrab(); return; } if (P.hide >= 0 || P.seat >= 0) return;
    if (P.weapon == W_NONE) { shoveAct(); return; }
    if (P.weapon == W_GUN) {
        if (P.swing < .55f) return; P.swing = 0; P.swung = true; if (P.ammo <= 0) { audio::play(S_CLICK, 1); return; } P.ammo--; audio::play(S_SHOT, 1.2f); P.shake = 1; P.pitch += .05f; plat::vibrate(90); makeNoise(P.pos, 42, true); Vec3 e = P.pos + Vec3{0, P.eye, 0}, d{std::sin(P.yaw) * std::cos(P.pitch), std::sin(P.pitch), std::cos(P.yaw) * std::cos(P.pitch)};
        puff(e + d * .55f + Vec3{0, -.1f, 0}, 5, {1, .75f, .35f}, .5f, .10f, D_BLOB, .07f, 0, 1); int h = -1; float bd = 30; bool head = false; for (int i = 0; i < int(actors.size()); i++) { Actor& a = actors[i]; if (!a.zombie || a.gone || a.mind == Z_DEAD) continue; for (int k = 0; k < 3; k++) { float y = a.mind == Z_SLEEP ? .2f : k == 0 ? 1.6f : k == 1 ? 1.2f : .8f; Vec3 v = a.pos + Vec3{0, y, 0} - e; float t = dot(v, d); if (t < .2f || t > bd) continue; if (length(v - d * t) < (k ? .26f : .17f) && !T.doorBlocks(P.pos.z, a.pos.z)) { bd = t; h = i; head = k == 0; } } }
        if (h >= 0) hitZombie(h, head ? 160 : 62, P.pos, 1); return; }
    const float cd[3] = {.62f, .85f, .40f}, co[3] = {11, 17, 6}; if (P.swing < cd[P.weapon]) return; P.swing = 0; P.swung = false; P.stamina = std::max(0.f, P.stamina - co[P.weapon]); audio::play(S_SWING, .8f, 0, P.weapon == W_EXT ? .7f : 1.1f);
}
void Game::shoveAct() {
    if (state_ != ST_PLAY || !shots.empty() || P.hide >= 0 || P.seat >= 0 || phoneOpen) return; if (P.grab >= 0) { tapGrab(); return; } if (P.shove < .7f) return; P.shove = 0; Vec3 d = yawDir(P.yaw); bool spray = P.weapon == W_EXT && P.charge > 0;
    if (spray) { P.charge--; audio::play(S_SPRAY, 1); audio::play(S_SPRAY, .8f, 0, 1.2f); for (int i = 0; i < 26; i++) { Vec3 v = d * rng.range(2.4f, 5) + Vec3{rng.range(-.8f, .8f), rng.range(-.4f, .7f), rng.range(-.8f, .8f)}; parts.push_back({P.pos + Vec3{0, 1.25f, 0} + d * .4f, v, rng.range(.8f, 1.8f), 1.8f, rng.range(.15f, .4f), {.75f, .77f, .8f}, D_BLOB, .3f, 0}); } makeNoise(P.pos, 7); }
    else { if (P.stamina < 6) return; P.stamina -= 12; audio::play(S_SWING, .6f, 0, .7f); }
    for (int i = 0; i < int(actors.size()); i++) { Actor& a = actors[i]; if (!a.zombie || a.gone || a.mind == Z_DEAD || a.mind == Z_SLEEP) continue; float l = distXZ(a.pos, P.pos); Vec3 v = a.pos - P.pos; if (l < (spray ? 3.6f : 1.35f) && (l < .5f || dot(normalize({v.x, 0, v.z}), d) > .65f)) { hitZombie(i, spray ? 1 : .5f, P.pos, spray ? 2.8f : 1.05f); if (!spray) audio::play(S_THUD, .6f, 0, 1.4f); } }
}
void Game::throwHandset() { if (P.handsets <= 0 || state_ != ST_PLAY || P.hide >= 0) return; P.handsets--; Vec3 d{std::sin(P.yaw) * std::cos(P.pitch), std::sin(P.pitch) + .25f, std::cos(P.yaw) * std::cos(P.pitch)}; lures.push_back({P.pos + Vec3{0, 1.45f, 0} + d * .3f, d * 8.5f, 0, false}); audio::play(S_SWING, .5f); }
void Game::drink() { if (P.water <= 0 || state_ != ST_PLAY || P.hp >= 100) return; P.water--; P.hp = std::min(100.f, P.hp + 35); audio::play(S_GASP, .6f, 0, .8f); }
void Game::cycleWeapon() { for (int k = 1; k <= W_COUNT + 1; k++) { int w = (P.weapon + 1 + k) % (W_COUNT + 1) - 1; if (w == W_NONE || P.has[w]) { P.weapon = w; P.swing = 9; audio::play(S_PICK, .5f); return; } } }

// ---- input ----
void Game::key(int k, bool down) {
    if (k < 0 || k >= 1100) return; bool was = keys[k]; keys[k] = down; if (!down || was) return; if (k == KEY_ESC || k == KEY_BACK) { back(); return; } if (k == KEY_ENTER && (state_ == ST_MENU || state_ == ST_DEAD || state_ == ST_END)) { if (state_ == ST_MENU) { if (saved_) startAct(saveAct_); else newGame(); } else if (state_ == ST_DEAD) { if (P.dead > 1.2f) startAct(act_); } else startAct(-1); return; }
    if (state_ != ST_PLAY) return; if (k == KEY_SPACE && !shots.empty()) { skipCine(); return; }
    if (choiceOn) { if (k == '1') choose(1); if (k == '2') choose(2); return; }
    switch (k) { case 'E': if (!shots.empty()) skipCine(); else use(); break; case KEY_MOUSE1: attack(); break; case KEY_MOUSE2: case 'V': shoveAct(); break; case KEY_CTRL: case 'C': if (P.hide < 0) P.crouch = !P.crouch; break; case 'F': tbtnPress(6); break; case 'Q': cycleWeapon(); break; case 'G': throwHandset(); break; case 'H': drink(); break; case KEY_SPACE: advanceLines(); break; case 'P': phoneOpen = !phoneOpen; unread = false; break; case '1': case '2': case '3': case '4': if (P.has[k - '1']) { P.weapon = k - '1'; P.swing = 9; } break; default: break; }
}
void Game::back() { if (phoneOpen) { phoneOpen = false; return; } if (settingsOpen) { settingsOpen = false; save(); return; } if (state_ == ST_PLAY) suspend(); else if (state_ == ST_PAUSE) state_ = ST_PLAY; else if (state_ == ST_MENU) plat::quit(); }
void Game::skipCine() { if (!shots.empty() && shotT > .4f) { shots.erase(shots.begin()); shotT = 0; } }
void Game::advanceLines() { if (!lines.empty() && lineT > .25f) { lines.pop_front(); lineT = 0; } }
void Game::choose(int i) { if (choiceOn) { choiceOn = false; choicePick = i; } }

void Game::tbtnPress(int k) {
    switch (k) { case 0: use(); break; case 1: attack(); break; case 2: shoveAct(); break; case 3: if (P.hide < 0) P.crouch = !P.crouch; break; case 4: runHeld = !runHeld; if (runHeld) P.crouch = false; break; case 5: phoneOpen = !phoneOpen; unread = false; break;
    case 6: if (P.battery > 0) { P.torch = !P.torch; audio::play(S_CLICK, .7f); } break; case 7: cycleWeapon(); break; case 8: suspend(); break; case 9: drink(); break; case 10: throwHandset(); break; default: break; }
}

void Game::pointer(int id, float x, float y, int ph) {
    Ptr* p = nullptr; for (auto& q : ptr) if (q.id == id) p = &q;
    if (ph == 0) {
        if (!p) for (auto& q : ptr) if (q.id < 0) { p = &q; break; } if (!p) return; *p = Ptr(); p->id = id; p->x = p->sx = x; p->y = p->sy = y; p->t = time; p->role = 3;
        if (state_ != ST_PLAY || phoneOpen || choiceOn) return;
        if (touch) { for (auto& b : tbtn) if (b.on && (x - b.x) * (x - b.x) + (y - b.y) * (y - b.y) < b.r * b.r * 1.3f) { p->role = 4; tbtnPress(b.k); return; } if (!shots.empty()) return; if (x < W * .42f && y > H * .25f) { p->role = 1; joyX = x; joyY = y; return; } }
        p->role = 2; return;
    }
    if (!p) return; float dx = x - p->x, dy = y - p->y; p->x = x; p->y = y;
    if (p->role == 2) applyLook(dx * (touch ? 1.15f : 1) * 720.f / H, dy * (touch ? 1.15f : 1) * 720.f / H);
    if (p->role == 1) { float r = 78 * ui, vx = (x - joyX) / r, vy = (y - joyY) / r, l = std::sqrt(vx * vx + vy * vy); if (l > 1) { vx /= l; vy /= l; if (l > 1.6f) { joyX = x - vx * r * 1.6f; joyY = y - vy * r * 1.6f; } } axisX = std::fabs(vx) < .12f ? 0 : vx; axisY = std::fabs(vy) < .12f ? 0 : -vy; if (ph != 2 && l > 1.35f && vy < -.7f && P.stamina > 30) runHeld = true; }
    if (ph == 2) { if (p->role == 1) { axisX = axisY = 0; runHeld = false; } if (p->role == 3 && std::fabs(x - p->sx) + std::fabs(y - p->sy) < 26 * ui) { tapX = x; tapY = y; tapped = true; if (state_ == ST_PLAY && !phoneOpen && !choiceOn && !shots.empty()) { skipCine(); tapped = false; } } p->id = -1; }
}
