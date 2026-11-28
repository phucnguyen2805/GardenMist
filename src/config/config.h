#ifndef CONFIG_H
#define CONFIG_H

#define DHTPIN     4
#define DHTTYPE    DHT22
#define RAIN_PIN   5
#define RELAY_PIN  18

constexpr float TEMP_ON  = 32.0f;
constexpr float TEMP_OFF = 30.0f;
constexpr unsigned long RAIN_DEBOUNCE_MS = 2000;

#define WIFI_SSID       "Wokwi-GUEST"
#define WIFI_PASSWORD   ""

#define MQTT_SERVER     "broker.emqx.io"
#define MQTT_PORT       1883

#define TOPIC_TEMP      "garden/mist/temp"
#define TOPIC_RAIN      "garden/mist/rain"
#define TOPIC_STATUS    "garden/mist/status"
#define TOPIC_CMD       "garden/mist/cmd"

constexpr long PUBLISH_INTERVAL_MS   = 1000;
constexpr long RECONNECT_INTERVAL_MS = 5000;
constexpr int  MQTT_KEEPALIVE_S      = 30;

#endif