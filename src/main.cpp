#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME280.h>
#include <ArduinoJson.h>
#include <WiFiManager.h>

Adafruit_BME280 bme;

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n--- Starting Hardware Test ---");

  // 1. Wi-Fi configuration portal
  // If it can't find any saved Wi-Fi, it creates an AP 'ESP32_Grow_Portal'
  WiFiManager wm;
  if (!wm.autoConnect("ESP32_Grow_Portal"))
  {
    Serial.println("Failed to connect and hit timeout");
    ESP.restart();
  }
  Serial.println("Wi-Fi Connected! IP Address: " + WiFi.localIP().toString());

  // Initialize I2C on pins 21 and 22
  // 0x76 is the most common I2C address for BME280

  if (!bme.begin(0x76))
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

  delay(1*1000*60);
}
