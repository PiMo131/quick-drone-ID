#include "status_led.h"
#include <Arduino.h>
#include <math.h>
#include "config.h"

static uint32_t flashUntil = 0;
static uint8_t lastR = 255, lastG = 255, lastB = 255;

static void setRgb(uint8_t r, uint8_t g, uint8_t b) {
  if (r == lastR && g == lastG && b == lastB) return;
  lastR = r; lastG = g; lastB = b;
  rgbLedWrite(CFG_LED_PIN, r, g, b);
}

static uint8_t scale(float f) { return (uint8_t)(f * CFG_LED_BRIGHTNESS); }

void ledBegin() {
  // Short colour test so you can see the LED works
  setRgb(scale(1), 0, 0); delay(150);
  setRgb(0, scale(1), 0); delay(150);
  setRgb(0, 0, scale(1)); delay(150);
  setRgb(0, 0, 0);
}

void ledBootError() { setRgb(scale(1), 0, 0); }

void ledFlashNewDrone(uint32_t nowMs) { flashUntil = nowMs + 300; }

void ledUpdate(uint32_t nowMs, int drones, bool emergency) {
  if ((int32_t)(flashUntil - nowMs) > 0) { setRgb(0, CFG_LED_BRIGHTNESS * 4 > 255 ? 255 : CFG_LED_BRIGHTNESS * 4, 0); return; }
  if (emergency) { setRgb((nowMs / 250) % 2 ? scale(1) : 0, 0, 0); return; }        // red blink
  if (drones > 0) { setRgb(0, scale(drones >= 3 ? 1.0f : 0.4f + 0.2f * drones), 0); return; }  // green
  float breath = 0.05f + 0.35f * (0.5f - 0.5f * cosf(nowMs * 2 * PI / 3000.0f));      // blue breathing
  setRgb(0, 0, scale(breath));
}
