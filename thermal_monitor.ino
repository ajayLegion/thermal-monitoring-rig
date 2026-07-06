/*
 * Battery/Motor Thermal Monitoring Rig - ESP32 Firmware
 *
 * Reads multi-point temperature (DS18B20) and current (ACS712),
 * calculates rate of thermal rise, triggers relay on threshold breach,
 * and logs readings to Firebase Realtime Database.
 *
 * HONEST NOTE: thresholds below are placeholders. Calibrate them against
 * your actual load (18650 pack or motor) before trusting the cutoff logic.
 * Do not claim these values as validated until you've run real test cycles.
 */

#include <WiFi.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <Firebase_ESP_Client.h>
#include <addons/TokenHelper.h>
#include <addons/RTDBHelper.h>

// ---------- CONFIG (fill in before flashing) ----------
#define WIFI_SSID       "YOUR_WIFI_SSID"
#define WIFI_PASSWORD   "YOUR_WIFI_PASSWORD"
#define FIREBASE_HOST   "YOUR_PROJECT.firebaseio.com"
#define FIREBASE_AUTH   "YOUR_DATABASE_SECRET_OR_TOKEN"

#define ONE_WIRE_BUS    4
#define CURRENT_PIN     34
#define RELAY_PIN       26

// Placeholder thresholds - CALIBRATE THESE, don't trust defaults
#define TEMP_HARD_LIMIT_C     55.0
#define RATE_WARNING_C_PER_MIN 3.0
#define SAMPLE_INTERVAL_MS    2000

// ACS712 calibration - depends on your specific module (5A/20A/30A variant)
#define ACS712_MV_PER_AMP     100.0   // 100mV/A for 20A variant, adjust for yours
#define ACS712_ZERO_VOLTAGE   2500.0  // mV at 0A, calibrate by measuring at no load

// ---------- GLOBALS ----------
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);
FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

const int NUM_SENSORS = 3;
DeviceAddress sensorAddresses[NUM_SENSORS];

float lastTemps[NUM_SENSORS] = {0, 0, 0};
unsigned long lastSampleTime = 0;
bool relayTriggered = false;

void setup() {
  Serial.begin(115200);

  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);

  sensors.begin();
  int foundSensors = sensors.getDeviceCount();
  Serial.printf("Found %d DS18B20 sensors\n", foundSensors);

  for (int i = 0; i < NUM_SENSORS && i < foundSensors; i++) {
    if (!sensors.getAddress(sensorAddresses[i], i)) {
      Serial.printf("Could not find address for sensor %d\n", i);
    }
  }

  connectWiFi();
  setupFirebase();
}

void loop() {
  unsigned long now = millis();
  if (now - lastSampleTime < SAMPLE_INTERVAL_MS) return;
  float deltaMinutes = (now - lastSampleTime) / 60000.0;
  lastSampleTime = now;

  sensors.requestTemperatures();

  float temps[NUM_SENSORS];
  float maxRate = 0;
  float maxTemp = 0;

  for (int i = 0; i < NUM_SENSORS; i++) {
    temps[i] = sensors.getTempC(sensorAddresses[i]);
    if (temps[i] == DEVICE_DISCONNECTED_C) {
      Serial.printf("Sensor %d disconnected\n", i);
      continue;
    }

    float rate = (deltaMinutes > 0) ? (temps[i] - lastTemps[i]) / deltaMinutes : 0;
    lastTemps[i] = temps[i];

    if (temps[i] > maxTemp) maxTemp = temps[i];
    if (rate > maxRate) maxRate = rate;
  }

  float current = readCurrent();

  Serial.printf("MaxTemp: %.2fC | MaxRate: %.2fC/min | Current: %.2fA\n",
                maxTemp, maxRate, current);

  checkThresholds(maxTemp, maxRate);
  logToFirebase(temps, current, maxRate);
}

float readCurrent() {
  int raw = analogRead(CURRENT_PIN);
  float voltage_mV = (raw / 4095.0) * 3300.0; // ESP32 ADC, 3.3V ref, 12-bit
  float current = (voltage_mV - ACS712_ZERO_VOLTAGE) / ACS712_MV_PER_AMP;
  return current;
}

void checkThresholds(float maxTemp, float maxRate) {
  bool shouldTrigger = (maxTemp >= TEMP_HARD_LIMIT_C) || (maxRate >= RATE_WARNING_C_PER_MIN);

  if (shouldTrigger && !relayTriggered) {
    digitalWrite(RELAY_PIN, HIGH);
    relayTriggered = true;
    Serial.println("THRESHOLD BREACHED - Relay activated");
  } else if (!shouldTrigger && relayTriggered) {
    // Add hysteresis here before disabling in a real build -
    // don't flap the relay on/off right at the threshold boundary
    digitalWrite(RELAY_PIN, LOW);
    relayTriggered = false;
    Serial.println("Back within safe range - Relay deactivated");
  }
}

void logToFirebase(float temps[], float current, float maxRate) {
  if (WiFi.status() != WL_CONNECTED) return;

  FirebaseJson json;
  for (int i = 0; i < NUM_SENSORS; i++) {
    json.set("temp_" + String(i), temps[i]);
  }
  json.set("current_A", current);
  json.set("max_rate_C_per_min", maxRate);
  json.set("relay_active", relayTriggered);
  json.set("timestamp", (int)(millis() / 1000));

  String path = "/readings/" + String(millis());
  if (!Firebase.RTDB.setJSON(&fbdo, path.c_str(), &json)) {
    Serial.println("Firebase log failed: " + fbdo.errorReason());
  }
}

void connectWiFi() {
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nConnected: " + WiFi.localIP().toString());
}

void setupFirebase() {
  config.host = FIREBASE_HOST;
  config.signer.tokens.legacy_token = FIREBASE_AUTH;
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);
}
