// The web build's doorway. Everything the JavaScript side calls lives here, and these are the only
// C++ calls out to it: assets are fetched, the save lives in localStorage, sound reaches the speakers
// through a buffer the page pulls each audio tick. The rest of the game does not know it is in a tab.
#include "../game/game.h"
#include "../game/audio.h"
#include "../platform/platform.h"
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#define JSI(name) __attribute__((import_module("env"), import_name(#name))) name
extern "C" {
// imported from the page (env module)
void JSI(js_log)(const char* m); void JSI(js_vibrate)(int ms); void JSI(js_quit)(); int JSI(js_isTouch)();
void JSI(js_readAsset)(const char* path, unsigned* out);     // out[0] = pointer, out[1] = length
unsigned JSI(js_loadSave)(unsigned* out); void JSI(js_storeSave)(const char* data, unsigned len);
// exported to the page
__attribute__((export_name("walloc"))) void* walloc(size_t n) { return malloc(n); }
__attribute__((export_name("wfree"))) void wfree(void* p) { free(p); }
}

namespace plat {
std::vector<uint8_t> readAsset(const char* p) {
    unsigned o[2] = {0, 0}; js_readAsset(p, o); std::vector<uint8_t> v(o[1]);
    if (o[1]) memcpy(v.data(), (const void*)(size_t)o[0], o[1]); free((void*)(size_t)o[0]); return v;
}
std::string loadSave() { unsigned o[2] = {0, 0}; unsigned p = js_loadSave(o); std::string s; if (p && o[1]) s.assign((const char*)p, o[1]); free((void*)(size_t)p); return s; }
void storeSave(const std::string& s) { js_storeSave(s.data(), (unsigned)s.size()); }
void vibrate(int ms) { js_vibrate(ms); } void log(const char* m) { js_log(m); } void quit() { js_quit(); } bool isTouch() { return js_isTouch() != 0; }
}

static Game G;
static bool booted = false, audioReady = false;

extern "C" {
__attribute__((export_name("g_init"))) void g_init(int quality, int touch) {
    if (!booted) { if (!audioReady) { audio::init(48000); audioReady = true; } G.init(quality, touch != 0); booted = true; }
}
__attribute__((export_name("g_resize"))) void g_resize(int w, int h) { G.resize(w, h); }
__attribute__((export_name("g_frame"))) void g_frame(float dt) { G.frame(dt); }
__attribute__((export_name("g_pointer"))) void g_pointer(int id, float x, float y, int phase) { G.pointer(id, x, y, phase); }
__attribute__((export_name("g_mouseLook"))) void g_mouseLook(float dx, float dy) { G.mouseLook(dx, dy); }
__attribute__((export_name("g_key"))) void g_key(int k, int down) { G.key(k, down != 0); }
__attribute__((export_name("g_wantsMouse"))) int g_wantsMouse() { return G.wantsMouse() ? 1 : 0; }
__attribute__((export_name("g_suspend"))) void g_suspend() { G.suspend(); }
__attribute__((export_name("g_back"))) void g_back() { G.back(); }
__attribute__((export_name("g_contextLost"))) void g_contextLost() { G.contextLost(); }
__attribute__((export_name("g_loading"))) int g_loading() { return G.loading() ? 1 : 0; }
__attribute__((export_name("g_state"))) int g_state() { return (int)G.state(); }
__attribute__((export_name("g_act"))) int g_act() { return G.act(); }
__attribute__((export_name("g_beat"))) int g_beat() { return G.beat(); }
__attribute__((export_name("g_objective"))) const char* g_objective() { return G.objective.c_str(); }
__attribute__((export_name("g_audio"))) void g_audio(float* buf, int frames) { audio::render(buf, frames); }
__attribute__((export_name("g_audioInit"))) void g_audioInit(int rate) { if (!audioReady) { audio::init(rate); audioReady = true; } }
// the page and the screenshot tool poke at these, exactly like the headless test does
__attribute__((export_name("g_startAct"))) void g_startAct(int a) { G.startAct(a); }
__attribute__((export_name("g_newGame"))) void g_newGame() { G.newGame(); }
__attribute__((export_name("g_use"))) void g_use() { G.use(); }
__attribute__((export_name("g_skipCine"))) void g_skipCine() { G.skipCine(); }
__attribute__((export_name("g_choose"))) void g_choose(int i) { G.choose(i); }
__attribute__((export_name("g_god"))) void g_god(int on) { G.god = on != 0; }
__attribute__((export_name("g_setTouch"))) void g_setTouch(int t) { G.setTouch(t != 0); }
__attribute__((export_name("g_attack"))) void g_attack() { G.attack(); }
}
int main() { return 0; }       // runs the static constructors; the page drives everything after
