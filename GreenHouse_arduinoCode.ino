#define BLYNK_TEMPLATE_ID "TMPL6uz-HKFxi"
#define BLYNK_TEMPLATE_NAME "GreenHouse 1"
#define BLYNK_AUTH_TOKEN "MxB_Z8JL54adizQei5a_oMhYk7gcf0US"

#include <ESP8266WiFi.h>
#include <BlynkSimpleEsp8266.h>
#include <DHT.h>
#include <Servo.h>
#include <ArduinoJson.h>
#include <ESP8266HTTPClient.h>

// -------- WIFI ----------
char ssid[] = "Yeasir Arafat";
char pass[] = "asdfghjkl";

// -------- ML SERVER IP --------
String ML_SERVER = "http://192.168.113.192:5000/predict";

// -------- SENSORS & PINS --------
#define DHTPIN D5
#define DHTTYPE DHT11
#define SOIL_PIN D1
#define LDR_PIN D2
#define MQ135_PIN A0

#define RELAY_PUMP D6
#define RELAY_FAN D7
#define SERVO_PIN D4

DHT dht(DHTPIN, DHTTYPE);
Servo roofServo;

// Actuator states
int pumpState = 0;   // 0=off 1=on
int fanState = 0;
int roofState = 0;

// Flags to track if Blynk is overriding
bool manualPump = false;
bool manualFan = false;
bool manualRoof = false;

// ---------------------- BLYNK INPUTS ----------------------

// Pump button
BLYNK_WRITE(V10) {
  manualPump = true;
  pumpState = param.asInt();
  digitalWrite(RELAY_PUMP, pumpState ? LOW : HIGH);
  Blynk.virtualWrite(V6, pumpState);
}

// Fan button
BLYNK_WRITE(V11) {
  manualFan = true;
  fanState = param.asInt();
  digitalWrite(RELAY_FAN, fanState ? LOW : HIGH);
  Blynk.virtualWrite(V7, fanState);
}

// Roof button
BLYNK_WRITE(V5) {
  manualRoof = true;
  roofState = param.asInt();
  roofServo.write(roofState ? 180 : 0);
  Blynk.virtualWrite(V8, roofState);
}

void setup() {
  Serial.begin(115200);

  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);

  dht.begin();

  pinMode(SOIL_PIN, INPUT);
  pinMode(LDR_PIN, INPUT);
  pinMode(MQ135_PIN, INPUT);

  pinMode(RELAY_PUMP, OUTPUT);
  pinMode(RELAY_FAN, OUTPUT);

  digitalWrite(RELAY_PUMP, HIGH);
  digitalWrite(RELAY_FAN, HIGH);

  roofServo.attach(SERVO_PIN);
  roofServo.write(0);
  Blynk.virtualWrite(V8, 0);
}

void loop() {
  Blynk.run();

  int soilVal = !digitalRead(SOIL_PIN);
  int ldrVal = !digitalRead(LDR_PIN);
  int mqVal = analogRead(MQ135_PIN);
  float temp = dht.readTemperature();
  float hum = dht.readHumidity();

  // -------- SEND SENSOR DATA TO BLYNK --------
  Blynk.virtualWrite(V0, temp);
  Blynk.virtualWrite(V1, hum);
  Blynk.virtualWrite(V2, soilVal);
  Blynk.virtualWrite(V3, ldrVal);
  Blynk.virtualWrite(V4, mqVal);

  Serial.println("Sending data to ML server...");

  // -------- SEND TO ML SERVER --------
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    WiFiClient client;

    http.begin(client, ML_SERVER);
    http.addHeader("Content-Type", "application/json");

    String json = "{\"temp\":" + String(temp) +
                  ",\"humidity\":" + String(hum) +
                  ",\"soil\":" + String(soilVal) +
                  ",\"gas\":" + String(mqVal) +
                  ",\"light\":" + String(ldrVal) + "}";

    int httpCode = http.POST(json);

    if (httpCode == 200) {
      String response = http.getString();
      Serial.println("ML Response: " + response);

      // parse JSON
      StaticJsonDocument<200> doc;
      deserializeJson(doc, response);

      int predPump = doc["pump"];
      int predFan = doc["fan"];
      int predRoof = doc["roof"];

      // -------- APPLY ML PREDICTION IF NO MANUAL CONTROL --------
      if (!manualPump) {
        digitalWrite(RELAY_PUMP, predPump ? LOW : HIGH);
        Blynk.virtualWrite(V6, predPump);
      }

      if (!manualFan) {
        digitalWrite(RELAY_FAN, predFan ? LOW : HIGH);
        Blynk.virtualWrite(V7, predFan);
      }

      if (!manualRoof) {
        roofServo.write(predRoof ? 0 : 180);
        Blynk.virtualWrite(V8, predRoof);
      }
    }

    http.end();
  }

  delay(3000);
}
