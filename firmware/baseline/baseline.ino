#include <ESP32Servo.h>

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

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);

  pinMode(RAIN_SENSOR_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  // Active-low buzzer: HIGH means OFF
  digitalWrite(BUZZER_PIN, HIGH);

  rackServo.setPeriodHertz(50);
  rackServo.attach(SERVO_PIN, 500, 2400);

  // Start with rack out
  rackServo.write(RACK_OUT);

  Serial.println("SMART RAIN SENSING CLOTHES RACK");
  Serial.println("System Started!");
}

void loop() {
  int rainValue = analogRead(RAIN_SENSOR_PIN);
  bool raining = rainValue < RAIN_THRESHOLD;

  if (raining) {
    rackServo.write(RACK_IN);
    digitalWrite(BUZZER_PIN, LOW);  // Buzzer ON
  } else {
    rackServo.write(RACK_OUT);
    digitalWrite(BUZZER_PIN, HIGH); // Buzzer OFF
  }

  Serial.print("Rain Sensor Value: ");
  Serial.print(rainValue);

  if (raining) {
    Serial.println(" | RAIN | BUZZER: ON | RACK: IN");
  } else {
    Serial.println(" | NO RAIN | BUZZER: OFF | RACK: OUT");
  }

  delay(500);
}