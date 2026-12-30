#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>
#include <EEPROM.h>
#include <string.h>

// WiFi and HTTP
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

// ================= WIFI SETTINGS =================
#define WIFI_SSID      "YOUR_WIFI"
#define WIFI_PASSWORD  "YOUR_PASSWORD"
#define DEVICE_SECRET "PUT_YOUR_DEVICE_SECRET_HERE"

#define BACKEND_URL "http://192.168.137.1:5000"


// ================= Pins =================
#define DHTPIN        4
#define DHTTYPE       DHT11
#define SOIL_PIN      34
#define LDR_PIN       27
#define RELAY_PIN     26
#define FLOW_PIN      25

// ================= Soil Calibration =================
const int SOIL_DRY_RAW = 1023;
const int SOIL_WET_RAW = 500;

// ================= Irrigation Thresholds =================
const int DRY_PERCENT = 30;
const int WET_PERCENT = 50;

// ================= Flow =================
const float LITERS_PER_PULSE = 1.0 / 450.0;

// ================= Timing =================
const unsigned long PUMP_TIMEOUT_MS = 60000UL;
const unsigned long COOLDOWN_MS     = 100000UL;
const unsigned long SOAKING_MS      = 15000UL;

// ================= Wet Confirmation =================
const int REQUIRED_WET_READINGS = 3;
int wetReadings = 0;

// ================= EEPROM =================
#define EEPROM_ADDR 0
#define EEPROM_SIZE 16

// ================= Objects =================
DHT dht(DHTPIN, DHTTYPE);
LiquidCrystal_I2C lcd(0x27, 16, 2);

// ================= State =================
bool relayOn = false;
bool soilWasDry = false;

unsigned long pumpStart = 0;
unsigned long lastIrrigationTime = 0;

float liters = 0.0;
float totalLiters = 0.0;
float savedLiters = 0.0;

// ================= Last Good DHT Values =================
float lastGoodTemp = 0.0;
float lastGoodHum = 0.0;
bool hasGoodDHT = false;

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

// ================= Last Values =================
int lastMoisture = -1;
int lastLight = -1;
int lastRelay = -1;

float lastTemp = -999;
float lastHum = -999;

// ================= Backend Settings =================
const unsigned long SYNC_INTERVAL_MS = 3000UL;
const unsigned long SYNC_INTERVAL_PUMPING_MS = 5000UL;
const unsigned long RETRY_AFTER_FAIL_MS = 15000UL;

unsigned long lastSync = 0;
unsigned long lastFailAt = 0;
unsigned long lastWifiRetry = 0;

bool lastPostOK = true;

// ================= WiFi Connection =================
void wifiBegin() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long t = millis();

  while (WiFi.status() != WL_CONNECTED &&
         millis() - t < 8000UL) {
    delay(250);
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("WiFi OK: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("WiFi failed -> running offline");
  }
}

// ================= HTTP POST =================
bool httpPostJson(const char* path, const char* body) {

  if (WiFi.status() != WL_CONNECTED) {
    return false;
  }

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

// ================= Report Irrigation =================
void reportIrrigation(const char* statusText) {

  if (WiFi.status() != WL_CONNECTED) {
    return;
  }

  char body[160];

  snprintf(
    body,
    sizeof(body),
    "{\"durationSec\":%lu,\"liters\":%.3f,\"trigger\":\"Auto\",\"status\":\"%s\"}",
    (millis() - pumpStart) / 1000UL,
    liters,
    statusText
  );

  httpPostJson("/api/irrigation", body);
}

// ================= Sync Backend =================
void syncBackend(
  int soilRaw,
  int moisture,
  int light,
  float temp,
  float hum,
  bool dhtOK,
  bool force
) {

  unsigned long now = millis();

  if (WiFi.status() != WL_CONNECTED) {

    if (now - lastWifiRetry > 30000UL) {
      lastWifiRetry = now;
      WiFi.reconnect();
    }

    return;
  }

  if (!force) {

    unsigned long interval =
      relayOn ? SYNC_INTERVAL_PUMPING_MS : SYNC_INTERVAL_MS;

    if (now - lastSync < interval) {
      return;
    }

    if (!lastPostOK && relayOn) {
      return;
    }

    if (!lastPostOK &&
        now - lastFailAt < RETRY_AFTER_FAIL_MS) {
      return;
    }
  }

  lastSync = now;

  // Flow Sensor is used only for water measurement
  float liveTotal =
    totalLiters + (relayOn ? liters : 0.0f);

  char body[256];

  snprintf(
    body,
    sizeof(body),
    "{\"soilRaw\":%d,\"moisture\":%d,\"temperature\":%.1f,\"humidity\":%.1f,"
    "\"light\":\"%s\",\"dhtOK\":%s,\"totalLiters\":%.3f,\"pumpState\":%s}",

    soilRaw,
    moisture,

    hasGoodDHT ? temp : 0.0f,
    hasGoodDHT ? hum : 0.0f,

    light ? "Dark" : "Bright",

    dhtOK ? "true" : "false",

    liveTotal,

    relayOn ? "true" : "false"
  );

  lastPostOK = httpPostJson("/api/sensors", body);

  if (!lastPostOK) {
    lastFailAt = millis();
  }
}

// ================= LCD Buffers =================
char line1[17];
char line2[17];

// ================= LCD Helper =================
void lcdPrint(const char* l1, const char* l2) {

  lcd.setCursor(0, 0);
  lcd.print(l1);

  for (int i = strlen(l1); i < 16; i++) {
    lcd.print(" ");
  }

  lcd.setCursor(0, 1);
  lcd.print(l2);

  for (int i = strlen(l2); i < 16; i++) {
    lcd.print(" ");
  }
}

// ================= DHT Read with Retry =================
bool readDHT(float &temp, float &hum) {

  for (int attempt = 0; attempt < 3; attempt++) {

    temp = dht.readTemperature();
    hum = dht.readHumidity();

    if (!isnan(temp) && !isnan(hum)) {
      return true;
    }

    delay(500);
  }

  return false;
}

// ================= Relay Control =================
// Active LOW: LOW = ON, HIGH = OFF
void setRelay(bool on) {

  relayOn = on;

  digitalWrite(RELAY_PIN, on ? LOW : HIGH);
}

// ================= Save EEPROM =================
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

  // Save the measured water amount
  totalLiters += liters;

  saveIfChanged();

  lastIrrigationTime = millis();

  soilWasDry = false;

  wetReadings = 0;

  // Force LCD refresh
  lastMoisture = -1;
  lastTemp = -999;
  lastHum = -999;
  lastRelay = -1;
}

// ================= Update Sensor Screen =================
void updateScreen(
  int moisture,
  int light,
  float temp,
  float hum,
  bool dhtOK
) {

  bool changed =
    (moisture != lastMoisture) ||
    (light != lastLight) ||
    ((int)relayOn != lastRelay) ||
    (dhtOK && (
      abs(temp - lastTemp) >= 1.0 ||
      abs(hum - lastHum) >= 1.0
    ));

  if (!changed) {
    return;
  }

  // First line: soil moisture and pump status
  if (relayOn) {

    snprintf(
      line1,
      sizeof(line1),
      "PUMP S:%d%%",
      moisture
    );

  } else {

    snprintf(
      line1,
      sizeof(line1),
      "S:%d%% %s",
      moisture,
      light ? "Dark" : "Lite"
    );
  }

  // Second line: last valid temperature and humidity
  if (hasGoodDHT) {

    char tBuff[6];
    char hBuff[6];

    dtostrf(lastGoodTemp, 3, 0, tBuff);
    dtostrf(lastGoodHum, 3, 0, hBuff);

    snprintf(
      line2,
      sizeof(line2),
      "T:%sC H:%s%%%s",
      tBuff,
      hBuff,
      dhtOK ? "" : "*"
    );

  } else {

    snprintf(
      line2,
      sizeof(line2),
      "DHT Not Ready"
    );
  }

  lcdPrint(line1, line2);

  lastMoisture = moisture;
  lastLight = light;
  lastRelay = (int)relayOn;

  if (dhtOK) {
    lastTemp = temp;
    lastHum = hum;
  }
}

// ================= Serial Print =================
void printSerial(
  int soilRaw,
  int moisture,
  int light,
  float temp,
  float hum,
  bool dhtOK,
  const char* status
) {

  Serial.println("====================");

  Serial.print("Soil Raw: ");
  Serial.println(soilRaw);

  Serial.print("Moisture: ");
  Serial.print(moisture);
  Serial.println("%");

  Serial.print("Light: ");
  Serial.println(light ? "Dark" : "Bright");

  if (dhtOK) {

    Serial.print("Temp: ");
    Serial.print(temp);
    Serial.println(" C");

    Serial.print("Humidity: ");
    Serial.print(hum);
    Serial.println(" %");

  } else {

    Serial.println("DHT: Failed - using last valid reading");
  }

  Serial.print("Pulses: ");
  Serial.println(safeReadPulses());

  Serial.print("Liters: ");
  Serial.println(liters, 3);

  Serial.print("Total Water: ");
  Serial.print(totalLiters, 2);
  Serial.println(" L");

  Serial.print("Relay: ");
  Serial.println(relayOn ? "ON" : "OFF");

  Serial.print("Status: ");
  Serial.println(status);
}

// ================= Setup =================
void setup() {

  Serial.begin(115200);

  analogReadResolution(10);

  pinMode(LDR_PIN, INPUT);

  // Relay starts OFF
  pinMode(RELAY_PIN, OUTPUT);
  setRelay(false);

  // Flow Sensor
  pinMode(FLOW_PIN, INPUT_PULLUP);

  attachInterrupt(
    digitalPinToInterrupt(FLOW_PIN),
    flowISR,
    FALLING
  );

  dht.begin();

  Wire.begin(21, 22);

  lcd.init();
  lcd.backlight();

  // EEPROM
  EEPROM.begin(EEPROM_SIZE);

  EEPROM.get(EEPROM_ADDR, totalLiters);

  if (
    isnan(totalLiters) ||
    totalLiters < 0 ||
    totalLiters > 9999
  ) {

    totalLiters = 0.0;

    EEPROM.put(EEPROM_ADDR, totalLiters);
    EEPROM.commit();
  }

  savedLiters = totalLiters;

  lcdPrint(
    "Smart Irrigation",
    "System Starting"
  );

  Serial.println("=== SYSTEM START ===");

  Serial.print("Saved Total: ");
  Serial.print(totalLiters, 2);
  Serial.println(" L");

  // WiFi
  lcdPrint(
    "Smart Irrigation",
    "Connecting WiFi"
  );

  wifiBegin();

  delay(2000);
}

// ================= Main Loop =================
void loop() {

  // ===== 1. Read Soil Sensor =====
  long total = 0;

  for (int i = 0; i < 10; i++) {

    total += analogRead(SOIL_PIN);

    delay(5);
  }

  int soilRaw = constrain(
    total / 10,
    0,
    1023
  );

  int moisture = constrain(
    map(
      soilRaw,
      SOIL_DRY_RAW,
      SOIL_WET_RAW,
      0,
      100
    ),
    0,
    100
  );

  // ===== 2. Read Light Sensor =====
  int light = digitalRead(LDR_PIN);

  // ===== 3. Read DHT and Keep Last Valid Values =====
  float temp = 0;
  float hum = 0;

  bool dhtOK = readDHT(temp, hum);

  if (dhtOK) {

    lastGoodTemp = temp;
    lastGoodHum = hum;

    hasGoodDHT = true;

  } else if (hasGoodDHT) {

    // Keep the last successful DHT reading
    temp = lastGoodTemp;
    hum = lastGoodHum;
  }

  // ===== 4. Calculate Water Amount =====
  if (relayOn) {

    liters =
      safeReadPulses() * LITERS_PER_PULSE;
  }

  // ===== 5. Soil Dry Detection =====
  if (moisture < DRY_PERCENT) {

    soilWasDry = true;
  }

  if (moisture > WET_PERCENT) {

    soilWasDry = false;
  }

  // ===== 6. Daytime and Cooldown =====
  bool isDaytime = (light == 0);

  bool cooldownOK =
    (lastIrrigationTime == 0) ||
    (millis() - lastIrrigationTime >= COOLDOWN_MS);

  bool inSoaking =
    (!relayOn &&
     lastIrrigationTime != 0 &&
     (millis() - lastIrrigationTime < SOAKING_MS));

  // ===== 7. Confirm Soil is Wet =====
  if (relayOn) {

    if (moisture >= WET_PERCENT) {

      wetReadings++;

    } else {

      wetReadings = 0;
    }

  } else {

    wetReadings = 0;
  }

  // ===== 8. Irrigation Decision =====
  const char* status = "Idle";

  bool forceSync = false;

  if (relayOn) {

    // Stop when soil reaches the required moisture
    if (wetReadings >= REQUIRED_WET_READINGS) {

      stopPump();

      reportIrrigation("Completed");

      forceSync = true;

      status = "STOP: Soil is wet";

    }

    // Safety: Stop irrigation at night
    else if (!isDaytime) {

      stopPump();

      reportIrrigation("Stopped (night)");

      forceSync = true;

      status = "STOP: Night";
    }

    // Safety: Pump timeout
    else if (millis() - pumpStart >= PUMP_TIMEOUT_MS) {

      stopPump();

      reportIrrigation("Timeout");

      forceSync = true;

      status = "STOP: Timeout";
    }

    else {

      status = "Irrigating...";
    }

  } else {

    // Start irrigation when soil is dry
    if (soilWasDry && isDaytime && cooldownOK) {

      resetPulses();

      liters = 0.0;

      wetReadings = 0;

      pumpStart = millis();

      setRelay(true);

      forceSync = true;

      status = "START: Soil dry";

    }

    else if (inSoaking) {

      status = "Water Soaking...";
    }

    else if (!soilWasDry) {

      status = "Soil OK";
    }

    else if (!isDaytime) {

      status = "Night -> waiting";
    }

    else if (!cooldownOK) {

      status = "Cooldown active";
    }
  }

  // ===== 9. Send Data to Backend =====
  syncBackend(
    soilRaw,
    moisture,
    light,
    temp,
    hum,
    dhtOK,
    forceSync
  );

  // ===== 10. Serial Monitor =====
  printSerial(
    soilRaw,
    moisture,
    light,
    temp,
    hum,
    dhtOK,
    status
  );

  // ===== 11. LCD Screen =====
  // Keep sensor readings visible during irrigation and soaking
  updateScreen(
    moisture,
    light,
    temp,
    hum,
    dhtOK
  );

  // Faster readings while pump is running
  delay(relayOn ? 250 : 1000);
}