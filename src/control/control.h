/**
 * control.h - State machine AUTO/MANUAL + logic relay
 */
#ifndef CONTROL_H
#define CONTROL_H

#include <Arduino.h>

enum Mode {
  MODE_AUTO,
  MODE_MANUAL
};

void controlBegin();
void updateRelayState(float temp, bool rawRaining);

// Cmd tu MQTT
void controlCmdOn();
void controlCmdOff();
void controlCmdAuto();

Mode controlGetMode();
bool controlGetRelayState();
void controlSetRelayOutput();  // digitalWrite theo relayState

#endif // CONTROL_H
