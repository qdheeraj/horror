#pragma once
#include "train.h"
#include "character.h"
#include "audio.h"
#include <string>
#include <deque>

enum Key { KEY_LEFT = 1001, KEY_RIGHT, KEY_UP, KEY_DOWN, KEY_SHIFT, KEY_CTRL, KEY_ESC, KEY_ENTER, KEY_SPACE, KEY_MOUSE1, KEY_MOUSE2, KEY_BACK };
enum Weapon { W_NONE = -1, W_ROD, W_EXT, W_KNIFE, W_GUN, W_COUNT };
enum State { ST_LOAD, ST_MENU, ST_PLAY, ST_PAUSE, ST_DEAD, ST_END };
enum Mind { H_SIT, H_STAND, H_WALK, H_FLEE, H_COWER, H_FOLLOW, H_DOWN, Z_IDLE, Z_WANDER, Z_HUNT, Z_SEARCH, Z_BANG, Z_STAGGER, Z_DEAD, Z_SLEEP, Z_RISE, Z_DANCE, Z_EAT };
enum Role { R_NONE, R_DADAJI, R_TTE, R_WORKER, R_MEERA, R_CLERK, R_DRIVER, R_GHOST };

struct Actor {
    int model = 0; Role role = R_NONE; bool zombie = false, gone = false, bitten = false; Mind mind = H_STAND; Vec3 pos, goal; float yaw = 0, wantYaw = 0, speed = 0, maxSpeed = 1, hp = 100, seed = 0, phase = 0, t = 0, cool = 0, flash = 0, wind = 0;
    Anim anim = A_IDLE, last = A_IDLE; float mix = 1, animT = 0; bool sitPhone = false; int prey = -2;      // -1 player, >=0 actor index
};
struct Line { std::string who, text; float dur; };
struct Shot { Vec3 p0, p1, l0, l1; float dur; bool outside; float fov; };
struct Particle { Vec3 p, v; float life, max, size; Vec3 col; int decal; float grav, glow; };
struct Stain { Vec3 p, r, u; int d; float grow; };

struct Player {
    Vec3 pos; float yaw = 0, pitch = 0, eye = 1.6f, hp = 100, stamina = 100, battery = 100, bob = 0, stepD = 0, noise = 0, hurt = 0, shake = 0; bool crouch = false, torch = false, silent = false, has[W_COUNT] = {}; int weapon = W_NONE, ammo = 0, charge = 4, water = 0, handsets = 0;
    int hide = -1, seat = -1, grab = -1; float grabT = 0, grabN = 0, swing = 9, shove = 9, seenHide = 0, dead = 0; bool swung = false; Vec3 vel;
};

struct Settings { float look = 1, volume = .8f; int quality = 1; bool invert = false, bob = true; };

class Game {
public:
    void init(int quality, bool touch); void contextLost(); bool loading() const { return state_ == ST_LOAD; }
    void resize(int w, int h) { W = w; H = h; R.resize(w, h); }
    void frame(float dt);
    void pointer(int id, float x, float y, int phase);       // 0 down 1 move 2 up
    void mouseLook(float dx, float dy); void key(int k, bool down); void setTouch(bool t) { touch = t; }
    bool wantsMouse() const { return state_ == ST_PLAY && !phoneOpen && !choiceOn; }
    void suspend(); void back();
    // the headless tests poke at these
    void startAct(int a); void newGame(); void use(); State state() const { return state_; } int act() const { return act_; }
    Player P; Train T; std::vector<Actor> actors; float speed = 0; bool god = false;
    bool fMeeraFound = false, fMeeraSafe = false, fKey = false, fCase = false, fWorkerKept = false, fTicket = false, fCab = false; int secrets = 0, kills = 0; float clock = 0;
    std::string objective; Vec3 marker; bool markerOn = false; float axisX = 0, axisY = 0; bool runHeld = false; void attack(); void shoveAct(); void advanceLines(); void choose(int i); bool choiceOn = false; void skipCine(); Settings set;
    int beat() const { return beat_; } void debugStep(float dt) { update(dt); } int W = 1, H = 1; bool demo = false; float demoT = 0; Renderer& renderer() { return R; }
    void viewPose(Vec3 p, float yaw, float pitch) { P.pos = p; P.yaw = yaw; P.pitch = pitch; }
    std::string viewer;                                      // debug: name of a model to orbit
private:
    // game.cpp
    void loadStep(); void update(float dt); void updatePlayer(float dt); void updateActor(int i, float dt); void updateZombie(int i, float dt); void updateHuman(int i, float dt); int walkTo(Actor& a, Vec3 goal, float sp, float dt);
    void setAnim(Actor& a, Anim n); void hitZombie(int i, float dmg, Vec3 from, float stag); void bitePlayer(int i, float dmg); void infect(int i); void makeNoise(Vec3 p, float r, bool scream = false); int findUse(); std::string usePrompt(const Interact& it); void doUse(Interact& it); void leaveHide(); void throwHandset(); void drink(); void cycleWeapon(); void die(); void tapGrab(); void secret(const char* text);
    void puff(Vec3 p, int n, Vec3 col, float spd, float size, int decal, float life, float grav, float glow = 0); void stain(int d, Vec3 p, float size, bool wall = false, Vec3 n = {0, 1, 0});
    int spawn(int model, Vec3 p, float yaw, Mind m, Role r = R_NONE); int spawnZ(int model, Vec3 p, float yaw, Mind m); void sitCrowd(int coach, int n, uint32_t seed, int skipBay = -1); Actor* byRole(Role r); int countZ(int c0, int c1, bool awake = false);
    // story.cpp
    void story(float dt); void say(const char* who, const char* text, float dur = 0); void goal(const char* text, bool mark = false, Vec3 at = {}); void next() { beat_++; bt_ = 0; } void cine(std::initializer_list<Shot> s); void endGame(); void save(); void load(); void survivorsTo(int coach); void roar();
    // view.cpp
    void render(); void drawWorldAll(Frame& f, Vec3 eye, bool outside); void drawActor(int i, const Vec3& eye, bool shadow); void drawArms(const Frame& f); void drawOutside(const Frame& f, bool outside); void hud(); void menu(); void touchControls(); bool button(float x, float y, float w, float h, const char* label, bool primary = false, float size = 0); void icon(int k, float x, float y, float s, uint32_t c); void sprites(); void buildOutside(); void coachLights(int c, std::vector<Light>& out, int skip); void phoneUi(); void marker3d(); void bar(float x, float y, float w, float h, float v, uint32_t c); int keyLamp();
    std::string keyName(const char* k) const { return touch ? "" : std::string("[") + k + "] "; }

    Renderer R; CharModel models[MODELS]; State state_ = ST_LOAD; int loadI = 0; bool saved_ = false, uploaded_ = false; float time = 0, act_t = 0, bt_ = 0; int act_ = 0, beat_ = 0, saveAct_ = 0; Rng rng;
    std::deque<Line> lines; float lineT = 0; std::vector<Shot> shots; float shotT = 0; float dist = 0, targetSpeed = 0, stationAt = 0; bool station2 = false; float midAt = 1e9f; float ghostZ = 1e9f; bool ghost = false, ghostDone = false;
    std::vector<Particle> parts; std::vector<Stain> stains; struct Lure { Vec3 p, v; float t; bool on; }; std::vector<Lure> lures; float fade = 0, fadeTo = 1, letter = 0; std::string cardA, cardB; float cardT = 0, toastT = 0; std::string toast; const char* choiceA = ""; const char* choiceB = ""; int choicePick = 0;
    bool touch = false, phoneOpen = false, settingsOpen = false; std::vector<std::string> msgs; bool unread = false; int bellN = 0; float bellT = 0, danceT = 0, ringing = 0, tension = 0, murmur = 0, ghostSeat = 0; int curUse = -1; bool hatch[16] = {}; float retryT = 0, holdLeft = 0, waveT = 0; bool newRecord = false; int alive = 0, lampKey = 0; bool secretGot[8] = {};
    // input
    struct Ptr { int id = -1; float x = 0, y = 0, sx = 0, sy = 0; int role = 0; float t = 0; }; Ptr ptr[6]; bool keys[1100] = {}; float tapX = -1, tapY = -1; bool tapped = false; float ui = 1; float joyX = 0, joyY = 0, joyR = 0; struct TBtn { float x, y, r; int k; bool on; }; std::vector<TBtn> tbtn; void tbtnPress(int k); void applyLook(float dx, float dy);
    Mesh trackMesh, stationMesh, wireMesh; Skinned sk; MeshBuilder outMb[3];
};
