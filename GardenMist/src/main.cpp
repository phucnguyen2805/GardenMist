/**
 * Garden Mist System - Tuan 3
 * Firmware & Embedded Logic
 *
 * GPIO mapping (giu nguyen tuan 2):
 *   DHT22  -> GPIO 4
 *   Rain   -> GPIO 5 (INPUT_PULLUP, LOW = co mua)
 *   Relay + LED -> GPIO 18
 *
 * Nguong:
 *   TEMP_ON  = 32.0 C  (bat khi vuot va khong mua)
 *   TEMP_OFF = 30.0 C  (tat khi ha nhiet - hysteresis 2C)
 *   Rain debounce = 2000 ms
 *
 */

#include <Arduino.h>
#include <DHT.h>
#include <PubSubClient.h>
#include <WiFi.h>

// ======================== GPIO & SENSOR ========================
#define DHTPIN 4
#define DHTTYPE DHT22
#define RAIN_PIN 5
#define RELAY_PIN 18

DHT dht(DHTPIN, DHTTYPE);

// ======================== NGUONG LOGIC ========================
const float TEMP_ON = 32.0;
const float TEMP_OFF = 30.0;
const unsigned long RAIN_DEBOUNCE_MS = 2000; // 2 giay

// ======================== STATE ========================
enum Mode
{
  MODE_AUTO,
  MODE_MANUAL
};

Mode currentMode = MODE_AUTO;
bool relayState = false;
bool stableRaining = false;
unsigned long lastRainChange = 0;

// Gia tri sensor hop le gan nhat (dung khi doc loi)
float lastValidTemp = 25.0;
float lastValidHum = 50.0;
bool sensorOk = true;

// ======================== WIFI & MQTT ========================
const char *ssid = "Wokwi-GUEST";
const char *password = "";

const char *mqtt_server = "broker.emqx.io";
const int mqtt_port = 1883;

const char *topic_temp = "garden/mist/temp";
const char *topic_rain = "garden/mist/rain";
const char *topic_status = "garden/mist/status";
const char *topic_cmd = "garden/mist/cmd"; // subscribe tuan 3 (thu)

WiFiClient espClient;
PubSubClient mqttClient(espClient);

unsigned long lastMsgTime = 0;
const long publishInterval = 1000; // 1s

// MQTT reconnect
unsigned long lastReconnectAttempt = 0;
const long reconnectInterval = 5000; // thu lai MQTT moi 5s

// WiFi reconnect non-blocking
unsigned long lastWifiCheck = 0;
const long wifiCheckInterval = 10000; // kiem tra WiFi moi 10s
bool wifiWasConnected = false;        // theo doi trang thai WiFi truoc do

// Device ID cố định cho log ro rang
String deviceId = ""; // se khoi tao trong setup()

// ======================== DOC SENSOR (retry + filter) ========================
/**
 * Doc DHT22 toi da 3 lan. Neu van loi -> dung gia tri cu, tra ve false.
 * Doc mua digital (PULLUP: LOW = co mua).
 */
bool readSensors(float &temp, float &hum, bool &isRaining)
{
  temp = NAN;
  hum = NAN;

  for (int i = 0; i < 3; i++)
  {
    temp = dht.readTemperature();
    hum = dht.readHumidity();
    if (!isnan(temp) && !isnan(hum))
    {
      break;
    }
    delay(100);
  }

  if (isnan(temp) || isnan(hum))
  {
    // Doc loi -> giu gia tri cu de he thong van chay an toan
    temp = lastValidTemp;
    hum = lastValidHum;
    sensorOk = false;
  }
  else
  {
    lastValidTemp = temp;
    lastValidHum = hum;
    sensorOk = true;
  }

  // Mua: INPUT_PULLUP -> LOW = co mua
  isRaining = (digitalRead(RAIN_PIN) == LOW);
  return sensorOk;
}

// ======================== DEBOUNCE MUA ========================
bool getStableRain(bool rawRaining)
{
  unsigned long now = millis();

  if (rawRaining != stableRaining)
  {
    // Chi chap nhan thay doi sau debounce
    if (now - lastRainChange >= RAIN_DEBOUNCE_MS)
    {
      stableRaining = rawRaining;
      lastRainChange = now;
    }
  }
  else
  {
    // Dang on dinh -> cap nhat moc thoi gian
    lastRainChange = now;
  }

  return stableRaining;
}

// ======================== LOGIC DIEU KHIEN RELAY ========================
/**
 * Rule:
 *  - Mua (stable) -> TAT ngay (uu tien cao nhat)
 *  - Khong mua + T > TEMP_ON  -> BAT
 *  - Khong mua + T <= TEMP_OFF -> TAT
 *  -  TEMP_OFF < T <= TEMP_ON  -> giu nguyen (hysteresis)
 * Chi ap dung khi mode == AUTO
 */
void updateRelayState(float temp, bool rawRaining)
{
  bool raining = getStableRain(rawRaining);

  if (currentMode != MODE_AUTO)
  {
    // MANUAL: khong tu quyet dinh, chi cap nhat output theo relayState hien tai
    digitalWrite(RELAY_PIN, relayState ? HIGH : LOW);
    return;
  }

  if (raining)
  {
    relayState = false; // uu tien mua
  }
  else if (temp > TEMP_ON)
  {
    relayState = true;
  }
  else if (temp <= TEMP_OFF)
  {
    relayState = false;
  }
  // else: nam trong vung hysteresis -> giu relayState cu

  digitalWrite(RELAY_PIN, relayState ? HIGH : LOW);
}

// ======================== MQTT CALLBACK (nhan lenh cmd)
// ========================
/**
 * Tuan 3: chi can nhan va log lenh.
 * Tuan 4 se dieu khien that (set mode MANUAL + bat/tat relay).
 *
 * Payload mau: {"action":"on"} hoac {"action":"off"}
 *                 {"action":"auto"}  -> quay ve AUTO
 */
void mqttCallback(char *topic, byte *payload, unsigned int length)
{
  // Copy payload thanh chuoi an toan
  char msg[128];
  if (length >= sizeof(msg))
    length = sizeof(msg) - 1;
  memcpy(msg, payload, length);
  msg[length] = '\0';

  Serial.print("[MQTT CMD] Topic: ");
  Serial.print(topic);
  Serial.print(" | Payload: ");
  Serial.println(msg);

  // Parse don gian (khong can ArduinoJson cho tuan 3)
  if (strstr(msg, "\"on\"") != NULL || strstr(msg, "\"ON\"") != NULL)
  {
    currentMode = MODE_MANUAL;
    relayState = true;
    digitalWrite(RELAY_PIN, HIGH);
    Serial.println("[CMD] -> MANUAL + BAT relay");
  }
  else if (strstr(msg, "\"off\"") != NULL || strstr(msg, "\"OFF\"") != NULL)
  {
    currentMode = MODE_MANUAL;
    relayState = false;
    digitalWrite(RELAY_PIN, LOW);
    Serial.println("[CMD] -> MANUAL + TAT relay");
  }
  else if (strstr(msg, "\"auto\"") != NULL ||
           strstr(msg, "\"AUTO\"") != NULL)
  {
    currentMode = MODE_AUTO;
    Serial.println("[CMD] -> ve che do AUTO");
  }
  else
  {
    Serial.println("[CMD] Khong hieu lenh (can action: on/off/auto)");
  }
}

// ======================== WIFI ========================
/**
 * Ket noi WiFi lan dau (blocking, toi da 10 giay).
 * Neu that bai -> chay tiep, reconnect non-blocking trong loop.
 */
void setupWiFi()
{
  delay(10);
  Serial.println();
  Serial.print("[WiFi] Dang ket noi toi SSID: ");
  Serial.println(ssid);

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20)
  {
    delay(500);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED)
  {
    Serial.println();
    Serial.println("[WiFi] Da ket noi thanh cong!");
    Serial.print("[WiFi] Dia chi IP: ");
    Serial.println(WiFi.localIP());
    wifiWasConnected = true;
  }
  else
  {
    Serial.println("\n[WiFi] Ket noi bi timeout. Se thu lai trong loop.");
    wifiWasConnected = false;
  }
}

/**
 * Kiem tra va tu dong ket noi lai WiFi (non-blocking)
 * Goi trong loop() moi wifiCheckInterval ms
 * Neu WiFi bi mat -> ghi log + bat WiFi.begin() lai
 */
void maintainWiFi()
{
  unsigned long now = millis();
  if (now - lastWifiCheck < wifiCheckInterval)
    return;
  lastWifiCheck = now;

  wl_status_t status = WiFi.status();

  if (status == WL_CONNECTED)
  {
    if (!wifiWasConnected)
    {
      // Moi ket noi lai thanh cong
      Serial.print("[WiFi] Ket noi lai thanh cong! IP: ");
      Serial.println(WiFi.localIP());
      wifiWasConnected = true;
      // Reset MQTT de ket noi lai ngay
      lastReconnectAttempt = 0;
    }
  }
  else
  {
    if (wifiWasConnected)
    {
      Serial.print("[WiFi] Mat ket noi! Status code: ");
      Serial.println(status);
      wifiWasConnected = false;
    }
    else
    {
      Serial.println("[WiFi] Van chua ket noi, dang thu lai...");
    }
    // Bat dau lai qua trinh ket noi
    WiFi.begin(ssid, password);
  }
}

// ======================== MQTT RECONNECT (non-blocking)
// ========================
/**
 * Ket noi lai MQTT non-blocking, moi 5s thu mot lan.
 * LWT: broker tu publish {"device":"offline","uptime":0} khi mat ket noi dot
 * ngot. Sau khi ket noi thanh cong:
 *   1. Subscribe garden/mist/cmd (nhan lenh dieu khien)
 *   2. Publish {"device":"online"} retained -> xoa LWT offline
 */
void reconnectMQTT()
{
  unsigned long now = millis();
  if (mqttClient.connected())
    return;
  if (now - lastReconnectAttempt < reconnectInterval)
    return;

  lastReconnectAttempt = now;

  Serial.print("[MQTT] Dang ket noi Broker: ");
  Serial.print(mqtt_server);
  Serial.print(":");
  Serial.println(mqtt_port);

  // LWT payload: broker publish khi ESP32 mat ket noi dot ngot (retained)
  // Dung deviceId co dinh de dashboard biet chinh xac thiet bi nao offline
  char lwtPayload[80];
  snprintf(lwtPayload, sizeof(lwtPayload),
           "{\"device\":\"%s\",\"status\":\"offline\"}", deviceId.c_str());

  bool connected = mqttClient.connect(
      deviceId.c_str(), // Client ID co dinh (de nhan ra tren broker)
      NULL, NULL,
      topic_status, // LWT topic
      1,            // LWT QoS = 1 (dam bao broker nhan duoc)
      true,         // LWT retain = true (giu lai cho subscriber moi)
      lwtPayload);

  if (connected)
  {
    Serial.println("[MQTT] Ket noi thanh cong! ClientID: " + deviceId);

    if (mqttClient.subscribe(topic_cmd, 1))
    {
      Serial.print("[MQTT] Subscribed (QoS1): ");
      Serial.println(topic_cmd);
    }
    else
    {
      Serial.println("[MQTT] Subscribe that bai! Kiem tra broker.");
    }

    // Publish trang thai ONLINE retained -> xoa LWT offline tren broker
    // Dashboard se thay "online" thay vi "offline" ngay khi ket noi lai
    char onlinePayload[80];
    snprintf(onlinePayload, sizeof(onlinePayload),
             "{\"device\":\"%s\",\"status\":\"online\"}", deviceId.c_str());
    mqttClient.publish(topic_status, onlinePayload, true); // retained
    Serial.println("[MQTT] Published: status=online (retained)");
  }
  else
  {
    // Log ma loi MQTT ro rang de debug
    int rc = mqttClient.state();
    Serial.print("[MQTT] Ket noi that bai, rc=");
    Serial.print(rc);
    switch (rc)
    {
    case -4:
      Serial.println(" (MQTT_CONNECTION_TIMEOUT)");
      break;
    case -3:
      Serial.println(" (MQTT_CONNECTION_LOST)");
      break;
    case -2:
      Serial.println(" (MQTT_CONNECT_FAILED)");
      break;
    case -1:
      Serial.println(" (MQTT_DISCONNECTED)");
      break;
    case 1:
      Serial.println(" (MQTT_CONNECT_BAD_PROTOCOL)");
      break;
    case 2:
      Serial.println(" (MQTT_CONNECT_BAD_CLIENT_ID)");
      break;
    case 3:
      Serial.println(" (MQTT_CONNECT_UNAVAILABLE)");
      break;
    case 4:
      Serial.println(" (MQTT_CONNECT_BAD_CREDENTIALS)");
      break;
    case 5:
      Serial.println(" (MQTT_CONNECT_UNAUTHORIZED)");
      break;
    default:
      Serial.println(" (UNKNOWN)");
      break;
    }
    Serial.println("[MQTT] Se thu lai sau 5s");
  }
}

// ======================== SETUP ========================
void setup()
{
  Serial.begin(115200);
  delay(1000);
  Serial.println("=== Garden Mist System - Tuan 3 ===");
  Serial.println("Firmware & Embedded Logic | Nhom 05");
  Serial.println("GPIO: DHT22=4 | Rain=5 | Relay/LED=18");
  Serial.println("Nguong: TEMP_ON=32 | TEMP_OFF=30 | Rain debounce=2s");
  Serial.println();

  // Tao Device ID co dinh dua tren MAC address (unique moi board)
  // Tren Wokwi: MAC la gia tri mac dinh, van dung de phan biet client
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  char macSuffix[9];
  snprintf(macSuffix, sizeof(macSuffix), "%02X%02X%02X%02X", mac[2], mac[3],
           mac[4], mac[5]);
  deviceId = String("GardenMist-") + macSuffix;
  Serial.print("[SYSTEM] Device ID: ");
  Serial.println(deviceId);

  dht.begin();
  pinMode(RAIN_PIN, INPUT_PULLUP);
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);

  setupWiFi();

  // Cau hinh MQTT
  // setBufferSize: tang buffer de chua payload lon hon (mac dinh 256 byte)
  mqttClient.setBufferSize(512);
  mqttClient.setServer(mqtt_server, mqtt_port);
  mqttClient.setKeepAlive(30); //  KeepAlive 30s: ping broker moi 30s
  mqttClient.setCallback(mqttCallback);

  Serial.println();
  Serial.println("[MQTT] Broker  : broker.emqx.io:1883");
  Serial.println("[MQTT] Topics  : garden/mist/{temp,rain,status,cmd}");
  Serial.println(
      "[MQTT] QoS     : sensor=0, status=1 (retained), cmd subscribe=1");
  Serial.println("[MQTT] KeepAlive: 30s | Reconnect: 5s | WiFi check: 10s");
  Serial.println();
  Serial.println("[SYSTEM] Khoi dong xong!\n");
}

// ======================== LOOP ========================
void loop()
{
  maintainWiFi();
  // Duy tri WiFi + MQTT
  if (WiFi.status() == WL_CONNECTED)
  {
    if (!mqttClient.connected())
    {
      reconnectMQTT();
    }
    mqttClient.loop(); // xu ly callback cmd + ping keepAlive
  }

  // Chi doc sensor + publish theo chu ky publishInterval
  unsigned long now = millis();
  if (now - lastMsgTime < publishInterval)
  {
    return;
  }
  lastMsgTime = now;

  // ----- Doc sensor -----
  float temp, hum;
  bool rawRaining;
  bool ok = readSensors(temp, hum, rawRaining);

  if (!ok)
  {
    Serial.println("[SENSOR ERROR] DHT22 loi, dung gia tri cu: T=" +
                   String(lastValidTemp, 1) + "C H=" + String(lastValidHum, 1) +
                   "%");
  }

  // ----- Cap nhat logic relay -----
  updateRelayState(temp, rawRaining);

  // ----- Log Serial -----
  Serial.print("T=");
  Serial.print(temp, 1);
  Serial.print("C | H=");
  Serial.print(hum, 1);
  Serial.print("% | Mua=");
  Serial.print(stableRaining ? "CO" : "KHONG");
  Serial.print(" | Mode=");
  Serial.print(currentMode == MODE_AUTO ? "AUTO" : "MANUAL");
  Serial.print(" | Relay=");
  Serial.print(relayState ? "BAT" : "TAT");
  Serial.print(" | WiFi=");
  Serial.print(WiFi.status() == WL_CONNECTED ? "OK" : "NGAT");
  Serial.print(" | MQTT=");
  Serial.print(mqttClient.connected() ? "OK" : "NGAT");
  Serial.print(" | Sensor=");
  Serial.println(ok ? "OK" : "LOI");

  // ----- Publish MQTT -----
  if (mqttClient.connected())
  {
    char tempPayload[96];
    snprintf(tempPayload, sizeof(tempPayload),
             "{\"temp\": %.2f, \"humidity\": %.2f, \"unit\": \"C\"}", temp,
             hum);
    mqttClient.publish(topic_temp, tempPayload);

    char rainPayload[64];
    snprintf(rainPayload, sizeof(rainPayload),
             "{\"isRaining\": %s, \"state\": \"%s\"}",
             stableRaining ? "true" : "false", stableRaining ? "CO" : "KHONG");
    mqttClient.publish(topic_rain, rainPayload);

    char statusPayload[320];
    snprintf(statusPayload, sizeof(statusPayload),
             "{\"device\": \"%s\", \"status\": \"online\", "
             "\"temp\": %.2f, \"humidity\": %.2f, "
             "\"isRaining\": %s, "
             "\"relayState\": \"%s\", \"mode\": \"%s\", "
             "\"sensorOk\": %s, \"uptime\": %lu}",
             deviceId.c_str(), temp, hum, stableRaining ? "true" : "false",
             relayState ? "BAT" : "TAT",
             currentMode == MODE_AUTO ? "AUTO" : "MANUAL",
             ok ? "true" : "false", millis());
    mqttClient.publish(topic_status, statusPayload, false);

    Serial.println("[MQTT] Publish OK -> temp | rain | status");
  }
  else
  {
    Serial.println("[MQTT] Chua ket noi MQTT, bo qua publish (WiFi=" +
                   String(WiFi.status() == WL_CONNECTED ? "OK" : "NGAT") + ")");
  }
}