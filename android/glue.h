// A small stand-in for the usual native-activity glue: the framework hands us callbacks from its
// own thread, they write into a pipe, and android_main() runs on a worker thread that drains the
// pipe and drives the game. One app, one looper, no Java.
#pragma once
#include <android/native_activity.h>
#include <android/input.h>
#include <android/looper.h>
#include <stddef.h>

struct AndroidApp;

enum AndroidCmd {
    CMD_CREATE, CMD_START, CMD_RESUME, CMD_PAUSE, CMD_STOP, CMD_TERM_WINDOW,
    CMD_INIT_WINDOW, CMD_GAINED_FOCUS, CMD_LOST_FOCUS, CMD_LOW_MEMORY,
    CMD_SAVE_STATE, CMD_INPUT_CHANGED, CMD_DESTROY
};

struct AndroidApp {
    ANativeActivity* activity;
    ALooper* looper;
    AInputQueue* inputQueue;
    ANativeWindow* window;
    int msgRead, msgWrite;
    int destroyRequested, paused, inputPending;
    void (*onCmd)(AndroidApp*, AndroidCmd);
    int (*onInput)(AndroidApp*, AInputEvent*);
    void* userData;
};

// Implemented by the game's platform file; runs on the worker thread.
void android_main(AndroidApp* app);

// Starts the worker thread; called from ANativeActivity_onCreate.
void glueRun(ANativeActivity* activity,
             void (*onCmd)(AndroidApp*, AndroidCmd),
             int (*onInput)(AndroidApp*, AInputEvent*),
             void* userData);

// Waits up to timeoutMs (-1 = forever) for a command or input event, then handles it.
// Returns after handling; app->destroyRequested is set when the activity is going away.
void gluePoll(AndroidApp* app, int timeoutMs);
