#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <DHTesp.h>
#include "env.h"

#define LED_PIN 2
#define DHT_PIN 15
#define LOOP_INTERVAL 5000

DHTesp dht;

void connectWiFi();
bool getLightState();
void putTemperature(float temp);

void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println("\n===== ECSE 3038 - Lab 6 =====");

    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, LOW);

    dht.setup(DHT_PIN, DHTesp::DHT22);
    Serial.println("[DHT] DHT22 initialised on pin " + String(DHT_PIN));

    connectWiFi();
}

void loop() {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[WiFi] Connection lost — reconnecting...");
        connectWiFi();
        return;
    }

    Serial.println("\n---------- New cycle ----------");

    bool lightOn = getLightState();
    digitalWrite(LED_PIN, lightOn ? HIGH : LOW);
    Serial.println("[LED] LED is now " + String(lightOn ? "ON" : "OFF"));

    TempAndHumidity data = dht.getTempAndHumidity();

    if (dht.getStatus() != 0) {
        Serial.println("[DHT] Sensor read error: " + String(dht.getStatusString()));
        delay(LOOP_INTERVAL);
        return;
    }

    float temperature = data.temperature;
    Serial.println("[DHT] Temperature: " + String(temperature, 1) + " °C");
    Serial.println("[DHT] Humidity   : " + String(data.humidity, 1) + " %");

    putTemperature(temperature);

    delay(LOOP_INTERVAL);
}

void connectWiFi() {
    Serial.print("[WiFi] Connecting to: ");
    Serial.println(WIFI_SSID);

    WiFi.begin(WIFI_SSID, WIFI_PASS, 6);

    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
        attempts++;
        if (attempts > 40) {
            Serial.println("\n[WiFi] Could not connect. Restarting...");
            ESP.restart();
        }
    }

    Serial.println();
    Serial.println("[WiFi] Connected!");
    Serial.print("[WiFi] IP address: ");
    Serial.println(WiFi.localIP());
}

bool getLightState() {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[GET] WiFi not connected — skipping GET request.");
        return false;
    }

    HTTPClient http;
    String url = String(SERVER_BASE_URL) + "/api/light";

    Serial.println("[GET] Requesting: " + url);

    http.begin(url);
    http.addHeader("api-key", API_KEY);

    int httpCode = http.GET();
    Serial.println("[GET] Response code: " + String(httpCode));

    bool lightState = false;

    if (httpCode == HTTP_CODE_OK) {
        String payload = http.getString();
        Serial.println("[GET] Payload: " + payload);

        StaticJsonDocument<64> doc;
        DeserializationError err = deserializeJson(doc, payload);

        if (err) {
            Serial.println("[GET] JSON parse error: " + String(err.c_str()));
        } else {
            lightState = doc["light"].as<bool>();
            Serial.println("[GET] light = " + String(lightState ? "true" : "false"));
        }
    } else if (httpCode == 401) {
        Serial.println("[GET] 401 Unauthorised — check your API_KEY in env.h");
    } else if (httpCode < 0) {
        Serial.println("[GET] Request failed: " + http.errorToString(httpCode));
    } else {
        Serial.println("[GET] Unexpected response code: " + String(httpCode));
    }

    http.end();
    return lightState;
}

void putTemperature(float temp) {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[PUT] WiFi not connected — skipping PUT request.");
        return;
    }

    HTTPClient http;
    String url = String(SERVER_BASE_URL) + "/api/temp";

    Serial.println("[PUT] Requesting: " + url);

    http.begin(url);
    http.addHeader("api-key", API_KEY);
    http.addHeader("Content-Type", "application/json");

    StaticJsonDocument<64> doc;
    doc["temp"] = temp;
    String body;
    serializeJson(doc, body);
    Serial.println("[PUT] Body: " + body);

    int httpCode = http.PUT(body);
    Serial.println("[PUT] Response code: " + String(httpCode));

    if (httpCode == HTTP_CODE_OK || httpCode == 204) {
        Serial.println("[PUT] Temperature sent successfully.");
    } else if (httpCode == 401) {
        Serial.println("[PUT] 401 Unauthorised — check your API_KEY in env.h");
    } else if (httpCode < 0) {
        Serial.println("[PUT] Request failed: " + http.errorToString(httpCode));
    } else {
        String response = http.getString();
        Serial.println("[PUT] Server response: " + response);
    }

    http.end();
}