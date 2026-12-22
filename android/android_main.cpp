// The Android build: ANativeActivity with no Java, EGL for the surface, OpenSL for the sound.
// Everything the game asks of a platform is answered here; the rest of the code is shared with
// the browser and the headless test.
#include "glue.h"
#include "../src/game/game.h"
#include "../src/game/audio.h"
#include "../src/platform/platform.h"
#include <android/log.h>
#include <android/native_window.h>
#include <android/asset_manager.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#include <chrono>
#include <cstring>
#include <string>
#include <vector>
#include <cstdio>

#ifndef EGL_OPENGL_ES3_BIT_KHR
#define EGL_OPENGL_ES3_BIT_KHR 0x0040
#endif

static AndroidApp* gApp = nullptr;
static AAssetManager* gAssets = nullptr;
static std::string gSavePath;
static Game game;
static bool gameInited = false, paused = true;

// ---- EGL ----
static EGLDisplay eglDpy = EGL_NO_DISPLAY;
static EGLContext eglCtx = EGL_NO_CONTEXT;
static EGLSurface eglSurf = EGL_NO_SURFACE;
static EGLConfig eglCfg = nullptr;
static int winW = 1, winH = 1;

static void eglContext() {
    if (eglDpy != EGL_NO_DISPLAY) return;
    eglDpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    eglInitialize(eglDpy, nullptr, nullptr);
    const EGLint attr[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT_KHR, EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
                           EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
                           EGL_DEPTH_SIZE, 24, EGL_NONE};
    EGLint n = 0;
    eglChooseConfig(eglDpy, attr, &eglCfg, 1, &n);
    const EGLint ctxAttr[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    eglCtx = eglCreateContext(eglDpy, eglCfg, EGL_NO_CONTEXT, ctxAttr);
}

static void eglSurface(ANativeWindow* win) {
    eglContext();
    if (eglSurf != EGL_NO_SURFACE) { eglMakeCurrent(eglDpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT); eglDestroySurface(eglDpy, eglSurf); eglSurf = EGL_NO_SURFACE; }
    if (!win) return;
    eglSurf = eglCreateWindowSurface(eglDpy, eglCfg, win, nullptr);
    eglMakeCurrent(eglDpy, eglSurf, eglSurf, eglCtx);
    eglSwapInterval(eglDpy, 1);
    winW = ANativeWindow_getWidth(win);
    winH = ANativeWindow_getHeight(win);
    if (winW < 1) winW = 1;
    if (winH < 1) winH = 1;
}

static void eglTeardown() {
    if (eglDpy == EGL_NO_DISPLAY) return;
    eglMakeCurrent(eglDpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (eglSurf != EGL_NO_SURFACE) eglDestroySurface(eglDpy, eglSurf);
    if (eglCtx != EGL_NO_CONTEXT) eglDestroyContext(eglDpy, eglCtx);
    eglTerminate(eglDpy);
    eglDpy = EGL_NO_DISPLAY; eglCtx = EGL_NO_CONTEXT; eglSurf = EGL_NO_SURFACE;
}

// ---- audio: OpenSL buffer queue pulling from the game's mixer ----
static SLObjectItf slEngineObj = nullptr, slMixObj = nullptr, slPlayerObj = nullptr;
static SLPlayItf slPlayer = nullptr;
static SLAndroidSimpleBufferQueueItf slQueue = nullptr;
static int16_t slBuf[2][4096 * 2];
static int slCur = 0;

static void slFill(SLAndroidSimpleBufferQueueItf q, void*) {
    float tmp[4096 * 2];
    audio::render(tmp, 4096);
    int16_t* b = slBuf[slCur];
    for (int i = 0; i < 4096 * 2; i++) {
        float v = tmp[i] * 32767.f;
        b[i] = (int16_t)(v > 32767.f ? 32767.f : v < -32768.f ? -32768.f : v);
    }
    slCur ^= 1;
    (*q)->Enqueue(q, b, sizeof slBuf[0]);
}

static void slStart() {
    if (slEngineObj) return;
    if (slCreateEngine(&slEngineObj, 0, nullptr, 0, nullptr, 0) != SL_RESULT_SUCCESS) return;
    (*slEngineObj)->Realize(slEngineObj, SL_BOOLEAN_FALSE);
    SLEngineItf engine;
    (*slEngineObj)->GetInterface(slEngineObj, SL_IID_ENGINE, &engine);
    if ((*engine)->CreateOutputMix(engine, &slMixObj, 0, nullptr, nullptr) != SL_RESULT_SUCCESS) return;
    (*slMixObj)->Realize(slMixObj, SL_BOOLEAN_FALSE);

    SLDataLocator_AndroidSimpleBufferQueue loc = {SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE, 2};
    SLDataFormat_PCM fmt;
    fmt.formatType = SL_DATAFORMAT_PCM;
    fmt.numChannels = 2;
    fmt.samplesPerSec = 48000 * 1000;                  // millihertz
    fmt.bitsPerSample = SL_PCMSAMPLEFORMAT_FIXED_16;
    fmt.containerSize = SL_PCMSAMPLEFORMAT_FIXED_16;
    fmt.channelMask = SL_SPEAKER_FRONT_LEFT | SL_SPEAKER_FRONT_RIGHT;
    fmt.endianness = SL_BYTEORDER_LITTLEENDIAN;
    SLDataSource src = {&loc, &fmt};
    SLDataLocator_OutputMix locMix = {SL_DATALOCATOR_OUTPUTMIX, slMixObj};
    SLDataSink sink = {&locMix, nullptr};
    const SLInterfaceID ids[] = {SL_IID_ANDROIDSIMPLEBUFFERQUEUE};
    const SLboolean req[] = {SL_BOOLEAN_TRUE};
    if ((*engine)->CreateAudioPlayer(engine, &slPlayerObj, &src, &sink, 1, ids, req) != SL_RESULT_SUCCESS) return;
    (*slPlayerObj)->Realize(slPlayerObj, SL_BOOLEAN_FALSE);
    (*slPlayerObj)->GetInterface(slPlayerObj, SL_IID_PLAY, &slPlayer);
    (*slPlayerObj)->GetInterface(slPlayerObj, SL_IID_ANDROIDSIMPLEBUFFERQUEUE, &slQueue);
    (*slQueue)->RegisterCallback(slQueue, slFill, nullptr);
    slFill(slQueue, nullptr);                           // prime the second buffer
    (*slPlayer)->SetPlayState(slPlayer, SL_PLAYSTATE_PLAYING);
}

static void slStop() {
    if (slPlayer) (*slPlayer)->SetPlayState(slPlayer, SL_PLAYSTATE_STOPPED);
    if (slPlayerObj) { (*slPlayerObj)->Destroy(slPlayerObj); slPlayerObj = nullptr; slPlayer = nullptr; slQueue = nullptr; }
    if (slMixObj) { (*slMixObj)->Destroy(slMixObj); slMixObj = nullptr; }
    if (slEngineObj) { (*slEngineObj)->Destroy(slEngineObj); slEngineObj = nullptr; }
}

// ---- the surface the game sees ----
namespace plat {
std::vector<uint8_t> readAsset(const char* p) {
    std::vector<uint8_t> out;
    AAsset* a = AAssetManager_open(gAssets, p, AASSET_MODE_BUFFER);
    if (!a) { __android_log_print(ANDROID_LOG_ERROR, "game", "missing asset %s", p); return out; }
    off_t len = AAsset_getLength(a);
    out.resize((size_t)len);
    if (len > 0 && AAsset_read(a, out.data(), (size_t)len) != len) out.clear();
    AAsset_close(a);
    return out;
}
std::string loadSave() {
    std::string s;
    FILE* f = fopen(gSavePath.c_str(), "rb");
    if (f) { char buf[512]; size_t n = fread(buf, 1, sizeof buf - 1, f); buf[n] = 0; s.assign(buf, n); fclose(f); }
    return s;
}
void storeSave(const std::string& s) {
    FILE* f = fopen(gSavePath.c_str(), "wb");
    if (f) { fwrite(s.data(), 1, s.size(), f); fclose(f); }
}
void vibrate(int) {}                                     // would need JNI; the audio carries the scare
void log(const char* m) { __android_log_print(ANDROID_LOG_INFO, "game", "%s", m); }
void quit() { ANativeActivity_finish(gApp->activity); }
bool isTouch() { return true; }
}

// ---- events, on the looper thread ----
static int onInput(AndroidApp*, AInputEvent* ev) {
    if (AInputEvent_getType(ev) == AINPUT_EVENT_TYPE_MOTION) {
        int32_t action = AMotionEvent_getAction(ev) & AMOTION_EVENT_ACTION_MASK;
        size_t n = AMotionEvent_getPointerCount(ev);
        if (action == AMOTION_EVENT_ACTION_MOVE) {
            for (size_t i = 0; i < n; i++)
                game.pointer(AMotionEvent_getPointerId(ev, (int)i), AMotionEvent_getX(ev, (int)i), AMotionEvent_getY(ev, (int)i), 1);
        } else {
            int32_t idx = (action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
            int phase = (action == AMOTION_EVENT_ACTION_DOWN || action == AMOTION_EVENT_ACTION_POINTER_DOWN) ? 0 : 2;
            game.pointer(AMotionEvent_getPointerId(ev, idx), AMotionEvent_getX(ev, idx), AMotionEvent_getY(ev, idx), phase);
        }
        return 1;
    }
    if (AInputEvent_getType(ev) == AINPUT_EVENT_TYPE_KEY) {
        int32_t code = AKeyEvent_getKeyCode(ev);
        bool down = AKeyEvent_getAction(ev) == AKEY_EVENT_ACTION_DOWN;
        if (code == AKEYCODE_BACK) { game.key(KEY_BACK, down); return 1; }
        if (code == AKEYCODE_ENTER || code == AKEYCODE_DPAD_CENTER) { game.key(KEY_ENTER, down); return 1; }
    }
    return 0;
}

static void onCmd(AndroidApp* app, AndroidCmd cmd) {
    switch (cmd) {
    case CMD_INIT_WINDOW:
        if (!app->window) break;
        eglSurface(app->window);
        if (!gameInited) {
            audio::init(48000);
            game.init(1, true);
            gameInited = true;
            slStart();
        }
        game.resize(winW, winH);
        paused = false;
        break;
    case CMD_TERM_WINDOW:
        eglSurface(nullptr);
        break;
    case CMD_RESUME:
        paused = false;
        break;
    case CMD_PAUSE:
        paused = true;
        if (gameInited) game.suspend();
        break;
    case CMD_STOP:
        paused = true;
        break;
    case CMD_DESTROY:
        slStop();
        eglTeardown();
        break;
    default:
        break;
    }
}

// ---- the loop ----
void android_main(AndroidApp* app) {
    gApp = app;
    gAssets = app->activity->assetManager;
    gSavePath = std::string(app->activity->internalDataPath) + "/save.txt";
    auto last = std::chrono::steady_clock::now();
    while (!app->destroyRequested) {
        gluePoll(app, (app->window && !paused && eglSurf != EGL_NO_SURFACE) ? 0 : -1);
        if (!app->window || paused || eglSurf == EGL_NO_SURFACE || !gameInited) continue;
        auto now = std::chrono::steady_clock::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;
        game.frame(dt < 0 ? 0 : dt > .1f ? .1f : dt);
        if (eglSwapBuffers(eglDpy, eglSurf) == EGL_FALSE) {
            EGLint err = eglGetError();
            if (err == EGL_CONTEXT_LOST) {                 // rebuilt under us: start the GL over
                eglSurface(nullptr);
                eglContext();
                if (app->window) { eglSurface(app->window); game.contextLost(); game.resize(winW, winH); }
            }
        }
    }
}

extern "C" void ANativeActivity_onCreate(ANativeActivity* activity, void*, size_t) {
    glueRun(activity, onCmd, onInput, nullptr);
}
