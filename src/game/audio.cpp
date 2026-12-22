#include "audio.h"
#include <algorithm>

namespace {
struct Cmd { int s; float gain, pan, pitch, muffle; };
constexpr int QN = 64; Cmd queue_[QN]; std::atomic<unsigned> qw{0}, qr{0}; std::atomic<bool> stop_{false};
AudioMix cur, want_[2]; std::atomic<int> front{0};
float SR = 48000; Vec3 lp; float ly = 0;

struct Rnd { uint32_t s = 77777; float n() { s = s * 1664525u + 1013904223u; return int32_t(s) * (1.f / 2147483648.f); } } rnd;
struct LP { float y = 0; float go(float x, float hz) { y += (x - y) * std::min(1.f, 6.2832f * hz / SR); return y; } };
struct BP {     // state variable band pass
    float l = 0, b = 0; float go(float x, float hz, float q) { float f = 2 * std::sin(PI * std::min(hz, SR * .2f) / SR); l += f * b; float h = x - l - q * b; b += f * h; return b; }
};
struct Voice { bool on = false; Cmd c; float t = 0, ph = 0, ph2 = 0, r = 0; LP a, d, m; BP f1, f2, f3; } v[28];
float dl[2][24000]; int di = 0; LP rum1, rum2, hiss, wind, dr1, damp0, damp1; BP squeal, mb[5]; float dist = 0, tt = 0, heartT = 0, dph[4] = {}, mph[5] = {}, msyl[5] = {}, mamp[5] = {}, brT = 0;

inline float env(float t, float a, float d) { return t < a ? t / a : std::exp(-(t - a) / d); }
inline float saw(float p) { return 2 * (p - std::floor(p)) - 1; }

// throat: rough pulse through three formants
float voice(Voice& o, float hz, float f1, float f2, float f3, float breath, float jit) {
    o.r += (rnd.n() - o.r) * .02f; o.ph += hz * (1 + o.r * jit) / SR; float p = o.ph - std::floor(o.ph), g = p < .55f ? std::sin(p * PI / .55f) : -.25f; g = g * (1 - breath) + rnd.n() * breath;
    return o.f1.go(g, f1, .16f) * 1.1f + o.f2.go(g, f2, .13f) * .8f + o.f3.go(g, f3, .12f) * .5f;
}

float gen(Voice& o, bool& done) {
    float t = o.t, p = o.c.pitch, n = rnd.n(); done = false; auto end = [&](float e) { if (t > e) done = true; };
    switch (o.c.s) {
    case S_STEP: end(.25f); return (o.a.go(n, 420 * p) * 2.2f * env(t, .003f, .035f) + std::sin(t * 6.28f * 78 * p) * .5f * env(t, .002f, .03f)) * .55f;
    case S_STEP_METAL: end(.35f); return (o.a.go(n, 900 * p) * 1.4f * env(t, .002f, .03f) + (std::sin(t * 1720 * p) + std::sin(t * 2890 * p)) * .10f * env(t, .001f, .08f)) * .6f;
    case S_SCREAM: { end(1.7f); float k = t / 1.7f, hz = (640 + 520 * std::sin(sat(k * 1.6f) * PI * .62f) - 330 * k * k) * p * (1 + .035f * std::sin(t * 41)); return voice(o, hz, 1050 * p, 1900 * p, 3300 * p, .16f + .25f * k, .10f) * env(t, .05f, 9) * smooth(1.7f, 1.2f, t) * .95f; }
    case S_SCREAM_M: { end(1.3f); float k = t / 1.3f, hz = (270 + 190 * std::sin(sat(k * 1.7f) * PI * .6f)) * p * (1 + .04f * std::sin(t * 37)); return voice(o, hz, 780 * p, 1350 * p, 2700 * p, .22f, .22f) * env(t, .04f, 9) * smooth(1.3f, .9f, t) * 1.1f; }
    case S_GROWL: { end(1.9f); float k = t / 1.9f, hz = (58 + 22 * std::sin(t * 3.1f + o.c.pitch * 9)) * p; return voice(o, hz, (380 + 260 * std::sin(k * PI)) * p, 960 * p, 2300 * p, .30f, .9f) * (.6f + .4f * std::sin(t * 71 * p)) * std::sin(sat(k) * PI) * 1.35f; }
    case S_ZSCREAM: { end(1.5f); float k = t / 1.5f, hz = (180 + 420 * smooth(0, .25f, k) - 230 * k) * p; float x = voice(o, hz, 900 * p, 1700 * p, 2900 * p, .35f, 1.3f); x += voice(o, hz * .51f, 600, 1700, 2900, .3f, .8f) * .5f; return std::tanh(x * 2.4f) * env(t, .06f, 9) * smooth(1.5f, .8f, t) * .8f; }
    case S_BANG: end(.7f); return std::tanh((std::sin(t * 6.28f * (62 + 60 * std::exp(-t * 30)) * p) * env(t, .001f, .13f) * 1.6f + o.a.go(n, 1300) * env(t, .001f, .05f) * 1.4f + std::sin(t * 1311 * p) * .22f * env(t, .001f, .16f)) * 1.5f) * .85f;
    case S_CRASH: end(1.8f); return std::tanh((std::sin(t * 6.28f * (48 + 90 * std::exp(-t * 20))) * env(t, .001f, .25f) * 1.8f + o.a.go(n, 3600) * env(t, .001f, .22f) * 1.5f + (std::sin(t * 2210) + std::sin(t * 3377) + std::sin(t * 5123)) * .15f * env(t, .01f, .4f)) * 1.5f);
    case S_LATCH: end(.4f); { float a = env(t, .001f, .02f) + (t > .12f ? env(t - .12f, .001f, .03f) : 0); return (o.a.go(n, 2600) * 1.6f + std::sin(t * 4400) * .3f) * a * .7f; }
    case S_SLIDE: end(.7f); return (o.f1.go(n, 500 + 700 * t, .4f) * .5f + o.a.go(n, 160) * 1.6f) * std::sin(sat(t / .6f) * PI) * .6f;
    case S_HIT: end(.35f); return std::tanh((std::sin(t * 6.28f * (95 + 130 * std::exp(-t * 45)) * p) * env(t, .001f, .05f) * 1.5f + o.a.go(n, 750) * env(t, .001f, .055f) * 2.6f) * 1.3f) * .9f;
    case S_SWING: end(.3f); return o.f1.go(n, (500 + 2100 * std::sin(sat(t / .24f) * PI)) * p, .5f) * std::sin(sat(t / .25f) * PI) * .33f;
    case S_CLANG: end(1.f); return ((std::sin(t * 2950 * p) + .7f * std::sin(t * 4730 * p) + .5f * std::sin(t * 7411 * p)) * .3f * env(t, .001f, .18f) + o.a.go(n, 3000) * env(t, .001f, .015f)) * .7f;
    case S_BITE: end(.7f); { float a = env(t, .002f, .05f) + (t > .16f ? env(t - .16f, .002f, .06f) : 0) + (t > .34f ? env(t - .34f, .002f, .09f) : 0); return o.f1.go(n, 520 + 300 * std::sin(t * 50), .35f) * a * 1.2f + o.a.go(n, 1500) * a * .4f; }
    case S_HURT: end(.5f); return voice(o, (190 - 90 * t) * p, 650, 1150, 2500, .25f, .3f) * env(t, .02f, .16f) * 1.3f;
    case S_GASP: end(.6f); return o.f1.go(n, 1300 + 700 * t, .35f) * std::sin(sat(t / .55f) * PI) * .33f;
    case S_SPRAY: end(.42f); return (n - o.a.go(n, 1800)) * std::sin(sat(t / .4f) * PI) * .30f;
    case S_SHOT: end(1.6f); return std::tanh((n * env(t, .0005f, .018f) * 3 + o.a.go(n, 700) * env(t, .001f, .22f) * 3 + std::sin(t * 6.28f * 55) * env(t, .001f, .09f) * 2) * 1.6f);
    case S_CLICK: end(.06f); return o.a.go(n, 3500) * env(t, .0005f, .006f) * .8f;
    case S_PICK: end(.3f); return o.f1.go(n, 1400, .4f) * env(t, .01f, .05f) * .4f + std::sin(t * 5200) * .06f * env(t, .002f, .05f);
    case S_PHONE: { end(1.7f); float b = std::fmod(t, .105f); const float nt[8] = {1319, 1175, 740, 831, 1109, 988, 587, 659}; int i = int(t / .19f) & 7; (void)b; if (t > 1.52f) return 0; float s = std::sin(t * 6.2832f * nt[i]); return (s > 0 ? .13f : -.13f) * (1 - std::fmod(t, .19f) * 2.2f); }
    case S_BUZZ: end(.9f); { float g = std::fmod(t, .45f) < .28f ? 1.f : 0; return std::tanh(std::sin(t * 6.28f * 165) * 2.5f) * g * .20f; }
    case S_CHIME: { end(3.4f); const float f[3] = {659, 523, 784}; float s = 0; for (int i = 0; i < 3; i++) { float u = t - i * .55f; if (u > 0) s += (std::sin(u * 6.2832f * f[i]) + .3f * std::sin(u * 12.566f * f[i])) * env(u, .01f, .7f); } return s * .26f; }
    case S_BELL: end(2.2f); return (std::sin(t * 6.28f * 2093) + .6f * std::sin(t * 6.28f * 5610) + .25f * std::sin(t * 6.28f * 9100)) * env(t, .001f, .45f) * .22f;
    case S_QUACK: end(.28f); return voice(o, 420 * (1 - t), 1100, 2100, 2900, .05f, .1f) * env(t, .01f, .1f) * 1.3f;
    case S_HORN: { end(3.6f); const float f[3] = {311, 370, 466}; float s = 0; for (int i = 0; i < 3; i++) s += std::tanh(2.2f * saw(t * f[i] * p + .2f * i) + 1.5f * std::sin(t * 6.28f * f[i] * p)); return o.a.go(s, 1500) * .33f * smooth(0, .18f, t) * smooth(3.6f, 2.9f, t); }
    case S_STING: end(3.2f); { float s = 0; for (int i = 0; i < 5; i++) s += saw(t * (117 + i * 41.7f + i * i * 7) * (1 + .01f * std::sin(t * 31 + i))); return (o.a.go(s, 500 + 3500 * std::exp(-t * 3)) * .22f + std::sin(t * 6.28f * 41) * .7f) * env(t, .008f, .75f); }
    case S_BRAKE: { end(7.f); float k = t / 7; return (o.f1.go(n, 2350 - 500 * k, .03f) * .5f + o.f2.go(n, 3420 - 900 * k, .03f) * .35f + o.a.go(n, 300) * .8f) * std::sin(sat(k) * PI) * .42f; }
    case S_THUD: end(.8f); return (std::sin(t * 6.28f * (44 + 50 * std::exp(-t * 25)) * p) * env(t, .003f, .16f) * 1.3f + o.a.go(n, 260) * env(t, .003f, .1f) * 2.f) * .9f;
    case S_CLUNK: end(.8f); return (o.a.go(n, 900) * env(t, .001f, .05f) * 1.5f + std::sin(t * 620) * .4f * env(t, .001f, .12f) + (t > .2f ? o.d.go(n, 600) * env(t - .2f, .001f, .07f) * 1.5f : 0)) * .8f;
    case S_FALL: end(.9f); return (o.a.go(n, 330) * (env(t, .004f, .07f) + (t > .16f ? .8f * env(t - .16f, .004f, .09f) : 0)) * 2.8f + std::sin(t * 380) * .3f * env(t, .003f, .05f)) * .8f;
    case S_DRUM: end(.45f); return std::sin(t * 6.28f * ((p > 1 ? 180 : 70) + 90 * std::exp(-t * 35))) * env(t, .002f, p > 1 ? .07f : .16f) + (p > 1 ? o.a.go(n, 2000) * env(t, .001f, .02f) : 0);
    default: done = true; return 0;
    }
}
}

namespace audio {
void init(int sr) { SR = float(sr); for (auto& x : v) x.on = false; for (auto& c : dl) std::fill(c, c + 24000, 0.f); }
void play(Sfx s, float g, float pan, float pitch, float muf) { unsigned w = qw.load(std::memory_order_relaxed); if (w - qr.load(std::memory_order_acquire) >= QN) return; queue_[w % QN] = {s, g, pan, pitch, muf}; qw.store(w + 1, std::memory_order_release); }
void setListener(Vec3 p, float yaw) { lp = p; ly = yaw; }
void playAt(Sfx s, Vec3 p, float g, float pitch, bool door) {
    Vec3 d = p - lp; float r = length(d), a = g / (1 + r * r * .035f); if (door) a *= .5f; if (a < .012f) return;
    float right = r > .2f ? (-d.x * std::cos(ly) + d.z * std::sin(ly)) / r : 0; play(s, a, right * .75f, pitch, sat(r / 26.f + (door ? .6f : 0.f)));
}
void mix(const AudioMix& m) { int b = 1 - front.load(std::memory_order_relaxed); want_[b] = m; front.store(b, std::memory_order_release); }
void stopAll() { stop_ = true; }

void render(float* out, int n) {
    if (stop_.exchange(false)) for (auto& x : v) x.on = false;
    while (qr.load(std::memory_order_relaxed) != qw.load(std::memory_order_acquire)) {
        unsigned r = qr.load(std::memory_order_relaxed); Cmd c = queue_[r % QN]; qr.store(r + 1, std::memory_order_release);
        Voice* b = nullptr; for (auto& x : v) if (!x.on) { b = &x; break; }
        if (!b) { b = v; for (auto& x : v) if (x.t > b->t) b = &x; }
        *b = Voice(); b->on = true; b->c = c;
    }
    AudioMix w = want_[front.load(std::memory_order_acquire)]; float dt = 1 / SR; const int D0 = int(SR * .043f), D1 = int(SR * .061f);
    for (int i = 0; i < n; i++) {
        const float k = .0004f; cur.speed += (w.speed - cur.speed) * k; cur.interior += (w.interior - cur.interior) * k; cur.murmur += (w.murmur - cur.murmur) * k; cur.tension += (w.tension - cur.tension) * k * .3f; cur.heart += (w.heart - cur.heart) * k; cur.breath += (w.breath - cur.breath) * k; cur.volume += (w.volume - cur.volume) * k; cur.music += (w.music - cur.music) * k;
        float L = 0, R = 0, send = 0; tt += dt; if (tt > 1000) tt = 0;
        for (auto& x : v) if (x.on) { bool done; float s = gen(x, done) * x.c.gain; if (x.c.muffle > 0) s = x.m.go(s, lerp(9000, 420, std::sqrt(x.c.muffle))); x.t += dt; if (done) x.on = false; float pn = clampf(x.c.pan, -1, 1); L += s * std::sqrt(.5f * (1 - pn)) * 1.3f; R += s * std::sqrt(.5f * (1 + pn)) * 1.3f; send += s; }
        // the train itself: low rumble, air, and the rail joints. bogie pairs give the da-dum ... da-dum
        float sp = cur.speed / 22.f, nn = rnd.n(), op = 1 - cur.interior; float r = rum1.go(nn, 95 + 60 * sp) * 3.2f + rum2.go(nn, 34) * 6; float bed = r * (.10f + .18f * op) * sp + hiss.go(nn, 900 + 2500 * op) * (.022f + .12f * op) * sp;
        dist += cur.speed * dt; float m = std::fmod(dist, 13.f); float cl = 0; for (float at : {0.f, 1.9f, 6.2f, 8.1f}) { float u = m - at; if (u >= 0 && cur.speed > .4f) { u /= std::max(cur.speed, 2.f); cl += (std::sin(u * 6.28f * 88) * std::exp(-u * 38) + .4f * nn * std::exp(-u * 85)) * .22f; } } bed += cl * (.6f + op) * std::min(1.f, sp * 2);
        bed += squeal.go(nn, 1850, .02f) * .05f * sp * std::max(0.f, std::sin(tt * .7f) - .8f) * 5;
        // crowd: five voices babbling in low vowels, never words
        if (cur.murmur > .004f) { float c = 0; for (int j = 0; j < 5; j++) { msyl[j] -= dt; if (msyl[j] <= 0) { msyl[j] = .11f + .17f * std::fabs(rnd.n()); mamp[j] = std::fabs(rnd.n()) > .3f ? .4f + .6f * std::fabs(rnd.n()) : 0; } mph[j] += (105 + j * 27 + 14 * std::sin(tt * (1.1f + j * .3f))) * dt; float s = saw(mph[j]); c += mb[j].go(s, 380 + 340 * std::sin(tt * (2.3f + j) + j), .3f) * mamp[j]; } bed += c * .05f * cur.murmur; }
        if (cur.tension > .004f) { float s = 0; const float f[4] = {41.2f, 43.65f, 61.7f, 65.9f}; for (int j = 0; j < 4; j++) { dph[j] += f[j] * dt * (1 + .004f * std::sin(tt * (.3f + j * .1f))); s += saw(dph[j]); } bed += dr1.go(s, 130 + 420 * cur.tension * (.6f + .4f * std::sin(tt * .5f))) * .16f * cur.tension; }
        if (cur.heart > .01f) { heartT += dt * (1.0f + cur.heart * 1.1f); if (heartT > 1) heartT -= 1; float h = 0; for (float at : {0.f, .24f}) { float u = heartT - at; if (u > 0) h += std::sin(u * 6.28f * 52) * std::exp(-u * 24) * (at > 0 ? .7f : 1); } bed += h * .55f * cur.heart; }
        if (cur.breath > .01f) { brT += dt * (.45f + cur.breath * .5f); float b = std::sin(brT * 6.28f); bed += wind.go(nn, b > 0 ? 1700 : 900) * b * b * .10f * cur.breath; }
        float a = dl[0][(di + 24000 - D0) % 24000], b = dl[1][(di + 24000 - D1) % 24000]; a = damp0.go(a, 2600); b = damp1.go(b, 2300); dl[0][di] = send * .30f + b * .48f; dl[1][di] = send * .26f + a * .48f; di = (di + 1) % 24000;
        L += bed + a * .5f; R += bed * .94f + b * .5f; out[i * 2] = std::tanh(L * cur.volume); out[i * 2 + 1] = std::tanh(R * cur.volume);
    }
}
}
