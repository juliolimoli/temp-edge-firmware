#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME280.h>
#include <ArduinoJson.h>

Adafruit_BME280 bme;

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n--- Starting Hardware Test ---");

  // Initialize I2C on pins 21 and 22
  // 0x76 is the most common I2C address for BME280

  if (!bme.begin(0x77))
  {
    Serial.println("Could not find BME280 sensor! Check wiring!");
    while (1);
  }
  Serial.println("BME280 Detected");
}

void loop() {
  JsonDocument doc;
  doc["device"] = "esp32-room-01";
  doc["temp"] = bme.readTemperature();
  doc["hum"] = bme.readHumidity();
  doc["uptime"] = millis() / 1000; // seconds since boot

  // Print the JSON to Serial Monitor
  serializeJson(doc, Serial);
  Serial.println(); // New line

  delay(2000);
}
