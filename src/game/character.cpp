#include "character.h"
#include "../platform/platform.h"
#include <string>
#include <algorithm>

const char* MODEL_FILES[MODELS] = {"arun", "salim", "priya", "kamla", "dadaji", "tte", "worker", "arun_z", "salim_z", "priya_z", "kamla_z", "dadaji_z", "tte_z", "worker_z", "meera", "arms"};

bool CharModel::load(const char* name) {
    auto f = plat::readAsset((std::string("chr/") + name + ".chr").c_str()); if (f.size() < 28 || memcmp(f.data(), "CHR1", 4)) { plat::log(name); return false; }
    uint32_t h[6]; memcpy(h, f.data() + 4, 24); size_t o = 28; if (h[1] != BONES) return false;
    size_t need = o + BONES * 16 + h[0] * sizeof(SkinVertex) + (size_t(h[3]) + h[4] + h[5]) * 2; if (f.size() < need) return false;
    for (int i = 0; i < BONES; i++) { memcpy(&parent[i], &f[o], 4); memcpy(&head[i], &f[o + 4], 12); o += 16; }
    v.resize(h[0]); memcpy(v.data(), &f[o], h[0] * sizeof(SkinVertex)); o += h[0] * sizeof(SkinVertex); int n = 0; for (int i = 0; i < 3; i++) { first[i] = n; count[i] = int(h[3 + i]); n += count[i]; }
    idx.resize(n); memcpy(idx.data(), &f[o], n * 2); return true;
}
void CharModel::upload(Renderer& r, const char* name) {
    mesh = r.uploadSkin(v.data(), int(v.size()), idx.data(), int(idx.size())); std::string n = std::string("chr/") + name; tex = r.loadTexture((n + ".jpg").c_str(), (n + "_a.png").c_str(), 568, 468);
}

void mixPose(Pose& a, const Pose& b, float t) {
    if (t <= 0) return; for (int i = 0; i < BONES; i++) a.q[i] = nlerp(a.q[i], b.q[i], t);
    if (a.pelvisY >= 0 || b.pelvisY >= 0) { float A = a.pelvisY < 0 ? .93f : a.pelvisY, B = b.pelvisY < 0 ? .93f : b.pelvisY; a.pelvisY = t >= 1 ? b.pelvisY : lerp(A, B, t); }
    a.shift = lerp(a.shift, b.shift, t);
}

static void arms(Pose& p, float ux, float uz, float el, float fist = 20) {   // same for both sides
    p.q[B_UPARM_L] = euler(ux, 0, uz); p.q[B_UPARM_R] = euler(ux, 0, -uz); p.q[B_LOARM_L] = euler(el, 0, 0); p.q[B_LOARM_R] = euler(el, 0, 0);
    p.q[B_FINGA_L] = p.q[B_FINGB_L] = euler(0, 0, -fist); p.q[B_FINGA_R] = p.q[B_FINGB_R] = euler(0, 0, fist);
}
static void legs(Pose& p, float th, float ca, float out) { p.q[B_THIGH_L] = euler(th, 0, out); p.q[B_THIGH_R] = euler(th, 0, -out); p.q[B_CALF_L] = p.q[B_CALF_R] = euler(ca, 0, 0); }

static void stride(Pose& p, float ph, float th, float kn, float lift) {
    for (int s = 0; s < 2; s++) {
        float a = ph + s * PI, sw = std::sin(a), up = std::max(0.f, std::cos(a)); int t = s ? B_THIGH_R : B_THIGH_L;
        p.q[t] = euler(-th * sw - lift * up, 0, s ? -1.5f : 1.5f); p.q[t + 1] = euler(4 + kn * std::pow(up, 1.3f) + kn * .16f * std::max(0.f, sw), 0, 0); p.q[t + 2] = euler(th * .35f * sw - 8 * up, 0, 0);
    }
}

void makePose(Anim an, float ph, float t, float sd, Pose& p) {
    p = Pose(); float br = std::sin(t * 1.6f + sd * 7), slow = std::sin(t * .37f + sd * 11), sw = std::sin(ph), c2 = std::cos(ph * 2); auto& q = p.q;
    switch (an) {
    case A_IDLE: arms(p, 4 + br, 3, -14, 25); legs(p, 0, 2, 2); q[B_SPINE3] = euler(1.5f + br, slow * 5, 0); q[B_HEAD] = euler(2, slow * 16, 0); q[B_PELVIS] = euler(0, 0, slow * 1.6f); break;
    case A_WALK: stride(p, ph, 25, 52, 6); arms(p, 0, 3, -18, 25); q[B_UPARM_L] = euler(20 * sw, 0, 3); q[B_UPARM_R] = euler(-20 * sw, 0, -3); q[B_SPINE2] = euler(3, 6 * sw, 0); q[B_PELVIS] = euler(1, -5 * sw, 2 * std::cos(ph)); p.shift = {0, -.012f - .012f * c2, 0}; break;
    case A_CROUCH_WALK: case A_RUN: stride(p, ph, 42, 92, 16); arms(p, -10, 6, -78, 60); q[B_UPARM_L] = euler(46 * sw - 5, 0, 5); q[B_UPARM_R] = euler(-46 * sw - 5, 0, -5); q[B_SPINE1] = euler(12, 9 * sw, 0); q[B_HEAD] = euler(-8, 0, 0); p.shift = {0, -.045f - .03f * c2, 0}; break;
    case A_SIT: p.pelvisY = .62f; legs(p, -86, 84, 6); arms(p, -24, 5, -62, 18); q[B_SPINE1] = euler(-6, 0, 0); q[B_SPINE3] = euler(4 + br, 0, 0); q[B_HEAD] = euler(4, slow * 24, 0); break;
    case A_SIT_PHONE: p.pelvisY = .62f; legs(p, -86, 84, 6); arms(p, -24, 5, -62, 18); q[B_UPARM_R] = euler(-34, 0, 4); q[B_LOARM_R] = euler(-96, 0, 0); q[B_FINGA_R] = q[B_FINGB_R] = euler(0, 0, 45); q[B_SPINE3] = euler(9 + br, 0, 0); q[B_NECK] = euler(12, 0, 0); q[B_HEAD] = euler(16 + slow * 3, 0, 0); break;
    case A_TALK: arms(p, 4, 4, -20, 15); legs(p, 0, 2, 2); { float g = std::sin(t * 2.3f + sd) * std::sin(t * .9f); q[B_UPARM_R] = euler(-28 - 14 * g, 0, -8); q[B_LOARM_R] = euler(-72 - 22 * g, 0, 0); q[B_HEAD] = euler(2 + 4 * std::sin(t * 3.1f), 6 * g, 0); q[B_JAW] = euler(4 + 4 * std::sin(t * 11), 0, 0); } break;
    case A_COWER: { float sh = std::sin(t * 23 + sd) * .8f; p.pelvisY = .30f; legs(p, -112, 134, 7); arms(p, -96, 8, -116, 30); q[B_SPINE1] = euler(26, 0, 0); q[B_SPINE3] = euler(20 + sh, 0, 0); q[B_NECK] = euler(18, 0, 0); q[B_HEAD] = euler(20 + sh, slow * 14, 0); q[B_FOOT_L] = q[B_FOOT_R] = euler(-22, 0, 0); } break;
    case A_PLEAD: arms(p, -48, -6, -92, 10); legs(p, -4, 8, 2); q[B_SPINE2] = euler(9 + br, 0, 0); q[B_HEAD] = euler(-4, slow * 8, 0); q[B_JAW] = euler(4 + 5 * std::sin(t * 9), 0, 0); break;
    case A_LIE: p.pelvisY = .11f; q[B_PELVIS] = euler(-90, 0, 0); legs(p, -4, 10, 3); arms(p, -6, 8, -36, 25); break;
    case A_ZIDLE: { float tw = hash1(std::floor(t * 1.7f + sd * 9)) > .86f ? std::sin(t * 40) * 7 : 0; arms(p, -6 + slow * 5, 7, -24, 38); legs(p, -4, 11, 4); q[B_THIGH_R] = euler(5, 14, -5); q[B_SPINE1] = euler(8, 0, 4 * slow); q[B_SPINE3] = euler(16 + br * 2, 8 * slow, -5); q[B_NECK] = euler(6, tw, 0); q[B_HEAD] = euler(8 + tw, 10 * slow, 16 + tw); q[B_JAW] = euler(15 + 4 * br, 0, 0); p.shift = {.03f * slow, -.03f, 0}; } break;
    case A_ZWALK: stride(p, ph, 19, 34, 3); q[B_THIGH_R] = euler(-13 * std::sin(ph + PI) - 2, 16, -5); q[B_CALF_R] = euler(9, 0, 0); arms(p, -26 + 7 * sw, 6, -34, 42); q[B_UPARM_L] = euler(-54 + 8 * std::sin(ph + 1), 0, 4); q[B_LOARM_L] = euler(-30, 0, 0); q[B_SPINE1] = euler(12, 4 * sw, 6 * std::cos(ph)); q[B_SPINE3] = euler(13, 8 * sw, 0); q[B_HEAD] = euler(-9, 6 * slow, 14 + 4 * sw); q[B_JAW] = euler(17 + 6 * br, 0, 0); q[B_PELVIS] = euler(0, -5 * sw, 5 * std::cos(ph)); p.shift = {.03f * std::cos(ph), -.045f - .02f * c2, 0}; break;
    case A_ZRUN: stride(p, ph, 40, 84, 14); arms(p, -76 + 9 * sw, 8, -24, 46); q[B_UPARM_R] = euler(-62 - 14 * sw, 0, -8); q[B_SPINE1] = euler(20, 8 * sw, 0); q[B_SPINE3] = euler(14, 6 * sw, 0); q[B_HEAD] = euler(-24, 0, 9 * sw); q[B_JAW] = euler(26, 0, 0); p.shift = {0, -.06f - .03f * c2, 0}; break;
    case A_ZREACH: { float k = std::sin(t * 9 + sd); arms(p, -88 + 8 * k, 3, -14 - 10 * k, 34); legs(p, -8, 14, 5); q[B_THIGH_R] = euler(16, 0, -4); q[B_SPINE1] = euler(15, 5 * k, 0); q[B_SPINE3] = euler(12 + 4 * k, 0, 0); q[B_NECK] = euler(-6 + 9 * k, 0, 0); q[B_HEAD] = euler(-14 + 8 * k, 0, 8 * k); q[B_JAW] = euler(20 + 12 * std::sin(t * 13 + sd), 0, 0); p.shift = {0, -.04f, .04f}; } break;
    case A_ZBANG: { float k = std::pow(std::fabs(std::sin(t * 3.4f + sd * 3)), 3.f), j = std::pow(std::fabs(std::cos(t * 3.1f + sd * 3)), 3.f); arms(p, -120, 4, -50, 75); q[B_UPARM_L] = euler(-88 - 62 * k, 0, 4); q[B_UPARM_R] = euler(-88 - 62 * j, 0, -4); legs(p, -10, 14, 5); q[B_THIGH_R] = euler(18, 0, -4); q[B_SPINE1] = euler(12 - 5 * k, 6 * (k - j), 0); q[B_HEAD] = euler(-6, 9 * slow, 8); q[B_JAW] = euler(22 + 8 * k, 0, 0); } break;
    case A_STAGGER: { float k = std::sin(sat(ph) * PI); arms(p, -30 - 30 * k, 26 * k, -40, 20); legs(p, -14 * k, 22 * k, 5); q[B_THIGH_L] = euler(26 * k, 0, 4); q[B_SPINE1] = euler(-20 * k, 14 * k, 0); q[B_SPINE3] = euler(-16 * k, 12 * k, 0); q[B_HEAD] = euler(-22 * k, 26 * k, 14 * k); q[B_JAW] = euler(22, 0, 0); p.shift = {0, -.05f * k, 0}; } break;
    case A_DEAD: { float k = sat(ph); float f = k * k * (3 - 2 * k), fx = std::sin(k * PI); float s = sd > .5f ? 1.f : -1.f; p.pelvisY = lerp(.92f, .12f, k * k); q[B_PELVIS] = euler(-88 * f * s, 10 * f * s, 0); arms(p, s > 0 ? -20 - 50 * f : -150 * f, 34 * f, -46 * f, 34); q[B_UPARM_R] = euler(s > 0 ? 6 * f : -96 * f, 0, -48 * f); q[B_THIGH_L] = euler(-34 * f - 40 * fx, 0, 12); q[B_CALF_L] = euler(52 * f + 40 * fx, 0, 0); q[B_THIGH_R] = euler(-10 * f - 40 * fx, 0, -8); q[B_CALF_R] = euler(16 * f + 60 * fx, 0, 0); q[B_HEAD] = euler(-12 * f, 48 * f, 0); q[B_SPINE2] = euler(6, 14 * f, 0); q[B_JAW] = euler(20 * f, 0, 0); } break;
    case A_DANCE: { float b = t * 8.2f, k = std::sin(b), m = std::sin(b * .5f + sd * 6); arms(p, -150 + 16 * k, 22, -34 - 22 * k, 10); q[B_CLAV_L] = euler(0, 0, 11 * k); q[B_CLAV_R] = euler(0, 0, 11 * k); legs(p, -16 - 14 * std::fabs(k), 32 + 26 * std::fabs(k), 9); q[B_PELVIS] = euler(0, 18 * m, 7 * k); q[B_SPINE2] = euler(-4, -14 * m, -7 * k); q[B_HEAD] = euler(-6, 0, 12 * k); q[B_JAW] = euler(14, 0, 0); p.shift = {.05f * m, -.07f - .05f * std::fabs(k), 0}; } break;
    }
}

void Skinned::solve(const CharModel& m, const Pose& p, const Mat4& root) {
    Quat rq[BONES]; Vec3 pos[BONES];
    for (int i = 0; i < BONES; i++) {      // parents always come first in the file
        int k = m.parent[i];
        if (k < 0) { rq[i] = p.q[i]; pos[i] = m.head[i] + p.shift; if (p.pelvisY >= 0) pos[i].y = p.pelvisY * (m.head[i].y < .8f ? .86f : 1.f); }
        else { rq[i] = rq[k] * p.q[i]; pos[i] = pos[k] + fromQuat(rq[k]).dir(m.head[i] - m.head[k]); }
        bone[i] = root * fromQuat(rq[i], pos[i]); Vec3 t = bone[i].point(-m.head[i]); float* o = rows + i * 12; const float* b = bone[i].m;
        for (int r = 0; r < 3; r++) { o[r * 4] = b[r]; o[r * 4 + 1] = b[4 + r]; o[r * 4 + 2] = b[8 + r]; o[r * 4 + 3] = (&t.x)[r]; }
    }
}
Mat4 Skinned::grip(bool left) const { return bone[left ? B_HAND_L : B_HAND_R] * translate({left ? -.032f : .032f, -.088f, .012f}) * fromQuat(axisAngle({1, 0, 0}, PI / 2)); }
