#include <ESP32Servo.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <Update.h>
#include "public_key.h"
#include "secrets.h"

// Increase this number every time you build a new update file
#define FW_VERSION 6

#define STR2(x) #x
#define STR(x) STR2(x)
// This text is stored inside the firmware file, so the signature covers it too
const char FW_MARKER[] = "RACKFW_VERSION=" STR(FW_VERSION) ";";
const char MARKER_KEY[] = "RACKFW_VERSION=";

// ESP32 pin connections
#define RAIN_SENSOR_PIN 34
#define SERVO_PIN 26
#define BUZZER_PIN 27

// Lower sensor reading means rain
#define RAIN_THRESHOLD 2000

// Servo positions
#define RACK_IN 0
#define RACK_OUT 90

Servo rackServo;
bool wifiWasConnected = false;

// ---------- Finds the version number inside the downloaded firmware ----------
struct VersionScanner {
  size_t matched = 0;
  long value = 0;
  int digits = 0;
  long found = -1;

  void feed(const uint8_t* data, size_t len) {
    const size_t keyLen = sizeof(MARKER_KEY) - 1;
    for (size_t i = 0; i < len && found < 0; i++) {
      char c = (char)data[i];
      if (matched == keyLen) {
        if (c >= '0' && c <= '9' && digits < 6) {
          value = value * 10 + (c - '0');
          digits++;
          continue;
        }
        if (c == ';' && digits > 0) {
          found = value;
          return;
        }
        matched = 0;
        value = 0;
        digits = 0;
      }
      if (c == MARKER_KEY[matched]) matched++;
      else matched = (c == MARKER_KEY[0]) ? 1 : 0;
    }
  }
};

// ---------- Checks if the laptop can be reached before downloading ----------
bool serverReachable() {
  WiFiClient test;
  unsigned long start = millis();
  bool ok = test.connect(UPDATE_HOST, UPDATE_PORT, 5000);
  unsigned long took = millis() - start;
  test.stop();

  Serial.printf("Connection test to %s:%d: %s after %lu ms\n",
                UPDATE_HOST, UPDATE_PORT, ok ? "OK" : "FAILED", took);
  if (!ok) {
    if (took < 1000) {
      Serial.println("Failed fast: the server is probably not running on this port");
    } else {
      Serial.println("Failed slowly: check the firewall, the laptop IP and the hotspot");
    }
  }
  return ok;
}

void performSignedOTA() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Update cancelled: Wi-Fi is not connected");
    return;
  }

  String url = String("http://") + UPDATE_HOST + ":" + String(UPDATE_PORT) + "/firmware_signed.bin";
  Serial.println("Requesting signed firmware...");
  Serial.println("Firmware URL: " + url);
  Serial.printf("ESP32 IP: %s, gateway: %s\n",
                WiFi.localIP().toString().c_str(), WiFi.gatewayIP().toString().c_str());

  if (!serverReachable()) return;

  HTTPClient http;
  if (!http.begin(url)) {
    Serial.println("Could not start HTTP request");
    return;
  }

  int code = http.GET();
  if (code != HTTP_CODE_OK) {
    Serial.printf("Download failed; HTTP code: %d (%s)\n", code, http.errorToString(code).c_str());
    http.end();
    return;
  }

  int totalSize = http.getSize();
  if (totalSize <= 512) {
    Serial.println("Firmware file is missing or too small");
    http.end();
    return;
  }

  UpdaterRSAVerifier verifier(PUBLIC_KEY, PUBLIC_KEY_LEN, HASH_SHA256);
  if (!Update.installSignature(&verifier)) {
    Serial.println("Could not enable signature checking");
    http.end();
    return;
  }

  if (!Update.begin(totalSize)) {
    Serial.printf("Update could not start: %s\n", Update.errorString());
    http.end();
    return;
  }

  WiFiClient* stream = http.getStreamPtr();
  static uint8_t buffer[1024];
  VersionScanner scanner;
  size_t written = 0;
  unsigned long lastData = millis();

  while (written < (size_t)totalSize) {
    int available = stream->available();
    if (available > 0) {
      size_t count = min((size_t)available, sizeof(buffer));
      count = min(count, (size_t)totalSize - written);
      int received = stream->readBytes(buffer, count);
      if (received <= 0 || Update.write(buffer, received) != (size_t)received) {
        Serial.println("Firmware download/write failed");
        Update.abort();
        http.end();
        return;
      }
      scanner.feed(buffer, received);
      written += received;
      lastData = millis();
    } else if (!http.connected() || millis() - lastData > 10000) {
      break;
    } else {
      delay(1);
    }
  }
  http.end();

  if (written != (size_t)totalSize) {
    Serial.println("Firmware download was incomplete");
    Update.abort();
    return;
  }

  // Rollback protection: only a newer version can be installed
  Serial.printf("Current version: %d, update version: %ld\n", FW_VERSION, scanner.found);
  if (scanner.found <= FW_VERSION) {
    Serial.println("Update rejected: version is missing, old or the same");
    Update.abort();
    return;
  }

  // Update.end() checks the signature before the new firmware is used
  if (Update.end()) {
    Serial.println("Signed update accepted; restarting...");
    delay(1000);
    ESP.restart();
  } else {
    Serial.printf("Update rejected: %s\n", Update.errorString());
  }
}

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);

  pinMode(RAIN_SENSOR_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, HIGH);  // Active-low buzzer: HIGH means OFF

  rackServo.setPeriodHertz(50);
  rackServo.attach(SERVO_PIN, 500, 2400);
  rackServo.write(RACK_OUT);

  Serial.println("SMART RAIN SENSING CLOTHES RACK");
  Serial.println(FW_MARKER);

  // Wi-Fi connects in the background, so the rack still works without it
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.println("System Started!");
}

void loop() {
  bool wifiNow = WiFi.status() == WL_CONNECTED;
  if (wifiNow != wifiWasConnected) {
    wifiWasConnected = wifiNow;
    if (wifiNow) Serial.println("Wi-Fi connected, ESP32 IP: " + WiFi.localIP().toString());
    else Serial.println("Wi-Fi disconnected, the rack keeps working");
  }

  if (Serial.available()) {
    char command = Serial.read();
    if (command == 'u' || command == 'U') performSignedOTA();
  }

  int rainValue = analogRead(RAIN_SENSOR_PIN);
  bool raining = rainValue < RAIN_THRESHOLD;

  if (raining) {
    rackServo.write(RACK_IN);
    digitalWrite(BUZZER_PIN, LOW);  // Buzzer ON
  } else {
    rackServo.write(RACK_OUT);
    digitalWrite(BUZZER_PIN, HIGH);  // Buzzer OFF
  }

  Serial.print("Rain Sensor Value: ");
  Serial.print(rainValue);
  if (raining) Serial.println(" | RAIN | BUZZER: ON | RACK: IN");
  else Serial.println(" | NO RAIN | BUZZER: OFF | RACK: OUT");

  delay(500);
}
