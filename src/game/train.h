#pragma once
#include "../gfx/renderer.h"
#include <vector>

constexpr float COACH_LEN = 20.f, COACH_PITCH = 20.6f, HALF_W = 1.6f, CEIL = 2.45f, BAY0 = 2.3f, BAY_LEN = 1.925f, AISLE_X = .65f;
constexpr int BAYS = 8;

// back of the train first. +z is the direction of travel.
enum CoachId { C_GUARD, C_S4, C_S3, C_S2, C_PANTRY, C_B1, C_ENGINE, COACHES };
enum CoachType { T_GUARD, T_SLEEPER, T_PANTRY, T_AC, T_ENGINE, T_COUNT };
enum LampState { LAMP_ON, LAMP_FLICKER, LAMP_OFF, LAMP_RED };

#define DECAL(n, x, y, w, h) D_##n,
enum Decal {
#include "decals.inc"
    D_COUNT };
#undef DECAL
const float* decalUv(int d);
float decalAspect(int d);

enum Kind { K_NONE, K_SEAT, K_DOOR, K_HIDE, K_CHARGE, K_COUNTER, K_BELL, K_DUCK, K_POSTER, K_NOTE, K_LOOT, K_WEAPON, K_CASE, K_KEY, K_REVOLVER, K_MEERA, K_CONTROLS, K_EXIT, K_CHAIN, K_LOCKER, K_TALK, K_SIGNAL };
struct Interact { Kind kind; int coach; Vec3 p; int arg = 0; bool on = true; };       // p in train space
struct Hide { int coach; Vec3 eye; float yaw; Vec3 entry; int type; };                // type 0 berth 1 toilet 2 curtain 3 locker
struct StaticDecal { int d; Vec3 c, r, u; };
struct Door { float open = 0; bool want = false, latched = false, broken = false; float hp = 100, shake = 0; };

struct CoachModel {
    MeshBuilder mb, glass; Mesh mesh, glassMesh; std::vector<Box> solid; std::vector<StaticDecal> decals; std::vector<Vec3> lamps, fans;
};

class Train {
public:
    void buildModel(int type);              // cpu + upload, one call per loading step
    void buildShared();                     // doors, lamps, fans, props
    void uploadAll(Renderer& r);
    void reset();                           // interactables and door state for a new run
    void update(float dt, float time);
    static CoachType typeOf(int c);
    static float coachZ(int c) { return c * COACH_PITCH; }
    static int coachAt(float z) { int c = int(std::floor((z + .3f) / COACH_PITCH)); return c < 0 ? 0 : c >= COACHES ? COACHES - 1 : c; }
    static float laneX(float z);            // walkable centre line for anybody who is not the player
    static float bayZ(int coach, int bay) { return coachZ(coach) + BAY0 + (bay + .5f) * BAY_LEN; }
    static float doorZ(int j) { return j * COACH_PITCH + COACH_LEN + .3f; }

    Vec3 collide(Vec3 p, float r, bool crouch, bool platformOpen) const;
    bool sees(Vec3 a, Vec3 b) const;
    bool doorBlocks(float z0, float z1) const;
    float lampLevel(int coach, int lamp, float time) const;
    void drawCoach(Renderer& r, int c, float time, bool shadow, bool platformOpen);
    void drawDecals(Renderer& r, int c);
    void drawGlass(Renderer& r, int c);

    CoachModel model[T_COUNT]; Door door[COACHES - 1]; LampState lamp[COACHES] = {}; std::vector<Interact> items; std::vector<Hide> hides; float extDoor = 0;
    Mesh lampOn, lampOff, lampRed, fan, slab, extLeaf, propRod, propExt, propKnife, propPhone, propGun, propCase, propBottle, propDuck, propBell, propHandset, propKey, propTorch;
private:
    void shell(CoachModel& m, int type); void sleeper(CoachModel& m, bool ac); void pantry(CoachModel& m); void guard(CoachModel& m); void engine(CoachModel& m); void vestibules(CoachModel& m, bool toilets);
    MeshBuilder shared_[18];
};
