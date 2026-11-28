#include "control.h"
#include "config/config.h"
#include "sensors/sensors.h"

static Mode currentMode = MODE_AUTO;
static bool relayState  = false;

void controlBegin() {
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);
  currentMode = MODE_AUTO;
  relayState  = false;
}

void controlSetRelayOutput() {
  digitalWrite(RELAY_PIN, relayState ? HIGH : LOW);
}

/**
 * Rule AUTO:
 *  - Mua (stable) -> TAT (uu tien cao nhat)
 *  - Khong mua + T > TEMP_ON  -> BAT
 *  - Khong mua + T <= TEMP_OFF -> TAT
 *  - TEMP_OFF < T <= TEMP_ON  -> giu nguyen (hysteresis)
 * MANUAL: chi cap nhat output theo relayState
 */
void updateRelayState(float temp, bool rawRaining) {
  bool raining = getStableRain(rawRaining);

  if (currentMode != MODE_AUTO) {
    controlSetRelayOutput();
    return;
  }

  if (raining) {
    relayState = false;
  } else if (temp > TEMP_ON) {
    relayState = true;
  } else if (temp <= TEMP_OFF) {
    relayState = false;
  }
  // else: hysteresis -> giu relayState cu

  controlSetRelayOutput();
}

void controlCmdOn() {
  currentMode = MODE_MANUAL;
  // Uu tien mua: dang mua thi van TAT
  if (sensorsStableRaining()) {
    relayState = false;
    controlSetRelayOutput();
    Serial.println("[CMD] MANUAL + BAT bi chan vi dang mua -> TAT");
  } else {
    relayState = true;
    controlSetRelayOutput();
    Serial.println("[CMD] MANUAL + BAT relay");
  }
}

void controlCmdOff() {
  currentMode = MODE_MANUAL;
  relayState  = false;
  controlSetRelayOutput();
  Serial.println("[CMD] MANUAL + TAT relay");
}

void controlCmdAuto() {
  currentMode = MODE_AUTO;
  Serial.println("[CMD] ve che do AUTO");
}

Mode controlGetMode()       { return currentMode; }
bool controlGetRelayState() { return relayState; }
