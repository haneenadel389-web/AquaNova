#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>
#include <EEPROM.h>
#include <string.h>

#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

// ================= [WIFI] Settings =================
#define WIFI_SSID      "YOUR_WIFI"
#define WIFI_PASSWORD  "YOUR_PASSWORD"

#define BACKEND_URL    "http://192.168.1.14:5000"

#define DEVICE_SECRET  "YOUR_DEVICE_SECRET"

// ================= Pins =================
#define DHTPIN        4
#define DHTTYPE       DHT11
#define SOIL_PIN      34
#define LDR_PIN       27
#define RELAY_PIN     26
#define FLOW_PIN      25

// ================= Soil Calibration =================
const int SOIL_DRY_RAW = 1023;   // 0%
const int SOIL_WET_RAW = 500;    // 100%

// ================= Irrigation Thresholds (%) =================
const int DRY_PERCENT = 30;
const int WET_PERCENT = 50;

// ================= Flow =================
const float LITERS_PER_PULSE = 1.0 / 450.0;
const float TARGET_VOLUME    = 0.25;

// ================= Timing =================
const unsigned long PUMP_TIMEOUT_MS = 60000UL;
const unsigned long COOLDOWN_MS     = 100000UL;
const unsigned long SOAKING_MS      = 15000UL;

// ================= EEPROM =================
#define EEPROM_ADDR 0
#define EEPROM_SIZE 16

// ================= Objects =================
DHT dht(DHTPIN, DHTTYPE);
LiquidCrystal_I2C lcd(0x27, 16, 2);

// ================= State =================
bool          relayOn            = false;
bool          soilWasDry         = false;
unsigned long pumpStart          = 0;
unsigned long lastIrrigationTime = 0;
float         liters             = 0.0;
float         totalLiters        = 0.0;
float         savedLiters        = 0.0;

// ================= Flow Interrupt =================
volatile unsigned long pulseCount = 0;
portMUX_TYPE pulseMux = portMUX_INITIALIZER_UNLOCKED;

void IRAM_ATTR flowISR() {
  portENTER_CRITICAL_ISR(&pulseMux);
  pulseCount++;
  portEXIT_CRITICAL_ISR(&pulseMux);
}

unsigned long safeReadPulses() {
  portENTER_CRITICAL(&pulseMux);
  unsigned long val = pulseCount;
  portEXIT_CRITICAL(&pulseMux);
  return val;
}

void resetPulses() {
  portENTER_CRITICAL(&pulseMux);
  pulseCount = 0;
  portEXIT_CRITICAL(&pulseMux);
}

int   lastMoisture = -1;
int   lastLight    = -1;
int   lastRelay    = -1;
int   lastLiters   = -1;
float lastTemp     = -999;
float lastHum      = -999;

// ================= [WIFI] Backend =================
const unsigned long SYNC_INTERVAL_MS         = 3000UL;
const unsigned long SYNC_INTERVAL_PUMPING_MS = 5000UL;
const unsigned long RETRY_AFTER_FAIL_MS      = 15000UL;

unsigned long lastSync      = 0;
unsigned long lastFailAt    = 0;
unsigned long lastWifiRetry = 0;
bool          lastPostOK    = true;

void wifiBegin() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long t = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t < 8000UL) {
    delay(250);
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("WiFi OK: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("WiFi failed -> running offline");
  }
}

bool httpPostJson(const char* path, const char* body) {
  if (WiFi.status() != WL_CONNECTED) return false;

  String url = String(BACKEND_URL) + path;
  int code = -1;

  if (url.startsWith("https://")) {
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    http.setConnectTimeout(1000);
    http.setTimeout(5000);
    http.begin(client, url);
    http.addHeader("Content-Type", "application/json");
    http.addHeader("x-device-secret", DEVICE_SECRET);
    code = http.POST(String(body));
    http.end();
  } else {
    WiFiClient client;
    HTTPClient http;
    http.setConnectTimeout(1000);
    http.setTimeout(5000);
    http.begin(client, url);
    http.addHeader("Content-Type", "application/json");
    http.addHeader("x-device-secret", DEVICE_SECRET);
    code = http.POST(String(body));
    http.end();
  }

  if (code != 200) {
    Serial.print("POST ");
    Serial.print(path);
    Serial.print(" failed, code: ");
    Serial.println(code);
    return false;
  }
  return true;
}

void reportIrrigation(const char* statusText) {
  if (WiFi.status() != WL_CONNECTED) return;

  char body[160];
  snprintf(body, sizeof(body),
           "{\"durationSec\":%lu,\"liters\":%.3f,\"trigger\":\"Auto\",\"status\":\"%s\"}",
           (millis() - pumpStart) / 1000UL, liters, statusText);

  httpPostJson("/api/irrigation", body);
}

void syncBackend(int soilRaw, int moisture, int light, float temp, float hum,
                 bool dhtOK, bool force) {
  unsigned long now = millis();

  if (WiFi.status() != WL_CONNECTED) {
    if (now - lastWifiRetry > 30000UL) {
      lastWifiRetry = now;
      WiFi.reconnect();
    }
    return;
  }

  if (!force) {
    unsigned long interval = relayOn ? SYNC_INTERVAL_PUMPING_MS : SYNC_INTERVAL_MS;
    if (now - lastSync < interval) return;

    if (!lastPostOK && relayOn) return;
    if (!lastPostOK && now - lastFailAt < RETRY_AFTER_FAIL_MS) return;
  }
  lastSync = now;

  float liveTotal = totalLiters + (relayOn ? liters : 0.0f);

  char body[256];
  snprintf(body, sizeof(body),
           "{\"soilRaw\":%d,\"moisture\":%d,\"temperature\":%.1f,\"humidity\":%.1f,"
           "\"light\":\"%s\",\"dhtOK\":%s,\"totalLiters\":%.3f,\"pumpState\":%s}",
           soilRaw, moisture,
           dhtOK ? temp : 0.0f,
           dhtOK ? hum  : 0.0f,
           light ? "Dark" : "Bright",
           dhtOK ? "true" : "false",
           liveTotal,
           relayOn ? "true" : "false");

  lastPostOK = httpPostJson("/api/sensors", body);
  if (!lastPostOK) lastFailAt = millis();
}

// ================= LCD Buffers =================
char line1[17];
char line2[17];

// ================= LCD Helper =================
void lcdPrint(const char* l1, const char* l2) {
  lcd.setCursor(0, 0);
  lcd.print(l1);
  for (int i = strlen(l1); i < 16; i++) lcd.print(" ");
  lcd.setCursor(0, 1);
  lcd.print(l2);
  for (int i = strlen(l2); i < 16; i++) lcd.print(" ");
}

// ================= DHT Read with Retry =================
bool readDHT(float &temp, float &hum) {
  for (int attempt = 0; attempt < 3; attempt++) {
    temp = dht.readTemperature();
    hum  = dht.readHumidity();
    if (!isnan(temp) && !isnan(hum)) return true;
    delay(500);
  }
  return false;
}

// ================= Relay Control =================
void setRelay(bool on) {
  relayOn = on;
  digitalWrite(RELAY_PIN, on ? HIGH : LOW);
}

// ================= Save EEPROM if Changed =================
void saveIfChanged() {
  if (totalLiters != savedLiters) {
    EEPROM.put(EEPROM_ADDR, totalLiters);
    EEPROM.commit();
    savedLiters = totalLiters;
    Serial.println("EEPROM saved.");
  }
}

// ================= Stop Pump =================
void stopPump() {
  setRelay(false);
  totalLiters += liters;
  saveIfChanged();
  lastIrrigationTime = millis();
  soilWasDry = false;

  lastMoisture = -1;
  lastTemp     = -999;
  lastHum      = -999;
}

// ================= Update Sensor Screen =================
void updateScreen(int moisture, int light, float temp, float hum, bool dhtOK) {

  int litersX100 = (int)(liters * 100);

  bool changed = (moisture != lastMoisture)  ||
                 (light    != lastLight)      ||
                 ((int)relayOn != lastRelay)  ||
                 (relayOn && litersX100 != lastLiters) ||
                 (dhtOK && (abs(temp - lastTemp) >= 1.0 ||
                            abs(hum  - lastHum)  >= 1.0));

  if (!changed) return;

  if (relayOn) {
    char lBuff[6], tgBuff[6];
    dtostrf(liters,        4, 2, lBuff);
    dtostrf(TARGET_VOLUME, 4, 2, tgBuff);
    snprintf(line1, sizeof(line1), "PUMP %s/%sL", lBuff, tgBuff);
  } else {
    snprintf(line1, sizeof(line1), "S:%d%% %s",
             moisture, light ? "Dark" : "Lite");
  }

  if (!dhtOK) {
    snprintf(line2, sizeof(line2), "DHT Error!");
  } else {
    char tBuff[5], hBuff[5];
    dtostrf(temp, 3, 0, tBuff);
    dtostrf(hum,  3, 0, hBuff);
    snprintf(line2, sizeof(line2), "T:%sC H:%s%%", tBuff, hBuff);
  }

  lcdPrint(line1, line2);

  lastMoisture = moisture;
  lastLight    = light;
  lastRelay    = (int)relayOn;
  lastLiters   = litersX100;
  if (dhtOK) { lastTemp = temp; lastHum = hum; }
}

void showSoakingScreen(float temp, float hum, bool dhtOK) {
  unsigned long remaining = (SOAKING_MS - (millis() - lastIrrigationTime)) / 1000;
  bool showSoak = ((millis() / 3000) % 2 == 0);

  if (showSoak) {
    snprintf(line1, sizeof(line1), "Water Soaking...");
  } else if (dhtOK) {
    char sBuff[5], uBuff[5];
    dtostrf(temp, 3, 0, sBuff);
    dtostrf(hum,  3, 0, uBuff);
    snprintf(line1, sizeof(line1), "T:%sC H:%s%%", sBuff, uBuff);
  } else {
    snprintf(line1, sizeof(line1), "DHT Error!");
  }
  snprintf(line2, sizeof(line2), "Wait: %lus", remaining);
  lcdPrint(line1, line2);
}

// ================= Serial Print =================
void printSerial(int soilRaw, int moisture, int light, float temp, float hum,
                 bool dhtOK, const char* status) {
  Serial.println("====================");
  Serial.print("Soil Raw: ");    Serial.println(soilRaw);
  Serial.print("Moisture: ");    Serial.print(moisture);  Serial.println("%");
  Serial.print("Light: ");       Serial.println(light ? "Dark" : "Bright");
  if (dhtOK) {
    Serial.print("Temp: ");      Serial.print(temp);      Serial.println(" C");
    Serial.print("Humidity: ");  Serial.print(hum);       Serial.println(" %");
  } else {
    Serial.println("DHT: Failed after 3 attempts");
  }
  Serial.print("Pulses: ");      Serial.println(safeReadPulses());
  Serial.print("Liters: ");      Serial.println(liters, 3);
  Serial.print("Total Water: "); Serial.print(totalLiters, 2); Serial.println(" L");
  Serial.print("Relay: ");       Serial.println(relayOn ? "ON" : "OFF");
  Serial.print("Status: ");      Serial.println(status);
}

// ================= Setup =================
void setup() {
  Serial.begin(115200);

  analogReadResolution(10);

  pinMode(LDR_PIN, INPUT);

  pinMode(RELAY_PIN, OUTPUT);
  setRelay(false);

  // Flow Sensor
  pinMode(FLOW_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(FLOW_PIN), flowISR, FALLING);

  dht.begin();

  Wire.begin(21, 22);
  lcd.init();
  lcd.backlight();

  // EEPROM
  EEPROM.begin(EEPROM_SIZE);
  EEPROM.get(EEPROM_ADDR, totalLiters);
  if (isnan(totalLiters) || totalLiters < 0 || totalLiters > 9999) {
    totalLiters = 0.0;
    EEPROM.put(EEPROM_ADDR, totalLiters);
    EEPROM.commit();
  }
  savedLiters = totalLiters;

  lcdPrint("Smart Irrigation", "System Starting");
  Serial.println("=== SYSTEM START ===");
  Serial.print("Saved Total: "); Serial.print(totalLiters, 2); Serial.println(" L");

  // [WIFI]
  lcdPrint("Smart Irrigation", "Connecting WiFi");
  wifiBegin();

  delay(2000);
}

// ================= Main Loop =================
void loop() {

  long total = 0;
  for (int i = 0; i < 10; i++) {
    total += analogRead(SOIL_PIN);
    delay(5);
  }
  int soilRaw  = constrain(total / 10, 0, 1023);
  int moisture = constrain(map(soilRaw, SOIL_DRY_RAW, SOIL_WET_RAW, 0, 100), 0, 100);

  int   light = digitalRead(LDR_PIN);
  float temp  = 0, hum = 0;
  bool  dhtOK = readDHT(temp, hum);

  if (relayOn) {
    liters = safeReadPulses() * LITERS_PER_PULSE;
  }

  if (moisture < DRY_PERCENT) soilWasDry = true;
  if (moisture > WET_PERCENT) soilWasDry = false;

  bool isDaytime  = (light == 0);
  bool cooldownOK = (lastIrrigationTime == 0) ||
                    (millis() - lastIrrigationTime >= COOLDOWN_MS);
  bool inSoaking  = (!relayOn && lastIrrigationTime != 0 &&
                     (millis() - lastIrrigationTime < SOAKING_MS));

  const char* status = "Idle";
  bool forceSync = false;

  if (relayOn) {
    if (liters >= TARGET_VOLUME) {
      stopPump();
      reportIrrigation("Completed");           // [WIFI]
      forceSync = true;
      status = "STOP: Target reached";
    } else if (!isDaytime) {
      stopPump();
      reportIrrigation("Stopped (night)");     // [WIFI]
      forceSync = true;
      status = "STOP: Night";
    } else if (millis() - pumpStart >= PUMP_TIMEOUT_MS) {
      stopPump();
      reportIrrigation("Timeout");             // [WIFI]
      forceSync = true;
      status = "STOP: Timeout (no flow?)";
    } else {
      status = "Irrigating...";
    }
  } else {
    if (soilWasDry && isDaytime && cooldownOK) {
      resetPulses();
      liters    = 0.0;
      pumpStart = millis();
      setRelay(true);
      forceSync = true;                        // [WIFI]
      status = "START: Soil dry";
    } else if (inSoaking) {
      status = "Water Soaking...";
    } else if (!soilWasDry) {
      status = "Soil OK";
    } else if (!isDaytime) {
      status = "Night -> waiting";
    } else if (!cooldownOK) {
      status = "Cooldown active";
    }
  }

  syncBackend(soilRaw, moisture, light, temp, hum, dhtOK, forceSync);

  // ======= 6. Serial =======
  printSerial(soilRaw, moisture, light, temp, hum, dhtOK, status);

  if (inSoaking) {
    showSoakingScreen(temp, hum, dhtOK);
    lastMoisture = -1;
  } else {
    updateScreen(moisture, light, temp, hum, dhtOK);
  }

  delay(relayOn ? 250 : 1000);
}
