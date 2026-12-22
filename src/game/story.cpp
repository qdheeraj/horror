// The night, in order. Each act sets the stage in startAct() and is driven beat by beat in story().
#include "game.h"
#include "../platform/platform.h"
#include <algorithm>
#include <cstdio>

static float cz(int c) { return Train::coachZ(c); }
static const float CRUISE = 22.f;

void Game::say(const char* who, const char* text, float d) { if (d <= 0) d = 1.3f + .052f * float(strlen(text)); if (lines.empty()) lineT = 0; lines.push_back({who, text, d}); }
void Game::goal(const char* t, bool m, Vec3 at) { if (objective != t) audio::play(S_PICK, .3f, 0, .6f); objective = t; markerOn = m; marker = at; }
void Game::cine(std::initializer_list<Shot> s) { shots.assign(s.begin(), s.end()); shotT = 0; axisX = axisY = 0; runHeld = false; }
void Game::roar() { for (auto& a : actors) if (a.zombie && !a.gone && a.mind != Z_DEAD) { audio::playAt(S_ZSCREAM, a.pos, 1.2f, .9f); break; } }

void Game::newGame() {
    fMeeraFound = fMeeraSafe = fKey = fCase = fWorkerKept = fTicket = fCab = false; secrets = kills = 0; clock = 0; alive = 0; for (bool& b : secretGot) b = false; P = Player(); msgs.clear(); T.reset(); for (bool& h : hatch) h = false; startAct(0);
}

void Game::save() {
    char b[400]; Player& p = P; int hs = (p.has[0] ? 1 : 0) | (p.has[1] ? 2 : 0) | (p.has[2] ? 4 : 0) | (p.has[3] ? 8 : 0), fl = fMeeraFound | fMeeraSafe << 1 | fKey << 2 | fCase << 3 | fWorkerKept << 4 | fTicket << 5, sc = 0; for (int i = 0; i < 8; i++) sc |= secretGot[i] << i;
    snprintf(b, sizeof b, "TA1 %d %.0f %.0f %d %d %d %d %d %d %d %d %d %d %.0f %d %.2f %.2f %d %d %d", act_ >= 0 && act_ <= 7 && state_ != ST_END && saved_ ? saveAct_ : -1, p.hp, p.battery, hs, p.weapon, p.ammo, p.charge, p.water, p.handsets, fl, secrets, kills, alive, clock, sc, set.look, set.volume, set.quality, set.invert ? 1 : 0, set.bob ? 1 : 0); plat::storeSave(b);
}
void Game::load() {
    std::string s = plat::loadSave(); int act, hs, w, am, ch, wa, ha, fl, se, ki, al, sc, q, inv, bob; float hp, bat, cl, lk, vo;
    if (sscanf(s.c_str(), "TA1 %d %f %f %d %d %d %d %d %d %d %d %d %d %f %d %f %f %d %d %d", &act, &hp, &bat, &hs, &w, &am, &ch, &wa, &ha, &fl, &se, &ki, &al, &cl, &sc, &lk, &vo, &q, &inv, &bob) != 20) return;
    set.look = clampf(lk, .2f, 3); set.volume = clampf(vo, 0, 1); set.quality = q < 0 ? 0 : q > 2 ? 2 : q; set.invert = inv; set.bob = bob; if (act < 0 || act > 7) return;
    P.hp = clampf(hp, 40, 100); P.battery = clampf(bat, 25, 100); for (int i = 0; i < 4; i++) P.has[i] = hs >> i & 1; P.weapon = w >= -1 && w < 4 && (w < 0 || P.has[w]) ? w : -1; P.ammo = am; P.charge = ch; P.water = wa; P.handsets = ha;
    fMeeraFound = fl & 1; fMeeraSafe = fl >> 1 & 1; fKey = fl >> 2 & 1; fCase = fl >> 3 & 1; fWorkerKept = fl >> 4 & 1; fTicket = fl >> 5 & 1; secrets = se; kills = ki; alive = al; clock = cl; for (int i = 0; i < 8; i++) secretGot[i] = sc >> i & 1; saveAct_ = act; saved_ = true;
}

void Game::survivorsTo(int c) {     // a few people cowering where they will be in nobody's way
    const int m[] = {M_PRIYA, M_ARUN, M_KAMLA, M_SALIM}; float z = cz(c);
    if (c == C_ENGINE) { for (int i = 0; i < 3; i++) spawn(m[i], {-1.2f + i * .5f, 0, z + 14.6f + (i % 2) * .5f}, PI, H_COWER); return; }
    for (int i = 0; i < 4; i++) { int bay = 1 + i * 2; spawn(m[i], {-.6f - .3f * (i % 2), 0, z + BAY0 + (bay + .5f) * BAY_LEN}, PI / 2, H_COWER); }
}

void Game::startAct(int a) {
    static Player cp; static struct { bool mf, ms, k, c, w; int al, ki; } cf{}; bool retry = state_ == ST_DEAD && a == act_;
    if (state_ == ST_MENU && a > 0) retry = false;
    if (retry) { cp.silent = P.silent; P = cp; P.hp = std::max(P.hp, 70.f); P.battery = std::max(P.battery, 40.f); fMeeraFound = cf.mf; fMeeraSafe = cf.ms; fKey = cf.k; fCase = cf.c; fWorkerKept = cf.w; alive = cf.al; kills = cf.ki; }
    else { P.hide = P.seat = P.grab = -1; P.hurt = P.shake = 0; cp = P; cf = {fMeeraFound, fMeeraSafe, fKey, fCase, fWorkerKept, alive, kills}; }
    P.hide = P.seat = P.grab = -1; P.vel = {}; P.crouch = false; P.pitch = 0; P.swing = P.shove = 9; P.dead = 0; P.stamina = 100; P.torch = a >= 4 && a < 7 && P.torch;
    act_ = a; beat_ = 0; bt_ = act_t = 0; actors.clear(); lines.clear(); shots.clear(); parts.clear(); stains.clear(); lures.clear(); ringing = 0; danceT = 0; phoneOpen = choiceOn = false; markerOn = false; midAt = 1e9f; ghost = false; holdLeft = waveT = 0; toastT = 0; fade = 0; fadeTo = 1; cardT = 0; objective.clear();
    if (a > 0) { std::vector<bool> keep; for (auto& i : T.items) keep.push_back(i.on); bool same = keep.size() > 40; T.reset(); if (same && !retry) for (size_t i = 0; i < T.items.size() && i < keep.size(); i++) T.items[i].on = keep[i]; } else T.reset();
    for (auto& i : T.items) { if (i.kind == K_WEAPON && P.has[i.arg]) i.on = false; if (i.kind == K_REVOLVER && P.has[W_GUN]) i.on = false; if (i.kind == K_KEY) i.on = !fKey; if (i.kind == K_CASE) i.on = !fCase; if (i.kind == K_MEERA) i.on = !fMeeraFound || (retry && !fMeeraSafe); }
    if (a == 4 && fMeeraFound && !fMeeraSafe) fMeeraFound = false;
    auto card = [&](const char* x, const char* y) { cardA = x; cardB = y; cardT = 4.5f; }; state_ = ST_PLAY; stationAt = -1e6f; speed = targetSpeed = CRUISE; auto L = [&](int c, LampState s) { T.lamp[c] = s; };

    switch (a) {
    case -1:
        state_ = ST_MENU; L(C_S4, LAMP_FLICKER); L(C_GUARD, LAMP_RED); P.pos = {.62f, 0, cz(C_S4) + 16.6f}; P.yaw = PI; P.eye = 1.42f; { int z = spawnZ(M_TTE_Z, {.65f, 0, cz(C_S4) + 9.2f}, 0, Z_IDLE); actors[z].t = -1e6f; z = spawnZ(M_PRIYA_Z, {.55f, 0, cz(C_S4) + 4.6f}, .3f, Z_IDLE); actors[z].t = -1e6f; actors[z].seed = .2f; } T.door[0].want = true; T.door[0].open = 1; stains.push_back({{.6f, .007f, cz(C_S4) + 11.f}, {.7f, 0, 0}, {0, 0, .7f}, D_POOL, 1}); tension = .5f; break;
    case 0: {
        saved_ = false; card("RANIPUR", "22:04   PLATFORM 3"); speed = targetSpeed = 0; dist = 0; stationAt = 0; station2 = false; T.extDoor = 1; P.pos = {-5.4f, 0, 46.f}; P.yaw = -.45f; T.items.push_back({K_COUNTER, C_S3, {-9.35f, 1.15f, 53.f}});
        spawn(M_SALIM, {-10.25f, 0, 53.f}, PI / 2, H_STAND, R_CLERK); const int m[] = {M_ARUN, M_PRIYA, M_KAMLA, M_WORKER, M_SALIM, M_PRIYA, M_ARUN}; Rng r; r.s = 4242; for (int i = 0; i < 9; i++) { int k = spawn(m[i % 7], {r.range(-8.4f, -3.2f), 0, 50 + i * 5.2f + r.range(-1.5f, 1.5f)}, r.range(-3, 3), H_STAND); if (i % 3 == 0) setAnim(actors[k], A_TALK); }
        spawn(M_WORKER, {-3.0f, 0, 17.f}, 1.2f, H_STAND); sitCrowd(C_S2, 8, 99, 1); sitCrowd(C_S3, 6, 41); goal("Buy a ticket at the booking window", true, {-9.4f, 1.3f, 53.f}); spawn(M_DADAJI, {-.72f, 0, Train::bayZ(C_S2, 1) + BAY_LEN * .5f - .27f}, PI, H_SIT, R_DADAJI); break; }
    case 1: {
        T.extDoor = 1; speed = 0; targetSpeed = CRUISE; dist = 0; stationAt = 0; station2 = false; sitCrowd(C_S2, 9, 99, 1); sitCrowd(C_S3, 6, 41); sitCrowd(C_B1, 5, 17); spawn(M_DADAJI, {-.72f, 0, Train::bayZ(C_S2, 1) + BAY_LEN * .5f - .27f}, PI, H_SIT, R_DADAJI);
        spawn(M_TTE, {.65f, 0, cz(C_S2) + 17.4f}, PI, H_STAND, R_TTE); P.seat = 2; P.pos = {-.55f, 0, Train::bayZ(C_S2, 1) - BAY_LEN * .5f + .28f}; P.yaw = 0; objective.clear(); break; }
    case 2: {
        card("KILOMETRE 61", "23:19"); L(C_S3, LAMP_FLICKER); L(C_S4, LAMP_OFF); L(C_GUARD, LAMP_RED); sitCrowd(C_S2, 6, 99, 1); for (auto& h : actors) h.mind = H_SIT; sitCrowd(C_S3, 5, 41); spawn(M_DADAJI, {-.3f, 0, Train::bayZ(C_S2, 1)}, PI / 2, H_STAND, R_DADAJI); spawn(M_TTE, {.55f, 0, cz(C_S2) + 11.f}, PI, H_STAND, R_TTE);
        int w = spawn(M_WORKER, {.65f, 0, cz(C_S3) + 6.f}, 0, H_WALK, R_WORKER); actors[w].goal = {.65f, 0, cz(C_S2) + 3.f}; P.pos = {.62f, 0, cz(C_S2) + 5.6f}; P.yaw = PI; T.door[2].want = true; T.door[2].open = 1; T.door[1].want = true; T.door[1].open = 1; T.door[2].hp = 420; T.door[3].hp = 1000; tension = .5f;
        const int z[] = {M_ARUN_Z, M_TTE_Z, M_KAMLA_Z, M_PRIYA_Z}; for (int i = 0; i < 4; i++) { int k = spawnZ(z[i], {.65f, 0, cz(C_S3) + 1.6f - i * 1.5f}, 0, Z_SEARCH); actors[k].goal = {.65f, 0, cz(C_S2) + 6}; actors[k].t = 0; } break; }
    case 3: case 4: {
        if (a == 3) card("PANTRY CAR", "23:51"); else if (retry) card("GOING BACK", ""); L(C_S2, LAMP_FLICKER); L(C_S3, LAMP_FLICKER); L(C_S4, LAMP_OFF); L(C_GUARD, LAMP_RED); for (int j = 0; j < 3; j++) T.door[j].hp = 1000; T.door[2].broken = true; T.door[2].open = 1; T.door[1].want = true; T.door[1].open = 1; T.door[3].latched = true; T.door[3].hp = 1000; T.door[4].want = true; T.door[4].open = 1;
        P.pos = {.65f, 0, cz(C_PANTRY) + 6.f}; P.yaw = 0; spawn(M_TTE, {.42f, 0, cz(C_PANTRY) + 8.9f}, PI, H_STAND, R_TTE); spawn(M_DADAJI, {.75f, 0, cz(C_PANTRY) + 10.4f}, PI, H_STAND, R_DADAJI); if (fWorkerKept) spawn(M_WORKER, {-.68f, 0, cz(C_PANTRY) + 12.f}, PI / 2, H_COWER, R_WORKER); survivorsTo(C_B1); if (fMeeraSafe) spawn(M_MEERA, {-.68f, 0, cz(C_PANTRY) + 10.f}, PI / 2, H_COWER, R_MEERA);
        auto z = [&](int m, int c, float l, Mind md, float x = .65f, float y = 0) { int k = spawnZ(m, {x, 0, cz(c) + l}, y, md); actors[k].t = actors[k].seed * 4; }; z(M_ARUN_Z, C_S2, 7.f, Z_IDLE); z(M_KAMLA_Z, C_S2, 14.5f, Z_WANDER, .65f, PI); actors.back().goal = {AISLE_X, 0, cz(C_S2) + 10};
        z(M_TTE_Z, C_S3, 5.f, Z_IDLE); z(M_PRIYA_Z, C_S3, 11.f, Z_WANDER); actors.back().goal = {AISLE_X, 0, cz(C_S3) + 6}; z(M_DADAJI_Z, C_S3, 14.6f, Z_SLEEP, .6f); z(M_WORKER_Z, C_S4, 4.4f, Z_SLEEP, .7f); z(M_SALIM_Z, C_S4, 12.f, Z_IDLE, .65f, PI); z(M_PRIYA_Z, C_S4, 16.f, Z_SLEEP, .55f); z(M_ARUN_Z, C_GUARD, 8.2f, Z_SLEEP, .3f); z(M_KAMLA_Z, C_GUARD, 11.6f, Z_SLEEP, .5f); z(M_TTE_Z, C_GUARD, 14.2f, Z_SLEEP, -.2f); z(M_WORKER_Z, C_GUARD, 5.4f, Z_SLEEP, .2f); z(M_DADAJI_Z, C_GUARD, 16.8f, Z_SLEEP, .4f);
        for (float zz : {cz(C_S2) + 6.f, cz(C_S2) + 13.f, cz(C_S3) + 4.f, cz(C_S3) + 9.f, cz(C_S3) + 15.f, cz(C_S4) + 5.f, cz(C_S4) + 13.f}) stains.push_back({{.55f, .007f, zz}, {.6f, 0, .1f}, {-.1f, 0, .6f}, D_POOL, 1}); stains.push_back({{.302f, 1.2f, cz(C_S3) + BAY0 + BAY_LEN * 3 - .1f}, {0, 0, .01f}, {0, .01f, 0}, D_HAND, 1});
        tension = .3f; if (a == 4) { goal("Get back to the guard's van", false); T.door[3].latched = false; } break; }
    case 5: card("ENGINE", "00:47"); for (int c : {C_S2, C_S3}) L(c, LAMP_FLICKER); L(C_S4, LAMP_OFF); L(C_GUARD, LAMP_RED); L(C_ENGINE, LAMP_FLICKER); P.pos = {.0f, 0, cz(C_ENGINE) + .6f}; P.yaw = 0; T.door[5].want = true; T.door[5].open = 1; T.door[4].latched = true; T.door[4].hp = 1000; { int d = spawnZ(M_WORKER_Z, {0.f, 0, cz(C_ENGINE) + 17.4f}, 0, Z_IDLE); actors[d].role = R_DRIVER; actors[d].t = -1e6f; actors[d].maxSpeed = 1.7f; } survivorsTo(C_B1); goal("Reach the driver's cab", true, {.2f, 1.2f, cz(C_ENGINE) + 17.f}); break;
    case 6: card("DISTANT SIGNAL", "01:09"); L(C_B1, LAMP_FLICKER); L(C_ENGINE, LAMP_RED); P.pos = {.65f, 0, cz(C_ENGINE) + 9.f}; P.yaw = PI; T.door[5].want = true; T.door[5].open = 1; T.door[5].hp = 640; T.door[4].broken = true; T.door[4].open = 1; survivorsTo(C_ENGINE); spawn(M_TTE, {-.6f, 0, cz(C_ENGINE) + 15.8f}, 0, H_STAND, R_TTE); spawn(M_DADAJI, {-.2f, 0, cz(C_ENGINE) + 16.2f}, PI, H_COWER, R_DADAJI); if (fMeeraSafe) spawn(M_MEERA, {.25f, 0, cz(C_ENGINE) + 16.3f}, PI, H_COWER, R_MEERA); holdLeft = 100; waveT = 3; goal("Latch the engine door. Hold until Ashapur", true, {0, 1.1f, Train::doorZ(5)}); tension = .9f; break;
    case 7: card("ASHAPUR JN", "01:21   PLATFORM 1"); speed = targetSpeed = 0; dist = 0; stationAt = 0; station2 = true; T.extDoor = 1; for (auto& d : T.door) { d.want = true; d.open = 1; d.latched = false; } for (int c = 0; c < COACHES; c++) L(c, c == C_ENGINE ? LAMP_ON : LAMP_FLICKER); P.pos = {-2.6f, 0, cz(C_B1) + 18.8f}; P.yaw = PI + .35f; T.items.push_back({K_EXIT, C_S3, {-9.4f, 1.2f, 44.f}}); goal("Run for the station gate", true, {-9.4f, 1.6f, 44.f});
        { const int m[] = {M_PRIYA, M_ARUN, M_KAMLA}; for (int i = 0; i < 3; i++) { int k = spawn(m[i], {-4.f - i * .9f, 0, cz(C_B1) + 14.f - i * 2}, PI, H_FLEE); actors[k].goal = {-8.8f + i * .6f, 0, 42.f + i}; actors[k].maxSpeed = 3.4f; } int k = spawn(M_DADAJI, {-5.f, 0, cz(C_B1) + 8.f}, PI, H_FLEE, R_DADAJI); actors[k].goal = {-7.f, 0, 41.f}; actors[k].maxSpeed = 2.9f; if (fMeeraSafe) { k = spawn(M_MEERA, {-5.6f, 0, cz(C_B1) + 8.f}, PI, H_FLEE, R_MEERA); actors[k].goal = {-6.4f, 0, 41.6f}; actors[k].maxSpeed = 2.9f; } k = spawn(M_TTE, {-3.4f, 0, cz(C_B1) + 11.f}, PI, H_FLEE, R_TTE); actors[k].goal = {-7.8f, 0, 40.4f}; actors[k].maxSpeed = 3.2f; } tension = 1; break;
    }
    if (a >= 1 && a <= 7) { saveAct_ = a; saved_ = true; save(); } if (a < 1) shots.clear();
}

void Game::story(float dt) {
    if (state_ != ST_PLAY) { if (state_ == ST_MENU) { murmur = 0; } return; }
    int pc = Train::coachAt(P.pos.z); float wantT = .15f, wantM = 0; int hunting = 0; for (auto& a : actors) if (a.zombie && !a.gone && a.mind == Z_HUNT && a.prey != -3 && distXZ(a.pos, P.pos) < 12) hunting++;
    bool quiet = lines.empty() && shots.empty(); auto at = [&](float t) { return bt_ >= t && bt_ - dt < t; };
    switch (act_) {
    case 0:
        wantM = .8f; wantT = 0; if (at(2.2f) && beat_ == 0) audio::play(S_CHIME, .5f); if (beat_ == 0 && at(5.8f)) say("Platform speaker", "Train one four zero three three, Night Mail to Ashapur, is on platform three.");
        if (P.seat == 2 && P.pos.x > -1.6f) { startAct(1); return; } break;
    case 1: {
        wantM = beat_ < 6 ? .75f : .45f; wantT = beat_ >= 6 ? .35f : .03f; Actor* tte = byRole(R_TTE); T.extDoor = moveTo(T.extDoor, 0, dt * .7f);
        if (beat_ == 0) { cine({{{-8.6f, 1.4f, cz(C_ENGINE) + 24}, {-7.4f, 1.6f, cz(C_ENGINE) + 21}, {-1, 1.6f, cz(C_ENGINE) + 8}, {-1, 1.6f, cz(C_B1) + 10}, 5.f, true, 50}, {{-6.5f, 1.5f, cz(C_S2) - 7}, {-6.f, 1.5f, cz(C_S2) - 2}, {-1.6f, 1.2f, cz(C_S2) + 9}, {-1.6f, 1.2f, cz(C_S2) + 20}, 4.6f, true, 44}}); audio::play(S_HORN, .7f); audio::play(S_CLUNK, .6f); next(); }
        else if (beat_ == 1) { if (at(4.8f)) audio::play(S_CLUNK, .8f, 0, .8f); if (shots.empty()) { say("Old man", "Ashapur? Then we have the whole night, beta."); say("Old man", "My granddaughter is one coach back. No two seats together. Meera. Eight years old and scared of nothing."); goal("Your seat. A long night ahead"); next(); } }
        else if (beat_ == 2) { if (tte && bt_ > 4) { tte->mind = H_WALK; tte->goal = {.56f, 0, Train::bayZ(C_S2, 1)}; } if (tte && distXZ(tte->pos, tte->goal) < .4f && bt_ > 5 && quiet) { tte->wantYaw = -PI / 2; say("Ticket examiner", "Ticket."); goal(touch ? "Show your ticket" : "Show your ticket  [E]"); next(); } }
        else if (beat_ == 3) { if (tte) tte->wantYaw = -PI / 2; if (bt_ > 14) next(); }
        else if (beat_ == 4) { if (at(dt)) {} if (bt_ - dt <= 0) { say("Ticket examiner", "Thirteen. Hm. Nobody ever takes thirteen."); goal("Your seat. A long night ahead"); audio::play(S_PICK, .5f); } if (tte && bt_ > 3.5f) { tte->mind = H_WALK; tte->goal = {.65f, 0, cz(C_S3) + 16.f}; T.door[2].want = true; } if (at(9)) { audio::play(S_BUZZ, .7f); plat::vibrate(180); msgs.push_back("Didi: reached the train? call when you cross Suraj Tal. ma made kheer"); unread = true; toast = touch ? "New message" : "New message   [P] phone"; toastT = 5; midAt = dist + 260; } if (bt_ > 17) next(); }
        else if (beat_ == 5) { if (at(7)) { audio::play(S_THUD, .35f, .2f, .8f, .8f); } if (at(9)) T.lamp[C_S2] = LAMP_FLICKER; if (at(9.5f)) audio::play(S_SCREAM, .30f, .1f, .95f, .85f); if (at(11)) T.lamp[C_S2] = LAMP_ON; if (at(12.5f)) { say("Old man", "Did you hear that?"); goal("Find out what that was. Rear end of the coach", true, {0, 1.1f, Train::doorZ(2)}); next(); } }
        else if (beat_ == 6) { if (at(8)) { audio::play(S_SCREAM_M, .4f, -.1f, 1, .7f); audio::play(S_BANG, .3f, 0, .8f, .8f); } if (at(14)) { T.lamp[C_S2] = LAMP_FLICKER; audio::play(S_SCREAM, .5f, 0, 1.1f, .6f); } if (bt_ > 24 || (bt_ > 3 && P.pos.z < cz(C_S2) + 3.2f)) { startAct(2); return; } } break; }
    case 2: {
        wantT = .8f; wantM = beat_ < 3 ? .5f : .2f; Actor* w = byRole(R_WORKER); Actor* tte = byRole(R_TTE);
        if (beat_ == 0) { cine({{{.62f, 1.75f, cz(C_S3) + 15.5f}, {.62f, 1.5f, cz(C_S3) + 17.5f}, {.6f, 1.1f, cz(C_S3) + 4}, {.6f, 1.2f, cz(C_S3) + 9}, 3.4f, false, 46}, {{.95f, 1.9f, cz(C_S2) + 6.4f}, {.75f, 1.6f, cz(C_S2) + 5.6f}, {.0f, 1.2f, cz(C_S2) - .5f}, {.0f, 1.2f, cz(C_S2) - .5f}, 3.2f, false, 56}}); audio::play(S_STING, .7f); audio::play(S_SCREAM_M, .7f); for (auto& h : actors) if (!h.zombie && Train::coachAt(h.pos.z) == C_S3 && h.role == R_NONE) { h.mind = H_FLEE; int b = 1 + int(h.seed * 6); h.goal = {-.4f, 0, Train::bayZ(C_B1, b)}; h.t = 0; } if (w) { w->maxSpeed = 3.6f; w->mind = H_FLEE; } next(); }
        else if (beat_ == 1) { if (shots.empty()) { if (w) { w->pos = {.75f, 0, cz(C_S2) + 3.2f}; w->mind = H_STAND; w->wantYaw = 0; setAnim(*w, A_PLEAD); } say("Porter", "Shut it! SHUT THE DOOR!"); say("Porter", "It started in the last coach. They bite, and then they get up again. They are coming through door by door."); goal("Latch the door to S3", true, {0, 1.1f, Train::doorZ(2)}); audio::play(S_SCREAM, .8f, 0, 1.05f, .2f); next(); } }
        else if (beat_ == 2) { if (T.door[2].latched || bt_ > 30 || T.door[2].broken) { next(); goal("Find something to fight with", true, {1.0f, .9f, cz(C_S2) + 19.2f}); } }
        else if (beat_ == 3) { if (at(3.5f) && w && !w->zombie && w->mind != H_DOWN) { say("Ticket examiner", "He's bleeding. Look at his arm."); choiceA = "Keep him with us"; choiceB = "Lock him in the toilet"; choiceOn = true; choicePick = 0; audio::play(S_CLICK, .5f); }
            if (choicePick) { fWorkerKept = choicePick == 1; if (w) { if (fWorkerKept) { say("Porter", "God bless you. It's only a scratch."); w->mind = H_FLEE; w->goal = {-.68f, 0, cz(C_PANTRY) + 12.f}; } else { say("Porter", "No. No, please. Not in there."); w->gone = true; audio::play(S_LATCH, 1); } } choicePick = 0; }
            if (choiceOn && bt_ > 16) { choiceOn = false; choicePick = 1; }
            if (at(6)) for (auto& h : actors) if (!h.zombie && !h.gone && h.role != R_WORKER && h.role != R_TTE && h.mind != H_DOWN) { h.mind = H_FLEE; h.goal = {-.4f, 0, Train::bayZ(C_B1, 1 + int(h.seed * 6))}; h.t = 0; if (h.role == R_DADAJI) h.goal = {.75f, 0, cz(C_PANTRY) + 10.4f}; }
            if (P.weapon != W_NONE && markerOn) goal("Hold the coach. That door won't last"); if (T.door[2].broken || (!T.door[2].latched && bt_ > 5) || bt_ > 45) { if (!T.door[2].broken && bt_ > 45) { T.door[2].broken = true; audio::playAt(S_CRASH, {0, 1, Train::doorZ(2)}, 1.6f); P.shake = 1; } say("Ticket examiner", "It's gone! Pantry car, everybody, MOVE!"); if (tte) { tte->mind = H_FLEE; tte->maxSpeed = 3.2f; tte->goal = {.42f, 0, cz(C_PANTRY) + 8.9f}; } goal("Get to the pantry car and latch the door behind you", true, {0, 1.1f, Train::doorZ(3)}); roar(); next(); } }
        else if (beat_ == 4) { if (pc >= C_PANTRY && T.door[3].latched && countZ(C_PANTRY, C_ENGINE) == 0) { goal("Safe, for a minute"); next(); } }
        else if (beat_ == 5) { fadeTo = bt_ > 2.5f ? 0 : 1; if (bt_ > 4) { alive = 0; for (auto& h : actors) if (!h.zombie && !h.gone && h.mind != H_DOWN) alive++; P.hp = std::max(P.hp, 65.f); startAct(3); return; } } break; }
    case 3: {
        wantM = .25f; wantT = .15f;
        if (beat_ == 0 && bt_ > 2.5f) { Actor* t = byRole(R_TTE); if (t) setAnim(*t, A_TALK); say("Ticket examiner", "I have rung the driver eleven times. The engine door is locked and he does not answer."); say("Ticket examiner", "The guard has the other key. The guard is in the last coach."); say("Old man", "Meera is in S3. She will be hiding, she is clever. Please. I cannot run."); goal("Listen"); next(); }
        else if (beat_ == 1 && quiet && bt_ > 1) { ringing = 5.2f; msgs.push_back("Missed call: Ashapur Control"); unread = true; goal(touch ? "Answer the phone" : "Answer the phone  [P]"); next(); }
        else if (beat_ == 2) { if (phoneOpen || bt_ > 7) { ringing = 0; phoneOpen = false; say("Ashapur Control", "Night Mail, Ashapur Control. You have run two red signals. Who is this?"); say("You", "A passenger. People are dying back here."); say("Ashapur Control", "Then listen. If nobody answers from the cab, I have to turn you into the sand siding at full speed. That is the rule."); say("Ashapur Control", "Get into that cab. You have about one hour."); next(); } }
        else if (beat_ == 3 && quiet) { if (Actor* t = byRole(R_TTE)) setAnim(*t, A_IDLE); say("Ticket examiner", "They follow noise. Walk, don't run. And put your phone on silent."); msgs.push_back("Note to self: they hear the phone. Silent mode."); goal("Go back: find Meera, get the guard's key", true, {0, 1.1f, Train::doorZ(3)}); next(); }
        else if (beat_ == 4) { if (T.door[3].open > .8f) { act_ = 4; beat_ = 0; bt_ = 0; saveAct_ = 4; saved_ = true; save(); } } break; }
    case 4: {
        wantT = pc <= C_S4 ? .55f : pc <= C_S2 ? .4f : .15f; Actor* m = byRole(R_MEERA);
        if (fMeeraFound && !fMeeraSafe && !m) { die(); return; }
        if (fMeeraFound && !fMeeraSafe && m && pc >= C_PANTRY && Train::coachAt(m->pos.z) >= C_PANTRY) { fMeeraSafe = true; alive++; m->mind = H_COWER; m->goal = m->pos = {-.68f, 0, cz(C_PANTRY) + 10.f}; say("Old man", "Meera! My brave girl."); say("Meera", "The guard's room is behind the boxes, uncle. The key is on his desk."); }
        std::string g; bool mk = false; Vec3 mp; if (!fKey) { if (!fMeeraFound) { g = "Find Meera in S3. Get the engine key and the sample case from the last coach"; mk = pc >= C_S3; mp = {.2f, 1.1f, cz(C_S3) + COACH_LEN - 1.64f}; } else if (!fMeeraSafe) { g = "Take Meera to the pantry car, or keep going with her"; mk = true; mp = {0, 1.1f, Train::doorZ(3)}; } else g = "Get the engine key and the sample case from the last coach"; if (pc == C_GUARD) { mk = true; mp = {-1.2f, .9f, cz(C_GUARD) + 2.9f}; } }
        else if (!fCase && pc == C_GUARD) { g = "The sample case, in the cage"; mk = true; mp = {-1.25f, .8f, cz(C_GUARD) + 10.8f}; } else if (fMeeraFound && !fMeeraSafe) { g = "Get Meera to the pantry car"; mk = true; mp = {0, 1.1f, Train::doorZ(3)}; } else { g = "Unlock the engine, at the front of B1"; mk = true; mp = {0, 1.1f, Train::doorZ(5)}; } goal(g.c_str(), mk, mp);
        if (pc == C_S4 && !ghostDone) { ghostDone = true; ghost = true; ghostZ = 300; audio::play(S_HORN, .45f, -.3f, 1.25f, .5f); }
        if (pc == C_GUARD && beat_ == 0) { say("You", "It's cold in here. Colder than outside."); if (fWorkerKept) { if (Actor* w = byRole(R_WORKER)) { w->zombie = true; w->model = M_WORKER_Z; w->hp = 110; w->mind = Z_EAT; w->t = -1e6f; w->pos = {.6f, 0, cz(C_PANTRY) + 12.5f}; w->maxSpeed = 2.2f; alive = std::max(1, alive - 3); stains.push_back({{.55f, .007f, cz(C_PANTRY) + 12.f}, {.8f, 0, 0}, {0, 0, .8f}, D_POOL, 1}); } if (Actor* t = byRole(R_TTE)) t->pos = {-.5f, 0, Train::bayZ(C_B1, 6)}; if (Actor* t = byRole(R_DADAJI)) t->pos = {-.5f, 0, Train::bayZ(C_B1, 5)}; } next(); }
        if (beat_ == 1 && fKey && (fCase || bt_ > 90)) { ringing = 5.4f; msgs.push_back(P.silent ? "Didi: why aren't you picking up??" : "Missed call: Didi"); unread = true; say("You", P.silent ? "Silent. Thank god." : "Not now. Not NOW."); next(); }
        if (beat_ == 2 && at(4.2f)) { int n = 0; for (auto& a : actors) if (a.zombie && a.mind == Z_SLEEP && Train::coachAt(a.pos.z) == C_GUARD) { if (P.silent && n >= 2) break; a.mind = Z_RISE; a.t = -.35f * n; n++; } audio::play(S_STING, .7f); goal("RUN", false); next(); }
        if (T.door[5].open > .7f) { fadeTo = 0; if (fade <= .02f) { fadeTo = 1; if (fMeeraFound && !fMeeraSafe && m && Train::coachAt(m->pos.z) >= C_PANTRY) { fMeeraSafe = true; alive++; } startAct(5); return; } } break; }
    case 5:
        wantT = .5f; if (beat_ == 0) { Actor* d = byRole(R_DRIVER); if (d && d->mind == Z_IDLE && P.pos.z > cz(C_ENGINE) + 14.2f && at(bt_)) { d->mind = Z_HUNT; d->prey = -1; d->t = 0; audio::play(S_STING, .8f); audio::playAt(S_ZSCREAM, d->pos, 1.2f, .8f); } if (!d || d->mind == Z_DEAD) { say("You", "The driver. The train has been driving itself."); goal("Answer the radio", true, {.55f, 1.05f, cz(C_ENGINE) + 18.35f}); next(); } }
        else if (beat_ == 2) { fCab = true; cine({{{-1.f, 1.7f, cz(C_ENGINE) + 16.6f}, {-.6f, 1.6f, cz(C_ENGINE) + 17.4f}, {.3f, 1.2f, cz(C_ENGINE) + 24}, {.1f, 1.1f, cz(C_ENGINE) + 24}, 7.f, false, 58}}); say("You", "Control, this is the Night Mail. I am in the cab."); say("Ashapur Control", "Night Mail. Good. Signal is green, platform one. There are soldiers here."); say("Ashapur Control", "Do not let anything through that engine door. Not until you stop."); audio::play(S_HORN, .7f); next(); }
        else if (beat_ == 3 && quiet) { fadeTo = 0; if (fade <= .02f) { fadeTo = 1; startAct(6); return; } } break;
    case 6: {
        wantT = 1; holdLeft -= dt; waveT -= dt; int n = countZ(C_PANTRY, C_ENGINE); if (waveT <= 0 && n < 5 && holdLeft > 16) { waveT = rng.range(5, 9); const int z[] = {M_ARUN_Z, M_PRIYA_Z, M_SALIM_Z, M_KAMLA_Z, M_TTE_Z, M_WORKER_Z, M_DADAJI_Z}; int k = spawnZ(z[rng.i(7)], {.65f, 0, cz(C_B1) + rng.range(1.5f, 5)}, 0, Z_SEARCH); actors[k].maxSpeed = rng.range(1.7f, 2.7f); }
        for (auto& a : actors) if (a.zombie && (a.mind == Z_IDLE || a.mind == Z_WANDER || a.mind == Z_SEARCH) && T.door[5].open < .6f) { a.mind = Z_SEARCH; a.goal = {0, 0, Train::doorZ(5) + 2}; a.t = 0; }
        if (beat_ == 0) { if (at(2)) say("Ticket examiner", "They're in B1. The door!"); if (T.door[5].latched) { goal("Hold until Ashapur"); next(); } } if (T.door[5].broken && beat_ < 2) { beat_ = 2; bt_ = 0; say("Ticket examiner", "They're through!"); goal("Keep them away from the cab"); roar(); }
        if (holdLeft < 22 && stationAt < -1e5f) { targetSpeed = 0; stationAt = dist + speed * speed / 2.1f; station2 = true; audio::play(S_BRAKE, .8f); audio::play(S_HORN, .7f); say("Ashapur Control", "We see your headlight. Brakes on. Hold on to something."); }
        if (holdLeft < 22 && speed < .2f) { fadeTo = 0; if (fade <= .02f) { fadeTo = 1; startAct(7); return; } } break; }
    case 7:
        wantT = 1; if (beat_ == 0) { cine({{{-9.f, 2.2f, cz(C_PANTRY) - 4}, {-7.8f, 1.8f, cz(C_PANTRY)}, {-1.6f, 1.2f, cz(C_B1) + 8}, {-1.6f, 1.2f, cz(C_B1) + 14}, 3.6f, true, 52}}); audio::play(S_CLUNK, 1); say("Loudspeaker", "Passengers of the Night Mail. Walk to the gate. Do not turn around."); next(); }
        else if (beat_ >= 1 && beat_ < 10 && bt_ > 3.4f - beat_ * .15f) { int c = C_B1 - beat_ % 5; float z = cz(c) + (beat_ % 2 ? .5f : 19.5f); if (std::fabs(z - P.pos.z) > 3.2f) { const int zz[] = {M_ARUN_Z, M_PRIYA_Z, M_TTE_Z, M_KAMLA_Z, M_WORKER_Z}; int k = spawnZ(zz[beat_ % 5], {-1.95f, 0, z}, -PI / 2, Z_HUNT); actors[k].prey = -1; actors[k].goal = P.pos; actors[k].maxSpeed = rng.range(2.0f, 3.1f); audio::playAt(S_ZSCREAM, actors[k].pos, 1, 1); } next(); }
        else if (beat_ >= 90) { fadeTo = 0; if (fade <= .02f) endGame(); } break;
    }
    if (act_ < 5 && hunting) wantT = std::max(wantT, .85f); tension = damp(tension, wantT, .8f, dt); murmur = damp(murmur, wantM, 1.2f, dt);
}

void Game::endGame() { state_ = ST_END; fade = 0; fadeTo = 1; saved_ = false; act_t = 0; lines.clear(); actors.clear(); shots.clear(); markerOn = false; tension = .1f; murmur = 0; alive++; save(); audio::stopAll(); audio::play(S_CHIME, .6f); }
