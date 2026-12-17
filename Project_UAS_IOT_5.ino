#define BLYNK_TEMPLATE_ID   "TMPL6lMfYvyZE"
#define BLYNK_TEMPLATE_NAME "Smart Water System"
#define BLYNK_AUTH_TOKEN    "fLErfbtIBHCK5OhK_eze_rgppnYyOjEH"

#define BLYNK_PRINT Serial

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <PubSubClient.h>
#include <time.h>

// =====================================
// WIFI
// =====================================
char ssid[] = "Wira";
char pass[] = "87654321";

// =====================================
// MQTT BROKER
// =====================================
const char* mqtt_server = "broker.emqx.io";
const int mqtt_port = 1883;
const char* mqtt_topic = "SmartWaterKelompok5";

WiFiClient espClient;
PubSubClient mqttClient(espClient);

// =====================================
// NTP & SEQUENCE (TAMBAHAN)
// =====================================
const char* ntpServer = "pool.ntp.org";
unsigned long seq = 0;

uint64_t getTimestampMs() {
  struct timeval tv;
  if (gettimeofday(&tv, NULL) == 0) {
    return (uint64_t)tv.tv_sec * 1000ULL + (uint64_t)(tv.tv_usec / 1000ULL);
  }
  return 0;
}

// =====================================
// PIN ESP32
// =====================================
#define TRIG_PIN   18
#define ECHO_PIN   19
#define IR_PIN     23
#define RELAY_PIN  22
#define BUZZER_PIN 21

// =====================================
// LOGIKA KOMPONEN
// =====================================
#define RELAY_ON    LOW
#define RELAY_OFF   HIGH

#define IR_DETECTED LOW

// =====================================
// PENGATURAN AIR
// =====================================
const float TANK_HEIGHT    = 17.0;
const float EMPTY_DISTANCE = 17.0;
const float FULL_DISTANCE  = 5.0;

// =====================================
// PENGATURAN INTERVAL
// =====================================
const unsigned long SENSOR_INTERVAL    = 300;
const unsigned long IR_INTERVAL        = 30;
const unsigned long PUBLISH_INTERVAL   = 1000;
const unsigned long HAND_OFF_DELAY     = 1000;
const unsigned long RECONNECT_INTERVAL = 5000;

// =====================================
// TIMER
// =====================================
unsigned long lastSensorRead   = 0;
unsigned long lastIRRead       = 0;
unsigned long lastPublish      = 0;
unsigned long lastHandDetected = 0;
unsigned long lastMQTTAttempt  = 0;
unsigned long lastBlynkAttempt = 0;

// =====================================
// STATUS SENSOR
// =====================================
float distance    = -1;
float waterHeight = 0;

bool handDetected = false;
bool pumpOn       = false;
bool emptyAlarm   = false;
bool waterFull    = false;

// =====================================
// FILTER ALARM
// =====================================
int emptyCounter  = 0;
int normalCounter = 0;

const int ALARM_CONFIRM_COUNT = 3;

// =====================================
// KONEKSI WIFI
// =====================================
void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  static unsigned long lastAttempt = 0;
  unsigned long now = millis();

  if (now - lastAttempt < RECONNECT_INTERVAL) {
    return;
  }

  lastAttempt = now;

  Serial.println("Menghubungkan WiFi...");

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, pass);
}

// =====================================
// PEMBACAAN INFRARED
// =====================================
bool readInfrared() {
  int detected = 0;

  for (int i = 0; i < 5; i++) {
    if (digitalRead(IR_PIN) == IR_DETECTED) {
      detected++;
    }
    delay(2);
  }

  return detected >= 4;
}

// =====================================
// UPDATE INFRARED
// =====================================
void updateInfrared() {
  unsigned long now = millis();

  if (now - lastIRRead < IR_INTERVAL) {
    return;
  }

  lastIRRead = now;

  bool reading = readInfrared();

  if (reading) {
    handDetected = true;
    lastHandDetected = now;
  } else {
    if (now - lastHandDetected >= HAND_OFF_DELAY) {
      handDetected = false;
    }
  }

  pumpOn = handDetected;

  digitalWrite(RELAY_PIN, pumpOn ? RELAY_ON : RELAY_OFF);
}

// =====================================
// PEMBACAAN ULTRASONIC
// =====================================
float readDistance() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);

  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);

  digitalWrite(TRIG_PIN, LOW);

  unsigned long duration = pulseIn(ECHO_PIN, HIGH, 30000);

  if (duration == 0) {
    return -1;
  }

  float result = duration * 0.0343 / 2.0;

  if (result < 2.0 || result > 400.0) {
    return -1;
  }

  return result;
}

// =====================================
// STATUS AIR
// =====================================
String getWaterStatus() {
  if (distance < 0) {
    return "SENSOR_ERROR";
  }

  if (waterFull) {
    return "PENUH";
  }

  if (emptyAlarm) {
    return "KOSONG";
  }

  return "AIR_TERSEDIA";
}

// =====================================
// UPDATE SENSOR AIR
// =====================================
void updateSensors() {
  float newDistance = readDistance();

  if (newDistance >= 0) {
    distance = newDistance;
    waterHeight = TANK_HEIGHT - distance;

    if (waterHeight < 0) {
      waterHeight = 0;
    }

    if (waterHeight > TANK_HEIGHT) {
      waterHeight = TANK_HEIGHT;
    }

    // DETEKSI AIR KOSONG
    if (distance >= EMPTY_DISTANCE) {
      emptyCounter++;
      normalCounter = 0;
    } else {
      normalCounter++;
      emptyCounter = 0;
    }

    // KONFIRMASI AIR KOSONG
    if (emptyCounter >= ALARM_CONFIRM_COUNT) {
      emptyAlarm = true;
    }

    // KONFIRMASI AIR NORMAL
    if (normalCounter >= ALARM_CONFIRM_COUNT) {
      emptyAlarm = false;
    }

    // DETEKSI AIR PENUH
    waterFull = (distance <= FULL_DISTANCE);
  } else {
    Serial.println("PERINGATAN: Pembacaan ultrasonic gagal!");
  }

  // BUZZER
  digitalWrite(BUZZER_PIN, emptyAlarm ? HIGH : LOW);

  // DEBUG BUZZER
  Serial.print("Counter kosong: ");
  Serial.println(emptyCounter);

  Serial.print("Status alarm: ");
  Serial.println(emptyAlarm ? "AKTIF" : "MATI");
}

// =====================================
// MQTT RECONNECT
// =====================================
void reconnectMQTT() {
  if (WiFi.status() != WL_CONNECTED) {
    return;
  }

  if (mqttClient.connected()) {
    return;
  }

  unsigned long now = millis();

  if (now - lastMQTTAttempt < RECONNECT_INTERVAL) {
    return;
  }

  lastMQTTAttempt = now;

  String clientId = "SmartWaterESP32_" + String((uint32_t)ESP.getEfuseMac(), HEX);

  Serial.println("Menghubungkan MQTT...");

  if (mqttClient.connect(clientId.c_str())) {
    Serial.println("MQTT BERHASIL TERHUBUNG");
  } else {
    Serial.print("MQTT GAGAL. State: ");
    Serial.println(mqttClient.state());
  }
}

// =====================================
// BLYNK RECONNECT
// =====================================
void reconnectBlynk() {
  if (WiFi.status() != WL_CONNECTED) {
    return;
  }

  if (Blynk.connected()) {
    return;
  }

  unsigned long now = millis();

  if (now - lastBlynkAttempt < RECONNECT_INTERVAL) {
    return;
  }

  lastBlynkAttempt = now;

  Serial.println("Menghubungkan Blynk...");

  if (Blynk.connect(1000)) {
    Serial.println("BLYNK BERHASIL TERHUBUNG");
  } else {
    Serial.println("BLYNK BELUM TERHUBUNG");
  }
}

// =====================================
// PUBLISH MQTT JSON
// =====================================
void publishMQTT() {
  if (!mqttClient.connected()) {
    return;
  }

  seq++;
  uint64_t timestamp_ms = getTimestampMs();

  char payload[512];

  snprintf(
    payload,
    sizeof(payload),
    "{"
      "\"project\":\"Smart Water System\","
      "\"kelompok\":5,"
      "\"seq\":%lu,"
      "\"timestamp_ms\":%llu,"
      "\"sensor\":{"
        "\"infrared\":\"%s\","
        "\"ultrasonic\":{"
          "\"distance\":%.2f,"
          "\"water_height\":%.2f"
        "}"
      "},"
      "\"pump\":\"%s\","
      "\"water_status\":\"%s\","
      "\"buzzer\":\"%s\","
      "\"alert\":%d"
    "}",
    seq,
    timestamp_ms,
    handDetected ? "TERDETEKSI" : "TIDAK TERDETEKSI",
    distance,
    waterHeight,
    pumpOn ? "ON" : "OFF",
    getWaterStatus().c_str(),
    emptyAlarm ? "ON" : "OFF",
    emptyAlarm ? 1 : 0
  );

  bool success = mqttClient.publish(mqtt_topic, payload);

  if (success) {
    Serial.println();
    Serial.println("===== MQTT STREAMING =====");

    Serial.print("Topic: ");
    Serial.println(mqtt_topic);

    Serial.println("JSON DATA:");
    Serial.println(payload);

    Serial.println("DATA TERKIRIM");
    Serial.println("==========================");
  } else {
    Serial.println("GAGAL MENGIRIM MQTT");
  }
}

// =====================================
// PUBLISH BLYNK
// =====================================
void publishBlynk() {
  if (!Blynk.connected()) {
    return;
  }

  if (distance >= 0) {
    Blynk.virtualWrite(V0, distance);
  }

  Blynk.virtualWrite(V1, getWaterStatus());
  Blynk.virtualWrite(V2, handDetected ? "TERDETEKSI" : "TIDAK TERDETEKSI");
  Blynk.virtualWrite(V3, pumpOn ? "ON" : "OFF");
  Blynk.virtualWrite(V4, emptyAlarm ? 1 : 0);
  Blynk.virtualWrite(V5, waterHeight);
}

// =====================================
// SERIAL MONITOR
// =====================================
void printStatus() {
  Serial.println();
  Serial.println("===== SMART WATER SYSTEM =====");

  Serial.print("Seq: ");
  Serial.println(seq);

  Serial.print("Timestamp (ms): ");
  Serial.println(getTimestampMs());

  Serial.print("Infrared: ");
  Serial.println(handDetected ? "TERDETEKSI" : "TIDAK TERDETEKSI");

  Serial.print("Jarak air: ");
  Serial.print(distance);
  Serial.println(" cm");

  Serial.print("Tinggi air: ");
  Serial.print(waterHeight);
  Serial.println(" cm");

  Serial.print("Pompa: ");
  Serial.println(pumpOn ? "ON" : "OFF");

  Serial.print("Status air: ");
  Serial.println(getWaterStatus());

  Serial.print("Buzzer: ");
  Serial.println(emptyAlarm ? "ON" : "OFF");

  Serial.print("WiFi: ");
  Serial.println(WiFi.status() == WL_CONNECTED ? "TERHUBUNG" : "PUTUS");

  Serial.print("Blynk: ");
  Serial.println(Blynk.connected() ? "TERHUBUNG" : "PUTUS");

  Serial.print("MQTT: ");
  Serial.println(mqttClient.connected() ? "TERHUBUNG" : "PUTUS");

  Serial.println("==============================");
}

// =====================================
// SETUP
// =====================================
void setup() {
  Serial.begin(115200);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(IR_PIN, INPUT_PULLUP);
  pinMode(RELAY_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  digitalWrite(TRIG_PIN, LOW);
  digitalWrite(RELAY_PIN, RELAY_OFF);
  digitalWrite(BUZZER_PIN, LOW);

  Serial.println();
  Serial.println("SMART WATER SYSTEM STARTING");

  // WIFI
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, pass);

  Serial.print("Menghubungkan WiFi");

  unsigned long startTime = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startTime < 15000) {
    delay(300);
    Serial.print(".");
  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("WIFI TERHUBUNG");
    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());

    // SINKRONISASI NTP (TAMBAHAN)
    configTime(0, 0, ntpServer);
    Serial.print("Sinkronisasi NTP");

    struct tm timeinfo;
    int retry = 0;
    while (!getLocalTime(&timeinfo) && retry < 10) {
      delay(500);
      Serial.print(".");
      retry++;
    }

    Serial.println();
    Serial.println("NTP SIAP");
  } else {
    Serial.println("WIFI BELUM TERHUBUNG");
  }

  // BLYNK
  Blynk.config(BLYNK_AUTH_TOKEN);

  if (WiFi.status() == WL_CONNECTED) {
    if (Blynk.connect(10000)) {
      Serial.println("BLYNK TERHUBUNG");
    } else {
      Serial.println("BLYNK BELUM TERHUBUNG");
    }
  }

  // MQTT
  mqttClient.setServer(mqtt_server, mqtt_port);
  mqttClient.setBufferSize(512);
  mqttClient.setKeepAlive(30);

  Serial.println("MQTT SIAP");
  Serial.println("SMART WATER SYSTEM SIAP");
}

// =====================================
// LOOP
// =====================================
void loop() {
  connectWiFi();

  if (WiFi.status() == WL_CONNECTED) {
    Blynk.run();
    reconnectBlynk();
  }

  reconnectMQTT();
  mqttClient.loop();

  unsigned long now = millis();

  updateInfrared();

  if (now - lastSensorRead >= SENSOR_INTERVAL) {
    lastSensorRead = now;
    updateSensors();
    printStatus();
  }

  if (now - lastPublish >= PUBLISH_INTERVAL) {
    lastPublish = now;
    publishBlynk();
    publishMQTT();
  }
}