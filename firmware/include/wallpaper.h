#pragma once
#include <stdint.h>
#include <stddef.h>
namespace hackerphone {
constexpr unsigned WallpaperWidth=160,WallpaperHeight=86,WallpaperBytes=16+160*86*2;
// HPW1, little-endian dimensions/length/CRC32, big-endian RGB565 pixels.
bool validWallpaper(const uint8_t* bytes,size_t size);
}
