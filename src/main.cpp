/**
 * Garden Mist System - Firmware modular
 *
 * Cau truc:
 *   config/config.h          - GPIO, nguong, WiFi, MQTT topic
 *   sensors/sensors.*        - DHT22 + Rain (retry, debounce)
 *   control/control.*        - Mode AUTO/MANUAL + logic relay
 *   network/mqtt_handler.*   - WiFi + MQTT pub/sub + callback
 *   main.cpp                 - setup() / loop() dieu phoi
 */

#include <Arduino.h>
#include "config/config.h"
#include "sensors/sensors.h"
#include "control/control.h"
#include "network/mqtt_handler.h"

static unsigned long lastMsgTime = 0;

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("=== Garden Mist System (Modular) ===");
  Serial.println("GPIO: DHT22=4 | Rain=5 | Relay/LED=18");
  Serial.println("Nguong: TEMP_ON=32 | TEMP_OFF=30 | Rain debounce=2s");
  Serial.println();

  sensorsBegin();
  controlBegin();
  networkBegin();

  Serial.println("[SYSTEM] Khoi dong xong!\n");
}

void loop() {
  networkLoop();  // WiFi/MQTT reconnect + xu ly callback cmd

  unsigned long now = millis();
  if (now - lastMsgTime < PUBLISH_INTERVAL_MS) {
    return;
  }
  lastMsgTime = now;

  // Doc sensor
  SensorData data;
  bool ok = readSensors(data);
  if (!ok) {
    Serial.println("[SENSOR ERROR] DHT22 loi, dung gia tri cu");
  }

  // Logic relay (AUTO / MANUAL + uu tien mua)
  updateRelayState(data.temp, data.isRaining);

  // Log Serial
  Serial.print("T=");
  Serial.print(data.temp, 1);
  Serial.print("C | H=");
  Serial.print(data.humidity, 1);
  Serial.print("% | Mua=");
  Serial.print(sensorsStableRaining() ? "CO" : "KHONG");
  Serial.print(" | Mode=");
  Serial.print(controlGetMode() == MODE_AUTO ? "AUTO" : "MANUAL");
  Serial.print(" | Relay=");
  Serial.print(controlGetRelayState() ? "BAT" : "TAT");
  Serial.print(" | Sensor=");
  Serial.println(ok ? "OK" : "LOI");

  // Publish MQTT
  mqttPublishTelemetry(data);
}
