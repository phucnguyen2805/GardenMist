#include "mqtt_handler.h"
#include "config/config.h"
#include "control/control.h"
#include "sensors/sensors.h"

#include <WiFi.h>
#include <PubSubClient.h>

static WiFiClient   espClient;
static PubSubClient mqttClient(espClient);

static unsigned long lastReconnectAttempt = 0;

// ---------- Callback nhan cmd ----------
static void mqttCallback(char *topic, byte *payload, unsigned int length) {
  char msg[128];
  if (length >= sizeof(msg)) length = sizeof(msg) - 1;
  memcpy(msg, payload, length);
  msg[length] = '\0';

  Serial.print("[MQTT CMD] Topic: ");
  Serial.print(topic);
  Serial.print(" | Payload: ");
  Serial.println(msg);

  if (strstr(msg, "\"on\"") != NULL || strstr(msg, "\"ON\"") != NULL) {
    controlCmdOn();
  } else if (strstr(msg, "\"off\"") != NULL || strstr(msg, "\"OFF\"") != NULL) {
    controlCmdOff();
  } else if (strstr(msg, "\"auto\"") != NULL || strstr(msg, "\"AUTO\"") != NULL) {
    controlCmdAuto();
  } else {
    Serial.println("[CMD] Khong hieu lenh (can action: on/off/auto)");
  }
}

// ---------- WiFi ----------
static void setupWiFi() {
  delay(10);
  Serial.print("[WiFi] Dang ket noi toi SSID: ");
  Serial.println(WIFI_SSID);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println();
    Serial.println("[WiFi] Da ket noi thanh cong!");
    Serial.print("[WiFi] Dia chi IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\n[WiFi] Ket noi bi timeout. Se thu lai trong loop.");
  }
}

// ---------- MQTT reconnect non-blocking ----------
static void reconnectMQTT() {
  unsigned long now = millis();
  if (mqttClient.connected()) return;
  if (now - lastReconnectAttempt < RECONNECT_INTERVAL_MS) return;

  lastReconnectAttempt = now;

  Serial.print("[MQTT] Dang ket noi Broker: ");
  Serial.print(MQTT_SERVER);
  Serial.print(":");
  Serial.println(MQTT_PORT);

  String clientId = "ESP32-GardenMist-";
  clientId += String(random(0xffff), HEX);

  // LWT retained
  bool connected = mqttClient.connect(
      clientId.c_str(),
      NULL, NULL,
      TOPIC_STATUS, 1, true,
      "{\"device\":\"offline\"}");

  if (connected) {
    Serial.println("[MQTT] Ket noi thanh cong! Client ID: " + clientId);
    mqttClient.subscribe(TOPIC_CMD);
    Serial.print("[MQTT] Subscribed: ");
    Serial.println(TOPIC_CMD);
  } else {
    Serial.print("[MQTT] Ket noi that bai, rc=");
    Serial.print(mqttClient.state());
    Serial.println(" (se thu lai sau 5s)");
  }
}

void networkBegin() {
  setupWiFi();
  mqttClient.setServer(MQTT_SERVER, MQTT_PORT);
  mqttClient.setKeepAlive(MQTT_KEEPALIVE_S);
  mqttClient.setCallback(mqttCallback);
}

void networkLoop() {
  if (WiFi.status() == WL_CONNECTED) {
    if (!mqttClient.connected()) {
      reconnectMQTT();
    }
    mqttClient.loop();
  }
}

bool mqttIsConnected() {
  return mqttClient.connected();
}

void mqttPublishTelemetry(const SensorData &data) {
  if (!mqttClient.connected()) {
    Serial.println("[MQTT] Chua ket noi, bo qua publish");
    return;
  }

  char tempPayload[96];
  snprintf(tempPayload, sizeof(tempPayload),
           "{\"temp\": %.2f, \"humidity\": %.2f, \"unit\": \"C\"}",
           data.temp, data.humidity);
  mqttClient.publish(TOPIC_TEMP, tempPayload);

  bool raining = sensorsStableRaining();
  char rainPayload[64];
  snprintf(rainPayload, sizeof(rainPayload),
           "{\"isRaining\": %s, \"state\": \"%s\"}",
           raining ? "true" : "false",
           raining ? "CO" : "KHONG");
  mqttClient.publish(TOPIC_RAIN, rainPayload);

  char statusPayload[220];
  snprintf(statusPayload, sizeof(statusPayload),
           "{\"temp\": %.2f, \"humidity\": %.2f, \"isRaining\": %s, "
           "\"relayState\": \"%s\", \"mode\": \"%s\", \"sensorOk\": %s}",
           data.temp, data.humidity,
           raining ? "true" : "false",
           controlGetRelayState() ? "BAT" : "TAT",
           controlGetMode() == MODE_AUTO ? "AUTO" : "MANUAL",
           data.sensorOk ? "true" : "false");
  mqttClient.publish(TOPIC_STATUS, statusPayload);

  Serial.println("[MQTT] Publish OK");
}
