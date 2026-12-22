#pragma once
#include <string>
#include <vector>
#include <cstdint>
// What the game needs from the outside world. One implementation per target.
namespace plat {
std::vector<uint8_t> readAsset(const char* path);
std::string loadSave();
void storeSave(const std::string& s);
void vibrate(int ms);
void log(const char* msg);
void quit();
bool isTouch();
}
