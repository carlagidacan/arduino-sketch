#include <WiFiS3.h>
#include <WiFiSSLClient.h>
#include <ArduinoHttpClient.h>
#include <OneWire.h>
#include <DallasTemperature.h>

// === Sensor Pins ===
#define ONE_WIRE_BUS 8
#define PH_PIN A0

// === Pump Control Pins ===
#define PUMP1 7
#define PUMP2 6
#define PUMP3 5
#define PUMP4 4
#define PUMP5 3

//  WiFi Credentials 
const char* ssid = "MLBB 2.4G";
const char* password = "balagbag";

//  Server Config 
const char* server = "aquacultura-server.onrender.com";
const int port = 443;
const String endpoint = "/api/readings";

//  Sensor Setup 
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);

//  Networking 
WiFiSSLClient wifi;
HttpClient client(wifi, server, port);

//  Timing 
unsigned long lastPost = 0;
const unsigned long postInterval = 10000;

void setup() {
  Serial.begin(9600);
  delay(1000);

  // Start temperature sensor
  sensors.begin();

  // Set pump pins to OUTPUT and default HIGH (off)
  pinMode(PUMP1, OUTPUT);
  pinMode(PUMP2, OUTPUT);
  pinMode(PUMP3, OUTPUT);
  pinMode(PUMP4, OUTPUT);
  pinMode(PUMP5, OUTPUT);
  for (int i = 3; i <= 7; i++) digitalWrite(i, HIGH); // All OFF

  // Connect to WiFi
  Serial.print("Connecting to WiFi");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected!");
}

void loop() {
  if (millis() - lastPost >= postInterval) {
    lastPost = millis();

    //  Read Sensors 
    sensors.requestTemperatures();
    float tempC = sensors.getTempCByIndex(0);
    if (tempC == DEVICE_DISCONNECTED_C) {
      Serial.println("Temp sensor not detected.");
      return;
    }

    int raw = analogRead(PH_PIN);
    float voltage = raw * (5.0 / 1023.0);
    float pH = 3.5 * voltage;

    Serial.print("🌡 Temp: ");
    Serial.print(tempC);
    Serial.print(" °C | pH: ");
    Serial.println(pH);

    //  Pump Logic 
    // pH Control
    if (pH < 6.0 || pH > 8.0)
      digitalWrite(PUMP1, LOW); // ON
    else
      digitalWrite(PUMP1, HIGH); // OFF

    // Temp Control
    if (tempC < 30.0) {
      digitalWrite(PUMP2, LOW);  // Cooling OFF
      digitalWrite(PUMP3, LOW);
      digitalWrite(PUMP4, HIGH); // Heating ON
      digitalWrite(PUMP5, HIGH);
    } else if (tempC > 30.0) {
      digitalWrite(PUMP2, HIGH); // Cooling ON
      digitalWrite(PUMP3, HIGH);
      digitalWrite(PUMP4, LOW);  // Heating OFF
      digitalWrite(PUMP5, LOW);
    } else {
      // Exactly 30.0°C — all OFF
      digitalWrite(PUMP2, LOW);
      digitalWrite(PUMP3, LOW);
      digitalWrite(PUMP4, LOW);
      digitalWrite(PUMP5, LOW);
    }

    // Send Data 
    String json = "{";
    json += "\"temperature\":" + String(tempC, 2) + ",";
    json += "\"ph\":" + String(pH, 2) + ",";
    json += "\"source\":\"arduino\",";
    json += "\"deviceId\":\"arduino-uno-r4\"";
    json += "}";

    Serial.println("Sending data to server...");
    bool success = sendJsonToServer(endpoint, json);

    if (success) {
      Serial.println("Data posted successfully!");
    } else {
      Serial.println("Failed to post data.");
    }
  }

  delay(1000);
}

bool sendJsonToServer(String path, String body) {
  client.stop();

  client.beginRequest();
  client.post(path);
  client.sendHeader("Content-Type", "application/json");
  client.sendHeader("Content-Length", body.length());
  client.sendHeader("Connection", "close");
  client.beginBody();
  client.print(body);
  client.endRequest();

  int statusCode = client.responseStatusCode();
  String response = client.responseBody();

  Serial.print("Status Code: ");
  Serial.println(statusCode);
  Serial.println("Server Response:");
  Serial.println(response);

  return (statusCode >= 200 && statusCode < 300);
}
