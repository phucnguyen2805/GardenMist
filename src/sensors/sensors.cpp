#include "sensors.h"
#include "config/config.h"
#include <DHT.h>

static DHT dht(DHTPIN, DHTTYPE);

static float lastValidTemp = 25.0;
static float lastValidHum  = 50.0;
static bool  sensorOk      = true;
static bool  stableRaining = false;
static unsigned long lastRainChange = 0;

void sensorsBegin() {
  dht.begin();
  pinMode(RAIN_PIN, INPUT_PULLUP);
}

bool readSensors(SensorData &out) {
  float temp = NAN;
  float hum  = NAN;

  for (int i = 0; i < 3; i++) {
    temp = dht.readTemperature();
    hum  = dht.readHumidity();
    if (!isnan(temp) && !isnan(hum)) break;
    delay(100);
  }

  if (isnan(temp) || isnan(hum)) {
    temp = lastValidTemp;
    hum  = lastValidHum;
    sensorOk = false;
  } else {
    lastValidTemp = temp;
    lastValidHum  = hum;
    sensorOk = true;
  }

  out.temp      = temp;
  out.humidity  = hum;
  out.isRaining = (digitalRead(RAIN_PIN) == LOW); // PULLUP: LOW = co mua
  out.sensorOk  = sensorOk;
  return sensorOk;
}

bool getStableRain(bool rawRaining) {
  unsigned long now = millis();

  if (rawRaining != stableRaining) {
    if (now - lastRainChange >= RAIN_DEBOUNCE_MS) {
      stableRaining = rawRaining;
      lastRainChange = now;
    }
  } else {
    lastRainChange = now;
  }
  return stableRaining;
}

bool  sensorsIsOk()           { return sensorOk; }
float sensorsLastTemp()       { return lastValidTemp; }
float sensorsLastHum()        { return lastValidHum; }
bool  sensorsStableRaining()  { return stableRaining; }
