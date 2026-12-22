#include "renderer.h"
#include "shaders.h"
#include "../platform/platform.h"
#include <algorithm>
#include <cstdio>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_THREAD_LOCALS
#include "../../third_party/stb_image.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "../../third_party/stb_truetype.h"

static const int SHADOW = 1024;

static unsigned compile(unsigned type, const std::string& src) {
    unsigned s = glCreateShader(type); const char* p = src.c_str(); glShaderSource(s, 1, &p, nullptr); glCompileShader(s); int ok = 0; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char b[2048] = {}; glGetShaderInfoLog(s, 2047, nullptr, b); plat::log(b); }
    return s;
}

Renderer::Prog Renderer::build(const char* vs, const char* fs, bool lit, bool hq) {
    std::string head = GLSL_HEAD; if (hq) head += "#define HIGHQ\n";
    Prog p; p.id = glCreateProgram(); unsigned a = compile(GL_VERTEX_SHADER, head + vs), b = compile(GL_FRAGMENT_SHADER, head + (lit ? FS_LIGHT : "") + fs);
    glAttachShader(p.id, a); glAttachShader(p.id, b); glLinkProgram(p.id); int ok = 0; glGetProgramiv(p.id, GL_LINK_STATUS, &ok);
    if (!ok) { char t[2048] = {}; glGetProgramInfoLog(p.id, 2047, nullptr, t); plat::log(t); }
    glDeleteShader(a); glDeleteShader(b); auto u = [&](const char* n) { return glGetUniformLocation(p.id, n); };
    p.vp = u("uVP"); p.model = u("uModel"); p.bones = u("uBones"); p.cam = u("uCam"); p.amb = u("uAmb"); p.ambdn = u("uAmbDn"); p.fog = u("uFog"); p.lp = u("uLP"); p.lc = u("uLC");
    p.spp = u("uSpP"); p.spd = u("uSpD"); p.spc = u("uSpC"); p.spvp = u("uSpVP"); p.misc = u("uMisc"); p.nl = u("uNL"); p.tint = u("uTint"); p.p = u("uP"); p.q = u("uQ"); p.tex = u("uTex");
    glUseProgram(p.id); glUniform1i(p.tex, 0); glUniform1i(u("uAlb"), 1); glUniform1i(u("uNrmT"), 2); glUniform1i(u("uShadow"), 3); glUniform1i(u("uBloom"), 1);
    return p;
}

void Renderer::compileAll() {
    bool hq = q_ >= 1;
    world_ = build(VS_WORLD, FS_WORLD, true, hq); skin_ = build(VS_SKIN, FS_SKIN, true, hq); depth_ = build(VS_WORLD, FS_DEPTH, false, hq); depthSkin_ = build(VS_SKIN, FS_DEPTH_SKIN, false, hq);
    sprite_ = build(VS_SPRITE, FS_SPRITE, true, false); bloom_ = build(VS_FULL, FS_BLOOM, false, hq); post_ = build(VS_FULL, FS_POST, false, hq); ui_ = build(VS_UI, FS_UI, false, hq);
}

static void texParams(unsigned target, int minf, int mag, int wrap) {
    glTexParameteri(target, GL_TEXTURE_MIN_FILTER, minf); glTexParameteri(target, GL_TEXTURE_MAG_FILTER, mag); glTexParameteri(target, GL_TEXTURE_WRAP_S, wrap); glTexParameteri(target, GL_TEXTURE_WRAP_T, wrap);
}

bool Renderer::init() {
    // fresh ids every time: on Android the context can be lost and the whole thing rebuilt
    layerA_ = layerN_ = msFbo_ = fbo_ = 0; lights_.clear(); sp_.clear(); uiv_.clear();
    compileAll(); glPixelStorei(GL_UNPACK_ALIGNMENT, 1); glEnable(GL_CULL_FACE); glEnable(GL_DEPTH_TEST); glCullFace(GL_BACK);
    glGenVertexArrays(1, &emptyVao_);
    glGenTextures(1, &shadowTex_); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, shadowTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, SHADOW, SHADOW, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr); texParams(GL_TEXTURE_2D, GL_LINEAR, GL_LINEAR, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glGenFramebuffers(1, &shadowFbo_); glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowTex_, 0);

    glGenVertexArrays(1, &spVao_); glGenBuffers(1, &spVbo_); glBindVertexArray(spVao_); glBindBuffer(GL_ARRAY_BUFFER, spVbo_);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0); glEnableVertexAttribArray(2); glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)16);
    glEnableVertexAttribArray(3); glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex), (void*)24);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 4, GL_BYTE, GL_TRUE, sizeof(Vertex), (void*)12); glEnableVertexAttribArray(4); glVertexAttribPointer(4, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex), (void*)28);
    glGenVertexArrays(1, &uiVao_); glGenBuffers(1, &uiVbo_); glBindVertexArray(uiVao_); glBindBuffer(GL_ARRAY_BUFFER, uiVbo_);
    const int st = 12 * 4; int off[4] = {0, 8, 16, 32}, n[4] = {2, 2, 4, 4}; for (int i = 0; i < 4; i++) { glEnableVertexAttribArray(i); glVertexAttribPointer(i, n[i], GL_FLOAT, GL_FALSE, st, (void*)(size_t)off[i]); }
    glBindVertexArray(0); return fonts();
}

bool Renderer::fonts() {
    std::vector<uint8_t> bmp(1024 * 1024);
    const char* f[2] = {"font/BarlowCondensed-Medium.ttf", "font/BarlowCondensed-SemiBold.ttf"};
    for (int k = 0; k < 2; k++) {
        auto d = plat::readAsset(f[k]); if (d.empty()) return false; stbtt_fontinfo fi; if (!stbtt_InitFont(&fi, d.data(), 0)) return false;
        const float px = 64; float s = stbtt_ScaleForPixelHeight(&fi, px); int x = 1, y = 1 + k * 512, row = 0;
        for (int c = 0; c < 96; c++) {
            int cp = c == 95 ? 0x2022 : 32 + c, x0, y0, x1, y1, adv, lsb; stbtt_GetCodepointHMetrics(&fi, cp, &adv, &lsb); stbtt_GetCodepointBitmapBox(&fi, cp, s, s, &x0, &y0, &x1, &y1);
            int w = x1 - x0, h = y1 - y0; if (x + w + 2 > 1024) { x = 1; y += row + 2; row = 0; }
            if (w > 0) stbtt_MakeCodepointBitmap(&fi, &bmp[y * 1024 + x], w, h, 1024, s, s, cp);
            glyph_[k][c] = {x / 1024.f, y / 1024.f, (x + w) / 1024.f, (y + h) / 1024.f, x0 / px, y0 / px, w / px, h / px, adv * s / px}; x += w + 2; row = std::max(row, h);
        }
    }
    glGenTextures(1, &fontTex_); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, fontTex_); glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, 1024, 1024, 0, GL_RED, GL_UNSIGNED_BYTE, bmp.data());
    glGenerateMipmap(GL_TEXTURE_2D); texParams(GL_TEXTURE_2D, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR, GL_CLAMP_TO_EDGE); return true;
}

void Renderer::setQuality(int q) { if (q == q_) return; q_ = q; compileAll(); buildTargets(); }
void Renderer::resize(int w, int h) { if (w == w_ && h == h_ && fbo_) return; w_ = std::max(w, 1); h_ = std::max(h, 1); buildTargets(); }

void Renderer::buildTargets() {
    if (fbo_) { glDeleteFramebuffers(1, &fbo_); glDeleteTextures(1, &col_); glDeleteRenderbuffers(1, &dep_); glDeleteFramebuffers(2, blFbo_); glDeleteTextures(2, blTex_); }
    if (msFbo_) { glDeleteFramebuffers(1, &msFbo_); glDeleteRenderbuffers(1, &msCol_); glDeleteRenderbuffers(1, &msDep_); msFbo_ = 0; }
    float cap[3] = {540, 720, 1080}, s = std::min(1.f, cap[q_] / std::min(w_, h_)); rw_ = std::max(8, int(w_ * s)); rh_ = std::max(8, int(h_ * s));
    auto tex = [&](unsigned& t, int w, int h) { glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr); texParams(GL_TEXTURE_2D, GL_LINEAR, GL_LINEAR, GL_CLAMP_TO_EDGE); };
    glActiveTexture(GL_TEXTURE0); tex(col_, rw_, rh_); glGenFramebuffers(1, &fbo_); glBindFramebuffer(GL_FRAMEBUFFER, fbo_); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, col_, 0);
    glGenRenderbuffers(1, &dep_); glBindRenderbuffer(GL_RENDERBUFFER, dep_); glRenderbufferStorageMultisample(GL_RENDERBUFFER, 0, GL_DEPTH_COMPONENT24, rw_, rh_); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, dep_);
    if (q_ >= 1) {
        glGenFramebuffers(1, &msFbo_); glBindFramebuffer(GL_FRAMEBUFFER, msFbo_); int sm = q_ == 2 ? 4 : 2;
        glGenRenderbuffers(1, &msCol_); glBindRenderbuffer(GL_RENDERBUFFER, msCol_); glRenderbufferStorageMultisample(GL_RENDERBUFFER, sm, GL_RGBA8, rw_, rh_); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msCol_);
        glGenRenderbuffers(1, &msDep_); glBindRenderbuffer(GL_RENDERBUFFER, msDep_); glRenderbufferStorageMultisample(GL_RENDERBUFFER, sm, GL_DEPTH_COMPONENT24, rw_, rh_); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, msDep_);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) { glDeleteFramebuffers(1, &msFbo_); msFbo_ = 0; }   // some drivers refuse; carry on without msaa
    }
    glGenFramebuffers(2, blFbo_);
    for (int i = 0; i < 2; i++) { tex(blTex_[i], std::max(1, rw_ / 4), std::max(1, rh_ / 4)); glBindFramebuffer(GL_FRAMEBUFFER, blFbo_[i]); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, blTex_[i], 0); }
}

bool Renderer::loadLayer(int i, const char* path) {
    int S = q_ == 0 ? 512 : 1024, NS = 512, lv = 1; while ((S >> lv) > 0) lv++; int nlv = 1; while ((NS >> nlv) > 0) nlv++;
    if (!layerA_) {
        glGenTextures(1, &layerA_); glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D_ARRAY, layerA_); glTexStorage3D(GL_TEXTURE_2D_ARRAY, lv, GL_RGBA8, S, S, L_COUNT);
        glGenTextures(1, &layerN_); glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D_ARRAY, layerN_); glTexStorage3D(GL_TEXTURE_2D_ARRAY, nlv, GL_RGBA8, NS, NS, L_COUNT);
    }
    auto f = plat::readAsset(path); int w = 0, h = 0, n; uint8_t* px = f.empty() ? nullptr : stbi_load_from_memory(f.data(), int(f.size()), &w, &h, &n, 4);
    if (!px || w != 1024 || h != 1024) { plat::log(path); if (px) stbi_image_free(px); return false; }
    auto lum = [&](int x, int y) { const uint8_t* p = px + ((y & 1023) * 1024 + (x & 1023)) * 4; return (p[0] * 3 + p[1] * 6 + p[2]) * .1f; };
    // height from luminance -> normals at half res, brightness -> gloss variation in alpha
    std::vector<uint8_t> nm(NS * NS * 4); const float k = i == L_GRAVEL ? 5.f : i == L_PANEL || i == L_PLAIN ? 1.6f : 3.f;
    for (int y = 0; y < NS; y++) for (int x = 0; x < NS; x++) {
        int X = x * 2, Y = y * 2; float dx = (lum(X + 2, Y) - lum(X - 2, Y) + lum(X + 1, Y) - lum(X - 1, Y)) * k / 255.f, dy = (lum(X, Y + 2) - lum(X, Y - 2) + lum(X, Y + 1) - lum(X, Y - 1)) * k / 255.f;
        Vec3 v = normalize({-dx, -dy, 1}); uint8_t* o = &nm[(y * NS + x) * 4]; o[0] = uint8_t(v.x * 127 + 128); o[1] = uint8_t(v.y * 127 + 128); o[2] = uint8_t(v.z * 127 + 128); o[3] = 255;
    }
    double avg = 0; for (int j = 0; j < 1024 * 1024; j += 37) avg += lum(j & 1023, j >> 10); avg /= (1024 * 1024 / 37);
    for (int y = 0; y < 1024; y++) for (int x = 0; x < 1024; x++) { float l = lum(x, y); px[(y * 1024 + x) * 4 + 3] = uint8_t(clampf(150 + (l - float(avg)) * 1.6f, 20, 255)); }
    if (S == 512) for (int y = 0; y < 512; y++) for (int x = 0; x < 512; x++) for (int c = 0; c < 4; c++)
        px[(y * 512 + x) * 4 + c] = uint8_t((px[(y * 2 * 1024 + x * 2) * 4 + c] + px[(y * 2 * 1024 + x * 2 + 1) * 4 + c] + px[((y * 2 + 1) * 1024 + x * 2) * 4 + c] + px[((y * 2 + 1) * 1024 + x * 2 + 1) * 4 + c]) / 4);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D_ARRAY, layerA_); glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, i, S, S, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D_ARRAY, layerN_); glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, i, NS, NS, 1, GL_RGBA, GL_UNSIGNED_BYTE, nm.data());
    stbi_image_free(px); return true;
}

void Renderer::finishLayers() {
    for (int i = 0; i < 2; i++) { glActiveTexture(GL_TEXTURE1 + i); glBindTexture(GL_TEXTURE_2D_ARRAY, i ? layerN_ : layerA_); glGenerateMipmap(GL_TEXTURE_2D_ARRAY); texParams(GL_TEXTURE_2D_ARRAY, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR, GL_REPEAT); }
}

unsigned Renderer::loadTexture(const char* path, const char* alphaPath, int ax, int ay) {
    auto f = plat::readAsset(path); int w = 0, h = 0, n; uint8_t* px = f.empty() ? nullptr : stbi_load_from_memory(f.data(), int(f.size()), &w, &h, &n, 4); if (!px) { plat::log(path); return 0; }
    if (alphaPath) {
        auto g = plat::readAsset(alphaPath); int aw = 0, ah = 0; uint8_t* a = g.empty() ? nullptr : stbi_load_from_memory(g.data(), int(g.size()), &aw, &ah, &n, 1);
        if (a) { for (int y = 0; y < ah && y + ay < h; y++) for (int x = 0; x < aw && x + ax < w; x++) px[((y + ay) * w + x + ax) * 4 + 3] = a[y * aw + x]; stbi_image_free(a); }
    }
    if (q_ < 2 && alphaPath) {   // passengers at half size below High, that is 8 MB less each
        int W = w / 2, H = h / 2; for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) for (int c = 0; c < 4; c++)
            px[(y * W + x) * 4 + c] = uint8_t((px[(y * 2 * w + x * 2) * 4 + c] + px[(y * 2 * w + x * 2 + 1) * 4 + c] + px[((y * 2 + 1) * w + x * 2) * 4 + c] + px[((y * 2 + 1) * w + x * 2 + 1) * 4 + c]) / 4); w = W; h = H;
    }
    unsigned t; glGenTextures(1, &t); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, t); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glGenerateMipmap(GL_TEXTURE_2D); texParams(GL_TEXTURE_2D, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR, GL_CLAMP_TO_EDGE); stbi_image_free(px); return t;
}

Mesh Renderer::upload(const MeshBuilder& b) {
    Mesh m; if (b.idx.empty()) return m; m.count = int(b.idx.size()); glGenVertexArrays(1, &m.vao); glBindVertexArray(m.vao); glGenBuffers(1, &m.vbo); glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
    glBufferData(GL_ARRAY_BUFFER, b.v.size() * sizeof(Vertex), b.v.data(), GL_STATIC_DRAW); glGenBuffers(1, &m.ibo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m.ibo); glBufferData(GL_ELEMENT_ARRAY_BUFFER, b.idx.size() * 4, b.idx.data(), GL_STATIC_DRAW);
    const int s = sizeof(Vertex); for (int i = 0; i < 5; i++) glEnableVertexAttribArray(i);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, s, (void*)0); glVertexAttribPointer(1, 4, GL_BYTE, GL_TRUE, s, (void*)12); glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, s, (void*)16);
    glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, s, (void*)24); glVertexAttribPointer(4, 4, GL_UNSIGNED_BYTE, GL_TRUE, s, (void*)28); glBindVertexArray(0); return m;
}

Mesh Renderer::uploadSkin(const SkinVertex* v, int nv, const uint16_t* i, int ni) {
    Mesh m; m.count = ni; glGenVertexArrays(1, &m.vao); glBindVertexArray(m.vao); glGenBuffers(1, &m.vbo); glBindBuffer(GL_ARRAY_BUFFER, m.vbo); glBufferData(GL_ARRAY_BUFFER, nv * sizeof(SkinVertex), v, GL_STATIC_DRAW);
    glGenBuffers(1, &m.ibo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m.ibo); glBufferData(GL_ELEMENT_ARRAY_BUFFER, ni * 2, i, GL_STATIC_DRAW);
    const int s = sizeof(SkinVertex); for (int k = 0; k < 5; k++) glEnableVertexAttribArray(k);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, s, (void*)0); glVertexAttribPointer(1, 4, GL_BYTE, GL_TRUE, s, (void*)12); glVertexAttribPointer(2, 2, GL_UNSIGNED_SHORT, GL_TRUE, s, (void*)16);
    glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, GL_FALSE, s, (void*)20); glVertexAttribPointer(4, 4, GL_UNSIGNED_BYTE, GL_TRUE, s, (void*)24); glBindVertexArray(0); return m;
}

void Renderer::use(Prog& p) {
    if (cur_ == &p) return; cur_ = &p; glUseProgram(p.id); if (shadowPass_) { glUniformMatrix4fv(p.vp, 1, GL_FALSE, spVP_.m); return; }
    frameUniforms(p, *frame_, time_);
}

void Renderer::frameUniforms(Prog& p, const Frame& f, float time) {
    glUniformMatrix4fv(p.vp, 1, GL_FALSE, vp_.m); glUniform4f(p.cam, f.eye.x, f.eye.y, f.eye.z, 1); glUniform4f(p.amb, f.ambUp.x, f.ambUp.y, f.ambUp.z, 0); glUniform4f(p.ambdn, f.ambDn.x, f.ambDn.y, f.ambDn.z, 0);
    glUniform4f(p.fog, f.fog.x, f.fog.y, f.fog.z, f.fogK); const Spot& s = f.spot; glUniform4f(p.spp, s.p.x, s.p.y, s.p.z, s.r); glUniform4f(p.spd, s.d.x, s.d.y, s.d.z, s.cosOuter);
    glUniform4f(p.spc, s.c.x, s.c.y, s.c.z, s.on ? s.falloff : 0.f); glUniformMatrix4fv(p.spvp, 1, GL_FALSE, spVP_.m); glUniform4f(p.misc, time, 0, 0, f.exposure);
    float lp[32] = {}, lc[32] = {}; int n = std::min<int>(8, int(lights_.size()));
    for (int i = 0; i < n; i++) { const Light& l = lights_[i]; lp[i * 4] = l.p.x; lp[i * 4 + 1] = l.p.y; lp[i * 4 + 2] = l.p.z; lp[i * 4 + 3] = l.r; lc[i * 4] = l.c.x; lc[i * 4 + 1] = l.c.y; lc[i * 4 + 2] = l.c.z; }
    if (p.nl >= 0) { glUniform1i(p.nl, n); glUniform4fv(p.lp, 8, lp); glUniform4fv(p.lc, 8, lc); }
}

void Renderer::beginShadow(const Frame& f, float) {
    const Spot& s = f.spot; Vec3 up = std::fabs(s.d.y) > .9f ? Vec3{0, 0, 1} : Vec3{0, 1, 0}; float fov = std::min(2.4f, 2 * std::acos(clampf(s.cosOuter, .1f, .999f)) + .06f);
    spVP_ = perspective(fov, 1, .09f, s.r) * lookAt(s.p, s.p + s.d, up); shadowPass_ = true; cur_ = nullptr; drawCalls = 0;
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_); glViewport(0, 0, SHADOW, SHADOW); glDepthMask(GL_TRUE); glEnable(GL_DEPTH_TEST); glEnable(GL_CULL_FACE); glClear(GL_DEPTH_BUFFER_BIT); glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(1.5f, 3.f);
}

void Renderer::beginMain(const Frame& f, float time) {
    shadowPass_ = false; cur_ = nullptr; frame_ = &f; time_ = time; glDisable(GL_POLYGON_OFFSET_FILL);
    Vec3 d = normalize(f.look), r = normalize(cross(d, {0, 1, 0})), up = normalize(cross(r, d) + r * std::sin(f.roll));
    vp_ = perspective(f.fov * DEG, float(rw_) / rh_, .045f, 420.f) * lookAt(f.eye, f.eye + d, up);
    glBindFramebuffer(GL_FRAMEBUFFER, msFbo_ ? msFbo_ : fbo_); glViewport(0, 0, rw_, rh_); glDisable(GL_BLEND); glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glEnable(GL_CULL_FACE);
    Vec3 g{std::pow(f.fog.x, .45f), std::pow(f.fog.y, .45f), std::pow(f.fog.z, .45f)}; glClearColor(g.x * .8f, g.y * .8f, g.z * .8f, 0); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D_ARRAY, layerA_); glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D_ARRAY, layerN_); glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, shadowTex_); glActiveTexture(GL_TEXTURE0);
}

void Renderer::lights(const Light* l, int n) { lights_.assign(l, l + n); cur_ = nullptr; }

void Renderer::draw(const Mesh& m, const Mat4& model, bool glass) {
    if (!m.count) return; Prog& p = shadowPass_ ? depth_ : world_; use(p); glUniformMatrix4fv(p.model, 1, GL_FALSE, model.m);
    if (glass) { glUniform4f(p.misc, time_, 0, 1, frame_->exposure); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE); glDisable(GL_CULL_FACE); }
    glBindVertexArray(m.vao); glDrawElements(GL_TRIANGLES, m.count, GL_UNSIGNED_INT, nullptr); drawCalls++;
    if (glass) { glUniform4f(p.misc, time_, 0, 0, frame_->exposure); glDisable(GL_BLEND); glDepthMask(GL_TRUE); glEnable(GL_CULL_FACE); }
}

void Renderer::drawSkin(const Mesh& m, int first, int count, unsigned tex, const float* bones, Vec3 tint, float flash, float eyes) {
    Prog& p = shadowPass_ ? depthSkin_ : skin_; use(p); glUniform4fv(p.bones, 75, bones); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tex);
    if (!shadowPass_) { glUniform4f(p.tint, tint.x, tint.y, tint.z, flash); glUniform4f(p.misc, time_, eyes, 0, frame_->exposure); }
    glDisable(GL_CULL_FACE); glBindVertexArray(m.vao); glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_SHORT, (void*)(size_t)(first * 2)); glEnable(GL_CULL_FACE); drawCalls++;
}

void Renderer::sprite(Vec3 c, Vec3 r, Vec3 u, const float* uv, Vec3 col, float a, float gloss, float glow) {
    Vec3 n = normalize(cross(r, u));
    auto b = [](float f) { return uint8_t(sat(f) * 255); }; Vec3 p[4] = {c - r - u, c + r - u, c + r + u, c - r + u}; float U[4] = {uv[0], uv[2], uv[2], uv[0]}, V[4] = {uv[3], uv[3], uv[1], uv[1]}; const int o[6] = {0, 1, 2, 0, 2, 3};
    for (int i : o) { Vertex v{}; v.p = p[i]; v.u = U[i]; v.v = V[i]; v.col[0] = b(col.x); v.col[1] = b(col.y); v.col[2] = b(col.z); v.col[3] = b(a); v.n[0] = int8_t(n.x * 127); v.n[1] = int8_t(n.y * 127); v.n[2] = int8_t(n.z * 127); v.mat[1] = b(gloss); v.mat[2] = b(glow); sp_.push_back(v); }
}

void Renderer::flushSprites() {
    if (sp_.empty()) return; use(sprite_); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, decalTex); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE); glDisable(GL_CULL_FACE);
    glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1.f, -2.f); glBindVertexArray(spVao_); glBindBuffer(GL_ARRAY_BUFFER, spVbo_); glBufferData(GL_ARRAY_BUFFER, sp_.size() * sizeof(Vertex), sp_.data(), GL_DYNAMIC_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, int(sp_.size())); glDisable(GL_POLYGON_OFFSET_FILL); glDisable(GL_BLEND); glDepthMask(GL_TRUE); glEnable(GL_CULL_FACE); sp_.clear(); drawCalls++;
}

void Renderer::endMain(const Frame& f, float time) {
    if (msFbo_) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, msFbo_); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo_); glBlitFramebuffer(0, 0, rw_, rh_, 0, 0, rw_, rh_, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        GLenum at[2] = {GL_COLOR_ATTACHMENT0, GL_DEPTH_ATTACHMENT}; glInvalidateFramebuffer(GL_READ_FRAMEBUFFER, 2, at);
    }
    glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glDisable(GL_BLEND); glBindVertexArray(emptyVao_); int bw = std::max(1, rw_ / 4), bh = std::max(1, rh_ / 4); glViewport(0, 0, bw, bh);
    glUseProgram(bloom_.id); glActiveTexture(GL_TEXTURE0);
    glBindFramebuffer(GL_FRAMEBUFFER, blFbo_[0]); glBindTexture(GL_TEXTURE_2D, col_); glUniform4f(bloom_.p, 1.6f / bw, 0, 1, 0); glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindFramebuffer(GL_FRAMEBUFFER, blFbo_[1]); glBindTexture(GL_TEXTURE_2D, blTex_[0]); glUniform4f(bloom_.p, 0, 1.6f / bh, 0, 0); glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, w_, h_); glUseProgram(post_.id); glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, blTex_[1]); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, col_);
    glUniform4f(post_.p, time - std::floor(time / 64) * 64, f.hurt, f.letterbox, f.fade); glUniform4f(post_.q, f.blur, float(w_) / h_, f.desat, f.aberration); glDrawArrays(GL_TRIANGLES, 0, 3); cur_ = nullptr;
}

Vec3 Renderer::project(Vec3 p) const {
    const float* m = vp_.m; float w = m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15]; if (w < .05f) return {0, 0, -1};
    Vec3 q = vp_.point(p); return {(q.x / w * .5f + .5f) * w_, (.5f - q.y / w * .5f) * h_, w};
}

// ---- 2d ----
void Renderer::uiQuad(const Vec2 p[4], const Vec2 uv[4], uint32_t c, Vec2 half, float r, float b) {
    float C[4] = {(c >> 24 & 255) / 255.f, (c >> 16 & 255) / 255.f, (c >> 8 & 255) / 255.f, (c & 255) / 255.f}; const int o[6] = {0, 1, 2, 0, 2, 3};
    for (int i : o) { float v[12] = {p[i].x, p[i].y, uv[i].x, uv[i].y, C[0], C[1], C[2], C[3], half.x, half.y, r, b}; uiv_.insert(uiv_.end(), v, v + 12); }
}
void Renderer::uiRect(float x, float y, float w, float h, uint32_t c, float r, float b) {
    float hw = w * .5f, hh = h * .5f; r = std::min(r, std::min(hw, hh)); float e = 1; Vec2 p[4] = {{x - e, y - e}, {x + w + e, y - e}, {x + w + e, y + h + e}, {x - e, y + h + e}}, u[4] = {{-hw - e, -hh - e}, {hw + e, -hh - e}, {hw + e, hh + e}, {-hw - e, hh + e}}; uiQuad(p, u, c, {hw, hh}, r, b);
}
void Renderer::uiLine(float x0, float y0, float x1, float y1, float w, uint32_t c) {
    float dx = x1 - x0, dy = y1 - y0, L = std::sqrt(dx * dx + dy * dy); if (L < 1e-3f) return; dx /= L; dy /= L; float hl = L * .5f + w * .5f, hw = w * .5f, cx = (x0 + x1) * .5f, cy = (y0 + y1) * .5f, a = hl + 1, b = hw + 1;
    Vec2 u[4] = {{-a, -b}, {a, -b}, {a, b}, {-a, b}}, p[4]; for (int i = 0; i < 4; i++) p[i] = {cx + dx * u[i].x - dy * u[i].y, cy + dy * u[i].x + dx * u[i].y}; uiQuad(p, u, c, {hl, hw}, hw, 0);
}
float Renderer::textWidth(float s, const char* t, int f) { float w = 0; for (; *t; t++) { int c = (unsigned char)*t - 32; if (c >= 0 && c < 96) w += glyph_[f][c].adv * s; } return w; }
float Renderer::uiText(float x, float y, float s, const char* t, uint32_t c, int al, int f) {
    float w = textWidth(s, t, f); if (al) x -= al == 1 ? w * .5f : w; float base = y + s * .76f;
    for (; *t; t++) { int k = (unsigned char)*t - 32; if (k < 0 || k >= 96) continue; const Glyph& g = glyph_[f][k];
        if (g.w > 0) { float X = x + g.xo * s, Y = base + g.yo * s; Vec2 p[4] = {{X, Y}, {X + g.w * s, Y}, {X + g.w * s, Y + g.h * s}, {X, Y + g.h * s}}, u[4] = {{g.u0, g.v0}, {g.u1, g.v0}, {g.u1, g.v1}, {g.u0, g.v1}}; uiQuad(p, u, c, {}, 0, -1); }
        x += g.adv * s; }
    return w;
}
void Renderer::uiFlush() {
    if (uiv_.empty()) return; glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, w_, h_); glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(ui_.id); glUniform4f(ui_.p, 2.f / w_, 2.f / h_, 0, 0); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, fontTex_); glBindVertexArray(uiVao_); glBindBuffer(GL_ARRAY_BUFFER, uiVbo_);
    glBufferData(GL_ARRAY_BUFFER, uiv_.size() * 4, uiv_.data(), GL_DYNAMIC_DRAW); glDrawArrays(GL_TRIANGLES, 0, int(uiv_.size() / 12)); glDisable(GL_BLEND); uiv_.clear(); cur_ = nullptr;
}
