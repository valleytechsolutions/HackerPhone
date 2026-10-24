#pragma once
#include "csi_motion.h"
namespace hackerphone {
extern CsiMotion csiMotion;
bool csiStart(uint8_t channel);
void csiStop();
void csiTick(uint32_t now);
bool csiActive();
uint32_t csiDropped();
}
