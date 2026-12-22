#pragma once
#include "mesh.h"
#include "gl.h"
#include <string>

struct Light { Vec3 p; float r; Vec3 c; };
struct Spot { bool on = false; Vec3 p, d; float r = 14, cosOuter = .8f, falloff = .12f; Vec3 c; };
struct SkinVertex { Vec3 p; int8_t n[4]; uint16_t uv[2]; uint8_t b[4], w[4]; };

struct Frame {      // everything the passes need for one picture
    Vec3 eye, look; float roll = 0, fov = 68;
    Vec3 ambUp{.02f, .022f, .028f}, ambDn{.008f, .008f, .009f}, fog{.004f, .005f, .008f}; float fogK = .02f, exposure = 1.f;
    float hurt = 0, letterbox = 0, fade = 1, blur = 0, desat = 0, aberration = 0; Spot spot;
};

class Renderer {
public:
    bool init();
    void resize(int w, int h);
    void setQuality(int q);                 // 0 low, 1 medium, 2 high
    int quality() const { return q_; }
    int width() const { return w_; }
    int height() const { return h_; }

    bool loadLayer(int i, const char* path);
    void finishLayers();
    unsigned loadTexture(const char* path, const char* alphaPath, int ax, int ay);
    Mesh upload(const MeshBuilder& b);
    Mesh uploadSkin(const SkinVertex* v, int nv, const uint16_t* i, int ni);

    void beginShadow(const Frame& f, float time);
    void beginMain(const Frame& f, float time);
    void lights(const Light* l, int n);
    void draw(const Mesh& m, const Mat4& model, bool glass = false);
    void drawSkin(const Mesh& m, int first, int count, unsigned tex, const float* bones, Vec3 tint, float flash, float eyes);
    void sprite(Vec3 c, Vec3 r, Vec3 u, const float* uv, Vec3 col, float a, float gloss = .2f, float glow = 0);   // centre, half axes
    void flushSprites();
    void endMain(const Frame& f, float time);

    // 2d, in pixels, top left origin
    void uiRect(float x, float y, float w, float h, uint32_t rgba, float radius = 0, float border = 0);
    void uiCircle(float cx, float cy, float r, uint32_t rgba, float border = 0) { uiRect(cx - r, cy - r, r * 2, r * 2, rgba, r, border); }
    void uiLine(float x0, float y0, float x1, float y1, float w, uint32_t rgba);
    float uiText(float x, float y, float size, const char* s, uint32_t rgba, int align = 0, int font = 0);   // align 0 left 1 centre 2 right
    float textWidth(float size, const char* s, int font = 0);
    void uiFlush();

private:
    struct Prog { unsigned id = 0; int vp, model, bones, cam, amb, ambdn, fog, lp, lc, spp, spd, spc, spvp, misc, nl, tint, p, q, tex; };
    Prog build(const char* vs, const char* fs, bool light, bool hq);
    void compileAll(); void buildTargets(); void frameUniforms(Prog& p, const Frame& f, float time); void use(Prog& p);
    void uiQuad(const Vec2 p[4], const Vec2 uv[4], uint32_t c, Vec2 half, float r, float b);
    int w_ = 1, h_ = 1, rw_ = 1, rh_ = 1, q_ = 1; bool shadowPass_ = false;
    Prog world_, skin_, depth_, depthSkin_, sprite_, bloom_, post_, ui_; Prog* cur_ = nullptr;
    unsigned layerA_ = 0, layerN_ = 0, shadowTex_ = 0, shadowFbo_ = 0, msFbo_ = 0, msCol_ = 0, msDep_ = 0, fbo_ = 0, col_ = 0, dep_ = 0, blFbo_[2] = {}, blTex_[2] = {}, emptyVao_ = 0;
    unsigned spVao_ = 0, spVbo_ = 0, uiVao_ = 0, uiVbo_ = 0, fontTex_ = 0; Mat4 vp_, spVP_; const Frame* frame_ = nullptr; float time_ = 0;
    std::vector<Light> lights_; std::vector<Vertex> sp_; std::vector<float> uiv_; std::vector<uint32_t> spi_;
    struct Glyph { float u0, v0, u1, v1, xo, yo, w, h, adv; }; Glyph glyph_[2][96];
    bool fonts();
public:
    unsigned decalTex = 0; int drawCalls = 0;
    Vec3 project(Vec3 p) const;             // to pixels, z<0 when behind
};
