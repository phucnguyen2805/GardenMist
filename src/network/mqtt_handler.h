/**
 * mqtt_handler.h - WiFi + MQTT connect, publish, subscribe, callback
 */
#ifndef MQTT_HANDLER_H
#define MQTT_HANDLER_H

#include <Arduino.h>
#include "sensors/sensors.h"

void networkBegin();
void networkLoop();   // goi moi loop: reconnect + mqttClient.loop()

void mqttPublishTelemetry(const SensorData &data);

bool mqttIsConnected();

#endif // MQTT_HANDLER_H
