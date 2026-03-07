#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME280.h>
#include <ArduinoJson.h>
#include <WiFiManager.h>
#include <WiFiClientSecure.h>
#include <LittleFS.h>
#include <FS.h>
#include <PubSubClient.h>

WiFiClientSecure net;
PubSubClient client(net);
Adafruit_BME280 bme;

WiFiManagerParameter custom_mqtt_server("server", "MQTT Host", "", 60);
WiFiManagerParameter custom_mqtt_user("user", "MQTT User", "", 20);
WiFiManagerParameter custom_mqtt_pass("pass", "MQTT Pass", "", 20);

char mqtt_server[60];
char mqtt_user[20];
char mqtt_pass[20];

void connectMQTT() {
  Serial.println("--- MQTT Connection Attempt ---");
  Serial.println("Server: " + String(mqtt_server));
  Serial.println("User: " + String(mqtt_user));
  Serial.println("Port: 8883");
  client.setServer(mqtt_server, 8883);
  net.setInsecure();

  while (!client.connected())
  {
    Serial.print("Connecting to HiveMQ...");
    String clientId = "ESP32-grow" + String(random(0xffff), HEX);

    if (client.connect(clientId.c_str(), mqtt_user, mqtt_pass))
    {
      Serial.println("Connected!");
    }
    else 
    {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" retrying in 5 seconds");
      delay(5000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  Serial.println("\n--- Starting Mount FS and Load Config ---");
  
  // 1.Mount FS and config
  if (!LittleFS.begin(true))
  {
    Serial.println("LittleFS mount failed. even auto-format");
    return;
  }
  Serial.println("LittleFS successfully mounted!");
  if (LittleFS.begin())
  {
    File configFile = LittleFS.open("/config.json", "r");
    if (configFile)
    {
      JsonDocument json;
      deserializeJson(json, configFile);
      strcpy(mqtt_server, json["mqtt_server"]);
      strcpy(mqtt_user, json["mqtt_user"]);
      strcpy(mqtt_pass, json["mqtt_pass"]);
      configFile.close();
    }
  }

  // 2. Wi-Fi configuration portal
  // If it can't find any saved Wi-Fi, it creates an AP 'ESP32_Grow_Portal'
  WiFiManager wm;
  // wm.resetSettings();

  wm.addParameter(&custom_mqtt_server);
  wm.addParameter(&custom_mqtt_user);
  wm.addParameter(&custom_mqtt_pass);

  if (!wm.autoConnect("ESP32_Grow_Portal"))
  {
    Serial.println("Failed to connect and hit timeout");
    ESP.restart();
  }
  Serial.println("Wi-Fi Connected! IP Address: " + WiFi.localIP().toString());

  // Save MQTT parameters from WiFiManager to config file
  strcpy(mqtt_server, custom_mqtt_server.getValue());
  strcpy(mqtt_user, custom_mqtt_user.getValue());
  strcpy(mqtt_pass, custom_mqtt_pass.getValue());

  File configFile = LittleFS.open("/config.json", "r");
    if (configFile)
    {
      JsonDocument json;
      json["mqtt_server"] = mqtt_server;
      json["mqtt_user"] = mqtt_user;
      json["mqtt_pass"] = mqtt_pass;
      serializeJson(json, configFile);
      configFile.close();
      Serial.println("MQTT config saved to LIttleFS");
    }
    else
    {
      Serial.println("Failed to save config");
    }
  // 3. Start sensor
  // Initialize I2C on pins 21 and 22
  // 0x76 is the most common I2C address for BME280

  if (!bme.begin(0x76))
  {
    Serial.println("Could not find BME280 sensor! Check wiring!");
    while (1);
  }
  Serial.println("BME280 Detected");

  // 4. Initial MQTT Connect
  connectMQTT();
}

void loop() {
  // 5. Keep MQTT connection alive
  if (!client.connected()) { connectMQTT(); }
  client.loop();

  static unsigned long lastMsg = 0;
  if (millis() - lastMsg > 10000) // send every 10 s
  {
    lastMsg = millis();
    JsonDocument doc;
    doc["device"] = "esp32-room-01";
    doc["temp"] = bme.readTemperature();
    doc["hum"] = bme.readHumidity();
    doc["uptime"] = millis() / 1000; // seconds since boot
  
    // Print the JSON to Serial Monitor
    char buffer[256];
    serializeJson(doc, buffer);
    serializeJson(doc, Serial);
    Serial.println();

    if (client.publish("grow-op/telemetry", buffer))
    {
      Serial.println("Data Published: " + String(buffer));
    }
    else
    {
      Serial.println("Publish failed");
    }
  }
}
