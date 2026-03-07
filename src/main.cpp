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
  
  // 1. Mount FS (with auto-formatt if needed)
  if (!LittleFS.begin(true))
  {
    Serial.println("LittleFS mount failed. even  with auto-format");
    return;
  }
  Serial.println("LittleFS successfully mounted!");
  // 2. Try to load existing config
  File configFile = LittleFS.open("/config.json", "r");
  if (configFile)
  {
    Serial.println("Found existing config.json, loading...");
    JsonDocument json;
    DeserializationError error = deserializeJson(json, configFile);
    if (!error)
    {
      strcpy(mqtt_server, json["mqtt_server"] | "");
      strcpy(mqtt_user, json["mqtt_user"] | "");
      strcpy(mqtt_pass, json["mqtt_pass"] | "");

      // Pre-populate WiFi Manager with loaded values
      custom_mqtt_server.setValue(mqtt_server, 60);
      custom_mqtt_user.setValue(mqtt_user, 20);
      custom_mqtt_pass.setValue(mqtt_pass, 20);
      Serial.println("Config loaded from file");
      Serial.println("  Server: " + String(mqtt_server));
      Serial.println("  User: " + String(mqtt_user));
    }
    else
    {
      Serial.println("Failed to aprse config.json");
    }
    configFile.close();
  }
  else
  {
    Serial.println("No config.json found, will create after WiFi setup");
  }

  // 3. Wi-Fi configuration portal
  // If it can't find any saved Wi-Fi, it creates an AP 'ESP32_Grow_Portal'
  // If MQTT server is empty, it must open the portal again to configure it
  // If WiFi is already saved, do a quick wifi connect first, then config the portal
  WiFiManager wm;
  // wm.resetSettings();

  wm.addParameter(&custom_mqtt_server);
  wm.addParameter(&custom_mqtt_user);
  wm.addParameter(&custom_mqtt_pass);

  bool mqtt_needs_config = (strlen(mqtt_server) == 0);
  if (mqtt_needs_config)
  {
    Serial.println("MQTT credentials missing - opening config portal...");
    // Force config portal to enter MQTT credentials
    wm.startConfigPortal("ESP32_Grow_Portal");
  }
  else
  {
    // MQTT already configured, just auto-connect WiFi
    if (!wm.autoConnect("ESP32_Grow_Portal"))
    {
      Serial.println("Failed to connect and hit timeout");
      ESP.restart();
    }
  }
  Serial.println("Wi-Fi Connected! IP Address: " + WiFi.localIP().toString());

  // 4. Update MQTT parameters from WiFiManager (use new values if provided)
  const char* new_server = custom_mqtt_server.getValue();
  const char* new_user = custom_mqtt_user.getValue();
  const char* new_pass = custom_mqtt_pass.getValue();

  if(new_server && strlen(new_server) > 0) strcpy(mqtt_server, new_server);
  if(new_user && strlen(new_user) > 0) strcpy(mqtt_user, new_user);
  if(new_pass && strlen(new_pass) > 0) strcpy(mqtt_pass, new_pass);

  Serial.println("Active MQTT credentials:");
  Serial.println("  Server: " + String(mqtt_server));
  Serial.println("  User: " + String(mqtt_user));
  if (strlen(mqtt_server) > 0)
  {
    Serial.println("Saving MQTT config to LittleFS");
    configFile = LittleFS.open("/config.json", "w");
    if (configFile)
    {
      JsonDocument json;
      json["mqtt_server"] = mqtt_server;
      json["mqtt_user"] = mqtt_user;
      json["mqtt_pass"] = mqtt_pass;
      size_t bytesWritten = serializeJson(json, configFile);
      configFile.close();
      Serial.println("MQTT config saved (" + String(bytesWritten) + " bytes)");
    }
    else
    {
      Serial.println("ERROR: Failed to open config.json for writting");
    }
  }
  else
  {
    Serial.println("WARNING: No MQTT server configured");
  }
  // 5. Start sensor
  // Initialize I2C on pins 21 and 22
  // 0x76 is the most common I2C address for BME280

  if (!bme.begin(0x76))
  {
    Serial.println("Could not find BME280 sensor! Check wiring!");
    while (1);
  }
  Serial.println("BME280 Detected");

  // 6. Initial MQTT Connect
  connectMQTT();
}

void loop() {
  // 7. Keep MQTT connection alive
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
