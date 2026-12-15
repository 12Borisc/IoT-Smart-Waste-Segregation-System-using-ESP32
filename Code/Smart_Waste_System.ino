#define BLYNK_TEMPLATE_ID 
#define BLYNK_TEMPLATE_NAME 
#define BLYNK_AUTH_TOKEN 
#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <Stepper.h>
#include <ESP32Servo.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
Servo servo1;
char ssid[] = "wifi_name";
char pass[] = "wifi_password”;
const char* classifyURL = “http://172.20.10.3:5000/classify”;
const char* pingURL = “http://172.20.10.3:5000/ping”;
#define IR_PIN 4
#define PROXI_PIN 5
#define GAS_PIN 13
#define TRIG_PIN 21
#define ECHO_PIN 19
const int MOISTURE_PIN = 34;
const int SERVO_REST = 95;
const int SERVO_OPEN = 180;
const int STEPS = 2048;
#define MOISTURE_THRESHOLD 2000
#define CONFIDENCE_THRESHOLD 0.80
#define STEPS_TO_METAL -512
#define STEPS_TO_WET 512
#define STEPS_TO_PLASTIC 1024
Stepper stepper(STEPS, 14, 26, 27, 25);
bool objectPresent = false;
bool metalHandled = false;
int wasteCount = 0;
void smartDelay(int ms) {
 int start = millis();
 while (millis() – start < ms) {
 Blynk.run();
 if (WiFi.status() != WL_CONNECTED) {
 Serial.println(“[WARNING] WiFi Lost! Reconnecting…”);
 WiFi.begin(ssid, pass);
 int timeout = 0;
 while (WiFi.status() != WL_CONNECTED && timeout < 20) {
 delay(500);
 Serial.print(“.”);
 timeout++;
 }
 if (WiFi.status() == WL_CONNECTED) {
 Serial.println(“\nWiFi Reconnected!”);
 }
 }
 if (!Blynk.connected()) {
 Serial.println(“[WARNING] Blynk Disconnected!”);
 Blynk.connect();
 }
 delay(10);
 }
}
bool metalDetected() {
 int highCount = 0;
 for (int i = 0; i < 5; i++) {
if (digitalRead(PROXI_PIN) == HIGH) highCount++;
 delay(10);
 }
 Serial.print(“[PROXIMITY] HIGH reads: “);
 Serial.print(highCount);
 Serial.println(“/5”);
 return (highCount >= 3);
}
int readMoisture() {
 long sum = 0;
 for (int i = 0; i < 10; i++) {
 sum += analogRead(MOISTURE_PIN);
 delay(20);
 }
 int raw = sum / 10;
 Serial.print(“[MOISTURE] Raw ADC: “);
 Serial.println(raw);
 return raw;
}
float getDistance() {
 digitalWrite(TRIG_PIN, LOW);
 delayMicroseconds(2);
 digitalWrite(TRIG_PIN, HIGH);
 delayMicroseconds(10);
 digitalWrite(TRIG_PIN, LOW);
 long duration = pulseIn(ECHO_PIN, HIGH, 30000);
 float distance = duration * 0.034 / 2;
 return distance;
}
String classifyVisual() {
 Serial.println(“[CAMERA] Requesting classify…”)
if (WiFi.status() != WL_CONNECTED) {
 Serial.println(“[ERROR] No WiFi → DRY”);
 return “dry”;
 }
 HTTPClient http;
 http.begin(classifyURL);
 http.setTimeout(15000); 
 int httpCode = http.GET();
 if (httpCode == 200) {
 String payload = http.getString();
 Serial.print(“[RESPONSE] “);
 Serial.println(payload);
 StaticJsonDocument<256> doc;
 DeserializationError error = deserializeJson(doc, payload);
 if (error) {
 Serial.println(“[ERROR] JSON parse failed → DRY”);
 http.end();
 return “dry”;
 }
 String label = doc[“class”].as<String>();
 float confidence = doc[“confidence”].as<float>();
 http.end();
 label.toLowerCase();
 label.trim();
 Serial.print(“[CAMERA] Label: “);
 Serial.print(label);
 Serial.print(“ | Confidence: “);
 Serial.println(confidence);
 if (confidence < 0.60) {
 Serial.println(“[CAMERA] Low confidence → DRY”);
 return “dry”;
 }
if (label == “plastic”) {
 Serial.println(“[CAMERA] → PLASTIC confirmed”);
 return “plastic”;
 } else {
 Serial.println(“[CAMERA] → DRY”);
 return “dry”;
 }
 } else {
 Serial.print(“[ERROR] HTTP code: “);
 Serial.println(httpCode);
 http.end();
 return “dry”;
 }
}
void dropItem() {
 Serial.println(“[SERVO] Opening…”);
 servo1.write(SERVO_OPEN);
 smartDelay(1000);
 Serial.println(“[SERVO] Closing…”);
 servo1.write(SERVO_REST);
 smartDelay(700);
}
void setup() {
 Serial.begin(115200);
 delay(1000);
 Serial.println(“\n========================”);
 Serial.println(“ SMART WASTE SYSTEM “);
 Serial.println(“========================”);
 pinMode(PROXI_PIN, INPUT_PULLDOWN);
 pinMode(IR_PIN, INPUT);
pinMode(GAS_PIN, INPUT);
 pinMode(TRIG_PIN, OUTPUT);
 pinMode(ECHO_PIN, INPUT);
 servo1.attach(18);
 servo1.write(SERVO_REST);
 stepper.setSpeed(15);
 Serial.print(“Connecting to WiFi”);
 WiFi.begin(ssid, pass);
 int wifiTimeout = 0;
 while (WiFi.status() != WL_CONNECTED) {
 delay(500);
 Serial.print(“.”);
 wifiTimeout++;
 if (wifiTimeout > 20) {
 Serial.println(“\nWiFi FAILED!”);
 break;
 }
 }
 if (WiFi.status() == WL_CONNECTED) {
 Serial.println(“\nWiFi Connected!”);
 Serial.print(“IP: “);
 Serial.println(WiFi.localIP());
 Serial.println(“Connecting to Blynk…”);
 Blynk.config(BLYNK_AUTH_TOKEN);
 if (Blynk.connect()) {
 Serial.println(“Blynk Connected!”);
 } else {
 Serial.println(“Blynk Failed!”);
 }
 HTTPClient http;
 http.begin(pingURL);
 int code = http.GET();
if (code == 200) {
 Serial.println(“[INFO] Flask server OK ✓”);
 } else {
 Serial.println(“[WARN] Flask not reachable”);
 Serial.println(“[WARN] Start classifier.py on PC”);
 }
 http.end();
 }
 Serial.println(“Clearing IR sensor…”);
 while (digitalRead(IR_PIN) == LOW) {
 delay(100);
 }
 Serial.println(“System Ready!”);
 Serial.println(“Drop object to begin.\n”);
}
void loop() {
 Blynk.run();
 if (WiFi.status() != WL_CONNECTED) {
 Serial.println(“[WARNING] WiFi disconnected!”);
 WiFi.begin(ssid, pass);
 smartDelay(3000);
 }
 if (!Blynk.connected()) {
 Serial.println(“[WARNING] Blynk disconnected!”);
 Blynk.connect();
 }
 int gasValue = analogRead(GAS_PIN);
 Serial.print(“[GAS] Value: “);
 Serial.println(gasValue);
 Blynk.virtualWrite(V5, gasValue);
 if (gasValue > 1500) {
 Serial.println(“⚠ WARNING: GAS DETECTED!”);
 }
 float binLevel = getDistance();
 Serial.print(“[BIN LEVEL] Distance: “);
 Serial.print(binLevel);
 Serial.println(“ cm”);
 Blynk.virtualWrite(V1, binLevel);
 if (binLevel < 10) {
 Serial.println(“[WARNING] BIN FULL!”);
 }
 if (metalDetected() && !metalHandled) {
 Serial.println(“━━━━━━━━━━━━━━━━━━━━━━━━━━
”);
 Serial.println(“[CLASS] → METAL”);
 Blynk.virtualWrite(V7, “Metal”);
 wasteCount++;
 Blynk.virtualWrite(V6, wasteCount);
 stepper.step(STEPS_TO_METAL); // -512
 smartDelay(500);
 dropItem();
 stepper.step(-STEPS_TO_METAL); // back to center
 smartDelay(500);
 Serial.println(“[DONE] Metal sorted.”);
 Serial.println(“━━━━━━━━━━━━━━━━━━━━━━━━━━
\n”);
 metalHandled = true;
 smartDelay(2000);
 metalHandled = false;
 return;
 }
 if (digitalRead(IR_PIN) == LOW && !objectPresent) {
 objectPresent = true;
 Serial.println(“\n[IR] Object detected”);
Serial.println(“[INFO] Settling… 3 seconds”);
 smartDelay(3000);
 int rawMoisture = readMoisture();
 if (rawMoisture > 4090) {
 Serial.println(“[ERROR] Nothing on moisture sensor”);
 objectPresent = false;
 return;
 }
 if (rawMoisture < MOISTURE_THRESHOLD) {
 Serial.println(“[CLASS] → WET”);
 Blynk.virtualWrite(V7, “Wet”);
 wasteCount++;
 Blynk.virtualWrite(V6, wasteCount);
 stepper.step(STEPS_TO_WET); // +512
 smartDelay(500);
 dropItem();
 stepper.step(-STEPS_TO_WET); // back to center
 smartDelay(500);
 Serial.println(“[DONE] Wet waste sorted.”);
 }
 else {
 Serial.println(“[INFO] Not wet → camera check”);
 smartDelay(2000);
 String result = classifyVisual();
 if (result == “plastic”) {
 Serial.println(“[CLASS] → PLASTIC”);
 Blynk.virtualWrite(V7, “Plastic”);
 wasteCount++;
 Blynk.virtualWrite(V6, wasteCount);
 stepper.step(STEPS_TO_PLASTIC); 
 smartDelay(500);
 dropItem();
stepper.step(-STEPS_TO_PLASTIC); 
 smartDelay(500);
 Serial.println(“[DONE] Plastic sorted.”);
 } else {
 Serial.println(“[CLASS] → DRY”);
 Blynk.virtualWrite(V7, “Dry”);
 wasteCount++;
 Blynk.virtualWrite(V6, wasteCount);
 dropItem(); 
 Serial.println(“[DONE] Dry waste sorted.”);
 }
 }
 }
 if (objectPresent && digitalRead(IR_PIN) == HIGH) {
 objectPresent = false;
 Serial.println(“[IR] Holder clear. Ready.\n”);
 smartDelay(500);
 }
 smartDelay(100);
}
