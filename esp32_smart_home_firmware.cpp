#include <WiFi.h>
#include <WebServer.h>
#include <DHT.h>

// =========================================================================
// WI-FI CREDENTIALS (2.4 GHz Network Only)
// =========================================================================
const char* ssid = "YOUR_WIFI_NAME";
const char* password = "YOUR_WIFI_PASSWORD";

// =========================================================================
// PIN DEFINITIONS
// =========================================================================
#define DHTPIN 4
#define DHTTYPE DHT11
#define LDR_PIN 34       // 3-pin LM393 LDR DO pin (HIGH = Dark, LOW = Bright)
#define TRIG_PIN 5
#define ECHO_PIN 18
#define IR_PIN 19        // Active-LOW IR obstacle sensor
#define SERVO_PIN 13     // SG90 Servo PWM
#define RELAY1_PIN 25    // Active-LOW Relay 1
#define RELAY2_PIN 26    // Active-LOW Relay 2
#define FAN_IN1 27
#define FAN_IN2 14
#define FAN_ENA 32       // Outer ENA prong on L298N
#define BUZZER_PIN 23    // Active Buzzer (+)
#define LED_PIN 2        // Room LED (+) via 220-ohm resistor

DHT dht(DHTPIN, DHTTYPE);
WebServer server(80);

// =========================================================================
// SYSTEM STATES & TIMERS
// =========================================================================
bool autoMode = true;
bool securityArmed = false;
bool lightState = false;
bool fanState = false;
bool relay1State = false;
bool relay2State = false;
bool doorOpen = false;
bool alarmActive = false;

float cachedTemp = 26.0;
float cachedHum = 60.0;
float cachedDist = 100.0;

unsigned long doorUnlockTime = 0;
unsigned long lastDhtReadTime = 0;
unsigned long lastUltrasonicTime = 0;
unsigned long lastIntruderSeenTime = 0;

// =========================================================================
// HARDWARE PWM HELPERS (ESP32 Core v3.x Safe)
// =========================================================================
void setServoAngle(int angle) {
  int duty = map(angle, 0, 180, 1638, 8192); // 0.5ms - 2.5ms at 50Hz (16-bit)
  ledcWrite(SERVO_PIN, duty);
}

void setFanSpeed(uint8_t speed8Bit) {
  ledcWrite(FAN_ENA, speed8Bit); // 0 - 255 at 1000Hz (8-bit)
}

// =========================================================================
// ULTRASONIC DISTANCE WITH TIMEOUT FILTERING
// =========================================================================
float readUltrasonicCM() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  long duration = pulseIn(ECHO_PIN, HIGH, 30000); // 30ms timeout (~5m)
  if (duration <= 0) {
    return -1.0; // Return -1 on timeout so valid readings aren't overwritten
  }
  return (duration * 0.0343) / 2.0;
}

void openDoor() {
  setServoAngle(90);
  doorOpen = true;
  doorUnlockTime = millis();
}

// =========================================================================
// WEB SERVER CORS & API HANDLERS
// =========================================================================
void sendCORS() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, OPTIONS");
  server.sendHeader("Cache-Control", "no-store");
}

void handleStatus() {
  sendCORS();
  bool isDark = (digitalRead(LDR_PIN) == HIGH);

  String json = "{";
  json += "\"temp\":" + String(cachedTemp, 1) + ",";
  json += "\"hum\":" + String(cachedHum, 0) + ",";
  json += "\"dark\":" + String(isDark ? "true" : "false") + ",";
  json += "\"dist\":" + String(cachedDist, 1) + ",";
  json += "\"auto\":" + String(autoMode ? "true" : "false") + ",";
  json += "\"sec\":" + String(securityArmed ? "true" : "false") + ",";
  json += "\"alarm\":" + String(alarmActive ? "true" : "false") + ",";
  json += "\"light\":" + String(lightState ? "true" : "false") + ",";
  json += "\"fan\":" + String(fanState ? "true" : "false") + ",";
  json += "\"r1\":" + String(relay1State ? "true" : "false") + ",";
  json += "\"r2\":" + String(relay2State ? "true" : "false") + ",";
  json += "\"door\":" + String(doorOpen ? "true" : "false");
  json += "}";

  server.send(200, "application/json", json);
}

void applyOutputs() {
  digitalWrite(LED_PIN, lightState ? HIGH : LOW);
  digitalWrite(RELAY1_PIN, relay1State ? LOW : HIGH);
  digitalWrite(RELAY2_PIN, relay2State ? LOW : HIGH);

  if (fanState) {
    digitalWrite(FAN_IN1, HIGH);
    digitalWrite(FAN_IN2, LOW);
    setFanSpeed(200);
  } else {
    digitalWrite(FAN_IN1, LOW);
    digitalWrite(FAN_IN2, LOW);
    setFanSpeed(0);
  }
}

void handleToggle() {
  String dev = server.arg("dev");
  if (dev == "auto") {
    autoMode = !autoMode;
  } else if (dev == "sec") {
    securityArmed = !securityArmed;
    if (!securityArmed) {
      alarmActive = false;
      digitalWrite(BUZZER_PIN, LOW);
    }
  } else if (dev == "light") {
    autoMode = false;
    lightState = !lightState;
  } else if (dev == "fan") {
    autoMode = false;
    fanState = !fanState;
  } else if (dev == "r1") {
    relay1State = !relay1State;
  } else if (dev == "r2") {
    relay2State = !relay2State;
  } else if (dev == "door") {
    openDoor();
  }

  applyOutputs();
  handleStatus();
}

// =========================================================================
// SETUP
// =========================================================================
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n--- Booting ESP32 Smart Home Hub ---");

  dht.begin();

  // Attach hardware LEDC channels cleanly (avoids analogWrite timer conflicts)
  ledcAttach(SERVO_PIN, 50, 16);   // 50Hz, 16-bit for SG90 Servo
  ledcAttach(FAN_ENA, 1000, 8);    // 1kHz, 8-bit PWM for L298N Fan
  setServoAngle(0);
  setFanSpeed(0);

  pinMode(LDR_PIN, INPUT);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(IR_PIN, INPUT);
  pinMode(RELAY1_PIN, OUTPUT);
  pinMode(RELAY2_PIN, OUTPUT);
  pinMode(FAN_IN1, OUTPUT);
  pinMode(FAN_IN2, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);

  // Start with Active-LOW relays OFF and buzzer silent
  digitalWrite(RELAY1_PIN, HIGH);
  digitalWrite(RELAY2_PIN, HIGH);
  digitalWrite(BUZZER_PIN, LOW);
  digitalWrite(LED_PIN, LOW);

  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nConnected! ESP32 IP: " + WiFi.localIP().toString());

  server.on("/status", handleStatus);
  server.on("/toggle", handleToggle);
  server.onNotFound([]() {
    if (server.method() == HTTP_OPTIONS) {
      sendCORS();
      server.send(204);
    } else {
      server.send(404, "text/plain", "Not Found");
    }
  });
  server.begin();
}

// =========================================================================
// MAIN LOOP (Non-Blocking & Debounced)
// =========================================================================
void loop() {
  server.handleClient();
  unsigned long now = millis();

  // 1. Touchless IR Door Trigger
  if (digitalRead(IR_PIN) == LOW && !doorOpen) {
    openDoor();
  }
  if (doorOpen && (now - doorUnlockTime >= 3000)) {
    setServoAngle(0);
    doorOpen = false;
  }

  // 2. Read DHT11 every 2000ms (DHT11 max sampling rate is 1Hz)
  if (now - lastDhtReadTime >= 2000) {
    lastDhtReadTime = now;
    float t = dht.readTemperature();
    float h = dht.readHumidity();
    if (!isnan(t)) cachedTemp = t;
    if (!isnan(h)) cachedHum = h;
  }

  // 3. Automated Climate & Lighting Logic
  if (autoMode) {
    lightState = (digitalRead(LDR_PIN) == HIGH); // Turn LED ON when dark
    fanState = (cachedTemp >= 30.0);             // Turn Fan ON when >= 30°C
  }

  // 4. Read Ultrasonic every 120ms & Hold Buzzer Smoothly
  if (now - lastUltrasonicTime >= 120) {
    lastUltrasonicTime = now;
    float d = readUltrasonicCM();
    if (d > 0) {
      cachedDist = d;
      if (securityArmed && cachedDist < 20.0) {
        lastIntruderSeenTime = now;
      }
    }
  }

  // Keep buzzer ON continuously while object is < 20cm (with 600ms anti-glitch hold)
  if (securityArmed && (now - lastIntruderSeenTime < 600) && lastIntruderSeenTime > 0) {
    alarmActive = true;
    digitalWrite(BUZZER_PIN, HIGH);
  } else {
    alarmActive = false;
    digitalWrite(BUZZER_PIN, LOW);
  }

  // 5. Apply steady actuator states
  applyOutputs();
}