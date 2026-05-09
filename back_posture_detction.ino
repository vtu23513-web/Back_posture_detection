#include <Wire.h>
#include <ESP8266WiFi.h>
#include <ThingSpeak.h>
#include <MPU6050.h>

// ================= MPU6050 =================
MPU6050 mpu;

// ================= WiFi Credentials =================
const char* ssid = "AI-Based Smart Posture";
const char* password = "1234567890";

// ================= ThingSpeak =================
WiFiClient client;
unsigned long channelNumber = 3375191;
const char* writeAPIKey = "PK4D1TH9EFG33QGW";

// ================= Pins =================
#define LED_GREEN D5
#define LED_RED   D6
#define BUZZER    D7

// ================= Variables =================
float baselineAngle = 0;
float filteredAngle = 0;
float deviation = 0;

String postureStatus = "GOOD";

// ================= Function to Calculate Angle =================
float getAngle() {
  int16_t ax, ay, az;

  mpu.getAcceleration(&ax, &ay, &az);

  float Ax = ax / 16384.0;
  float Ay = ay / 16384.0;
  float Az = az / 16384.0;

  float angle = atan2(Ay, sqrt(Ax * Ax + Az * Az)) * 180 / PI;

  return angle;
}

// ================= Auto Calibration =================
void calibratePosture() {
  float sum = 0;

  Serial.println("Calibrating posture...");

  for (int i = 0; i < 100; i++) {
    sum += getAngle();
    delay(20);
  }

  baselineAngle = sum / 100.0;

  Serial.print("Baseline Angle: ");
  Serial.println(baselineAngle);
}

// ================= Setup =================
void setup() {

  Serial.begin(115200);

  Wire.begin(D2, D1);

  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_RED, OUTPUT);
  pinMode(BUZZER, OUTPUT);

  digitalWrite(LED_GREEN, LOW);
  digitalWrite(LED_RED, LOW);
  digitalWrite(BUZZER, LOW);

  // MPU6050 Initialize
  mpu.initialize();

  if (mpu.testConnection()) {
    Serial.println("MPU6050 Connected Successfully");
  } else {
    Serial.println("MPU6050 Connection Failed");
  }

  // WiFi Connection
  WiFi.begin(ssid, password);

  Serial.print("Connecting to WiFi");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("WiFi Connected");

  ThingSpeak.begin(client);

  delay(2000);

  // Auto Calibration
  calibratePosture();
}

// ================= Main Loop =================
void loop() {

  float rawAngle = getAngle();

  // Low Pass Filter
  filteredAngle = (0.8 * filteredAngle) + (0.2 * rawAngle);

  deviation = abs(filteredAngle - baselineAngle);

  Serial.print("Angle: ");
  Serial.print(filteredAngle);
  Serial.print(" | Deviation: ");
  Serial.print(deviation);

  // ================= Posture Classification =================

  // GOOD POSTURE
  if (deviation < 5) {

    postureStatus = "GOOD";

    digitalWrite(LED_GREEN, HIGH);
    digitalWrite(LED_RED, LOW);
    digitalWrite(BUZZER, LOW);
  }

  // SLIGHT BEND
  else if (deviation >= 5 && deviation < 15) {

    postureStatus = "WARNING";

    digitalWrite(LED_GREEN, LOW);
    digitalWrite(LED_RED, HIGH);

    tone(BUZZER, 1000);
    delay(200);
    noTone(BUZZER);
  }

  // BAD POSTURE
  else {

    postureStatus = "BAD";

    digitalWrite(LED_GREEN, LOW);
    digitalWrite(LED_RED, HIGH);

    tone(BUZZER, 2000);
  }

  Serial.print(" | Status: ");
  Serial.println(postureStatus);

  // ================= ThingSpeak Upload =================

  ThingSpeak.setField(1, filteredAngle);
  ThingSpeak.setField(2, deviation);

  // GOOD = 1
  // WARNING = 2
  // BAD = 3

  int postureValue = 1;

  if (postureStatus == "WARNING") postureValue = 2;
  if (postureStatus == "BAD") postureValue = 3;

  ThingSpeak.setField(3, postureValue);

  ThingSpeak.writeFields(channelNumber, writeAPIKey);

  // ================= Fast Detection =================
  delay(300);
}