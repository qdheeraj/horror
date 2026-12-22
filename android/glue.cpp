// The worker thread and the pipe that carries framework callbacks to it. Modelled on the classic
// native-app pattern, written fresh: callbacks never block the framework thread, they just write a
// byte; android_main() drains bytes and reacts. The frame loop itself lives in android_main().
#include "glue.h"
#include <android/native_window.h>
#include <pthread.h>
#include <unistd.h>
#include <errno.h>
#include <stdlib.h>

#define LOOPER_ID_MAIN 100
#define LOOPER_ID_INPUT 200

static void writeCmd(AndroidApp* app, char c) {
    while (write(app->msgWrite, &c, 1) != 1 && errno == EINTR) {}
}

static void fStart(ANativeActivity* a) { writeCmd((AndroidApp*)a->instance, CMD_START); }
static void fRestart(ANativeActivity*) {}
static void fResume(ANativeActivity* a) { writeCmd((AndroidApp*)a->instance, CMD_RESUME); }
static void fPause(ANativeActivity* a) { writeCmd((AndroidApp*)a->instance, CMD_PAUSE); }
static void fStop(ANativeActivity* a) { writeCmd((AndroidApp*)a->instance, CMD_STOP); }
static void fDestroy(ANativeActivity* a) { writeCmd((AndroidApp*)a->instance, CMD_DESTROY); }
static void fWindowCreated(ANativeActivity* a, ANativeWindow* w) {
    AndroidApp* app = (AndroidApp*)a->instance; app->window = w; writeCmd(app, CMD_INIT_WINDOW);
}
static void fWindowDestroyed(ANativeActivity* a) {
    AndroidApp* app = (AndroidApp*)a->instance; app->window = nullptr; writeCmd(app, CMD_TERM_WINDOW);
}
static void fGainedFocus(ANativeActivity* a) { writeCmd((AndroidApp*)a->instance, CMD_GAINED_FOCUS); }
static void fLostFocus(ANativeActivity* a) { writeCmd((AndroidApp*)a->instance, CMD_LOST_FOCUS); }
static void fLowMemory(ANativeActivity* a) { writeCmd((AndroidApp*)a->instance, CMD_LOW_MEMORY); }
static void fConfigChanged(ANativeActivity*) {}
static void fContentRect(ANativeActivity*, const ARect*) {}
static void fSaveState(ANativeActivity*, void** state, size_t* size) {
    // The save already lives in a file (plat::storeSave); nothing needs to travel in memory.
    *state = nullptr; *size = 0;
}
static void fInputCreated(ANativeActivity* a, AInputQueue* q) {
    AndroidApp* app = (AndroidApp*)a->instance; app->inputQueue = q; writeCmd(app, CMD_INPUT_CHANGED);
}
static void fInputDestroyed(ANativeActivity* a) {
    AndroidApp* app = (AndroidApp*)a->instance; app->inputQueue = nullptr; writeCmd(app, CMD_INPUT_CHANGED);
}

static void attachInput(AndroidApp* app) {
    if (app->inputQueue)
        AInputQueue_attachLooper(app->inputQueue, app->looper, LOOPER_ID_INPUT, nullptr, app->inputQueue);
}

// One pass over pending bytes; each command goes to the app on this (looper) thread.
static void drainPipe(AndroidApp* app) {
    for (;;) {
        char c;
        ssize_t n = read(app->msgRead, &c, 1);
        if (n <= 0) { if (n < 0 && errno == EINTR) continue; return; }
        AndroidCmd cmd = (AndroidCmd)(unsigned char)c;
        if (cmd == CMD_DESTROY) app->destroyRequested = 1;
        if (app->onCmd) app->onCmd(app, cmd);
        if (cmd == CMD_INPUT_CHANGED) attachInput(app);
        if (app->destroyRequested) return;
    }
}

static void handle(AndroidApp* app, int ident, void* source) {
    if (ident == LOOPER_ID_INPUT && source) {
        AInputQueue* queue = (AInputQueue*)source;
        AInputEvent* event = nullptr;
        while (AInputQueue_getEvent(queue, &event) >= 0) {
            if (AInputQueue_preDispatchEvent(queue, event)) continue;
            int handled = app->onInput ? app->onInput(app, event) : 0;
            AInputQueue_finishEvent(queue, event, handled);
        }
        return;
    }
    drainPipe(app);                                    // main looper id, or anything unexpected
}

void gluePoll(AndroidApp* app, int timeoutMs) {
    void* source = nullptr;
    int ident = ALooper_pollOnce(timeoutMs, nullptr, nullptr, &source);
    if (ident >= 0) handle(app, ident, source);
}

static void* worker(void* arg) {
    AndroidApp* app = (AndroidApp*)arg;
    app->looper = ALooper_prepare(ALOOPER_PREPARE_ALLOW_NON_CALLBACKS);
    ALooper_addFd(app->looper, app->msgRead, LOOPER_ID_MAIN, nullptr, nullptr);
    writeCmd(app, CMD_CREATE);
    android_main(app);                                 // the game's loop, on this thread
    close(app->msgRead); close(app->msgWrite);
    free(app);
    return nullptr;
}

void glueRun(ANativeActivity* activity,
             void (*onCmd)(AndroidApp*, AndroidCmd),
             int (*onInput)(AndroidApp*, AInputEvent*),
             void* userData) {
    int fds[2];
    if (pipe(fds) != 0) return;
    AndroidApp* app = (AndroidApp*)calloc(1, sizeof(AndroidApp));
    app->activity = activity;
    app->msgRead = fds[0]; app->msgWrite = fds[1];
    app->onCmd = onCmd; app->onInput = onInput; app->userData = userData;
    activity->instance = app;

    ANativeActivityCallbacks* cb = activity->callbacks;
    cb->onStart = fStart;
    cb->onRestart = fRestart;
    cb->onResume = fResume;
    cb->onPause = fPause;
    cb->onStop = fStop;
    cb->onDestroy = fDestroy;
    cb->onNativeWindowCreated = fWindowCreated;
    cb->onNativeWindowDestroyed = fWindowDestroyed;
    cb->onGainedFocus = fGainedFocus;
    cb->onLostFocus = fLostFocus;
    cb->onLowMemory = fLowMemory;
    cb->onConfigurationChanged = fConfigChanged;
    cb->onContentRectChanged = fContentRect;
    cb->onSaveInstanceState = fSaveState;
    cb->onInputQueueCreated = fInputCreated;
    cb->onInputQueueDestroyed = fInputDestroyed;

    pthread_t th;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    pthread_create(&th, &attr, worker, app);
    pthread_attr_destroy(&attr);
}
