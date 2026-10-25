#pragma once
#include "wallpaper.h"
#include <Arduino.h>
#include <Preferences.h>
namespace hackerphone {
void wallpaperBegin(Preferences& preferences);
void wallpaperList();
unsigned wallpaperCount();
String wallpaperName(unsigned index);
bool wallpaperSelect(unsigned index,Preferences& preferences);
bool wallpaperApply(const char* path,Preferences& preferences);
bool wallpaperFromJpeg(const char* path,Preferences& preferences);
bool photoOpen(const char* path);
void photoDraw();
const char* photoPath();
bool messagePhotoPath(uint32_t id,char* path,size_t size);
unsigned wallpaperMode();
const char* wallpaperSelectedPath();
void wallpaperDraw(uint32_t now);
void wallpaperNudge(uint32_t now);
}
