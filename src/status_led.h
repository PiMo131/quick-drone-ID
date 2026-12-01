#pragma once
#include <stdint.h>
void ledBegin();
void ledBootError();
// Call often (every ~20 ms). drones = drones in range, emergency = any drone reports emergency.
void ledUpdate(uint32_t nowMs, int drones, bool emergency);
void ledFlashNewDrone(uint32_t nowMs);
