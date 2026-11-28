/**
 * sensors.h - Doc DHT22 + Rain, retry, debounce
 */
#ifndef SENSORS_H
#define SENSORS_H

#include <Arduino.h>

struct SensorData {
  float temp;
  float humidity;
  bool  isRaining;   // raw (chua debounce)
  bool  sensorOk;
};

void sensorsBegin();
bool readSensors(SensorData &out);
bool getStableRain(bool rawRaining);

// Truy cap trang thai noi bo (cho publish / log)
bool  sensorsIsOk();
float sensorsLastTemp();
float sensorsLastHum();
bool  sensorsStableRaining();

#endif // SENSORS_H
