#pragma once
#include "../core/math.h"
#include <atomic>
// Every sound is synthesised here: no samples on disk. render() runs on the audio thread.
enum Sfx { S_STEP, S_STEP_METAL, S_SCREAM, S_SCREAM_M, S_GROWL, S_ZSCREAM, S_BANG, S_CRASH, S_LATCH, S_SLIDE, S_HIT, S_SWING, S_CLANG, S_BITE, S_HURT, S_SPRAY, S_SHOT, S_CLICK, S_PICK, S_PHONE, S_BUZZ, S_CHIME, S_BELL, S_QUACK, S_HORN, S_STING, S_GASP, S_BRAKE, S_THUD, S_CLUNK, S_FALL, S_DRUM, S_COUNT };
struct AudioMix { float speed = 0, interior = 1, murmur = 0, tension = 0, heart = 0, breath = 0, outside = 0, volume = .8f, music = 0; };   // set by the game each frame
namespace audio {
void init(int sampleRate);
void play(Sfx s, float gain = 1, float pan = 0, float pitch = 1, float muffle = 0);
void setListener(Vec3 p, float yaw);
void playAt(Sfx s, Vec3 p, float gain = 1, float pitch = 1, bool behindDoor = false);
void mix(const AudioMix& m);
void render(float* stereo, int frames);
void stopAll();
}
