#pragma once
#include "../gfx/renderer.h"
#include <vector>

enum Bone { B_PELVIS, B_SPINE1, B_SPINE2, B_SPINE3, B_NECK, B_HEAD, B_JAW,
    B_CLAV_L, B_UPARM_L, B_LOARM_L, B_HAND_L, B_FINGA_L, B_FINGB_L, B_THIGH_L, B_CALF_L, B_FOOT_L,
    B_CLAV_R, B_UPARM_R, B_LOARM_R, B_HAND_R, B_FINGA_R, B_FINGB_R, B_THIGH_R, B_CALF_R, B_FOOT_R, BONES };

// same order as MODEL_FILES. a passenger's infected self is always +7
enum ModelId { M_ARUN, M_SALIM, M_PRIYA, M_KAMLA, M_DADAJI, M_TTE, M_WORKER, M_ARUN_Z, M_SALIM_Z, M_PRIYA_Z, M_KAMLA_Z, M_DADAJI_Z, M_TTE_Z, M_WORKER_Z, M_MEERA, M_ARMS, MODELS };
extern const char* MODEL_FILES[MODELS];
constexpr int INFECT = 7;

struct CharModel {
    std::vector<SkinVertex> v; std::vector<uint16_t> idx; int first[3] = {}, count[3] = {}; int parent[BONES] = {}; Vec3 head[BONES]; Mesh mesh; unsigned tex = 0;
    bool load(const char* name); void upload(Renderer& r, const char* name);
};

struct Pose { Quat q[BONES]; float pelvisY = -1; Vec3 shift; };      // pelvisY<0 keeps standing height
enum Anim { A_IDLE, A_WALK, A_RUN, A_SIT, A_SIT_PHONE, A_TALK, A_COWER, A_PLEAD, A_LIE, A_ZIDLE, A_ZWALK, A_ZRUN, A_ZREACH, A_ZBANG, A_STAGGER, A_DEAD, A_DANCE, A_CROUCH_WALK };
void makePose(Anim a, float phase, float time, float seed, Pose& out);     // phase: stride position in radians, or 0..1 for one-shots
void mixPose(Pose& a, const Pose& b, float t);

struct Skinned {
    float rows[BONES * 12]; Mat4 bone[BONES];                         // bone: joint space -> world
    void solve(const CharModel& m, const Pose& p, const Mat4& root);
    Mat4 grip(bool left) const;                                       // prop space of a closed hand, +y runs out of the thumb side
};
