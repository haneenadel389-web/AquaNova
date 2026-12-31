#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>
#include <EEPROM.h>
#include <string.h>
#include <math.h>

// [BACKEND] مكتبات الإرسال للـ backend (مدمجة في ESP32 core، مفيش تنزيل)
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

// ================= [BACKEND] Settings =================
#define WIFI_SSID      "YOUR_WIFI"
#define WIFI_PASSWORD  "YOUR_PASSWORD"

// عنوان الـ backend. على نفس الشبكة: http://IP-جهازك:5000
// (IP من ipconfig على ويندوز). لو منشور أونلاين: https://اسم-موقعك
#define BACKEND_URL    "http://192.168.1.10:5000"

// نفس قيمة DEVICE_SECRET في backend/.env
#define DEVICE_SECRET  "PUT_YOUR_DEVICE_SECRET_HERE"

const unsigned long SYNC_INTERVAL_MS = 3000UL;   // كل قد إيه نبعت القراءات

// ================= Pins =================
#define DHTPIN        18
#define DHTTYPE       DHT11
#define SOIL_PIN      34
#define LDR_PIN       25
#define RELAY_PIN     26
#define FLOW_PIN      27

// ================= LCD I2C Pins =================
#define SDA_PIN       21
#define SCL_PIN       22

// ================= Constants =================
const float LITERS_PER_PULSE = 0.25 / 25000.0;
const float TARGET_VOLUME = 0.25;

const int DRY_THRESHOLD = 2800;
const int WET_THRESHOLD = 2000;

const unsigned long PUMP_TIMEOUT_MS = 60000UL;
const unsigned long COOLDOWN_MS = 300000UL;
const unsigned long SOAKING_MS = 15000UL;
const unsigned long READ_INTERVAL = 500UL;

// ================= EEPROM =================
#define EEPROM_ADDR 0
#define EEPROM_SIZE sizeof(float)

// ================= Objects =================
DHT dht(DHTPIN, DHTTYPE);
LiquidCrystal_I2C lcd(0x27, 16, 2);

// ================= State =================
volatile unsigned long pulseCount = 0;

bool soilWasDry = false;

unsigned long lastIrrigationTime = 0;

float totalLiters = 0.0;
float savedLiters = 0.0;

// ================= Last Values =================
int lastMoisture = -1;
int lastLight = -1;

float lastTemp = -999;
float lastHum = -999;

// ================= [BACKEND] State =================
unsigned long lastSync = 0;
bool pumpRunning = false;      // حالة الريليه الفعلية

// آخر قراءات للإرسال
int curMoisture = 0;
int curSoilRaw = 0;
bool curDaytime = true;
bool curDhtOK = false;
float curTemp = 0;
float curHum = 0;

// ================= LCD Buffers =================
char line1[17];
char line2[17];

// ================= Relay Control =================
// Active HIGH Relay
void pumpON() {
  digitalWrite(RELAY_PIN, HIGH);
  pumpRunning = true;
}

void pumpOFF() {
  digitalWrite(RELAY_PIN, LOW);
  pumpRunning = false;
}

// ================= Interrupt =================
void IRAM_ATTR flowISR() {
  pulseCount++;
}

// ================= Safe Pulse Read =================
unsigned long safeReadPulses() {

  noInterrupts();

  unsigned long val = pulseCount;

  interrupts();

  return val;
}

// ================= LCD Helper =================
void lcdPrint(const char* l1, const char* l2) {

  lcd.setCursor(0, 0);
  lcd.print(l1);

  for (int i = strlen(l1); i < 16; i++)
    lcd.print(" ");

  lcd.setCursor(0, 1);
  lcd.print(l2);

  for (int i = strlen(l2); i < 16; i++)
    lcd.print(" ");
}

// ================= DHT Read with Retry =================
bool readDHT(float &temp, float &hum) {

  for (int attempt = 0; attempt < 3; attempt++) {

    temp = dht.readTemperature();
    hum = dht.readHumidity();

    if (!isnan(temp) && !isnan(hum))
      return true;

    delay(500);
  }

  return false;
}

// ================= Update Sensor Screen =================
void updateSensorScreen(int moisture, int light,
                        float temp, float hum, bool dhtOK) {

  bool changed =
    (moisture != lastMoisture) ||
    (light != lastLight) ||
    (dhtOK && (fabsf(temp - lastTemp) >= 1.0 ||
               fabsf(hum - lastHum) >= 1.0));

  if (!changed) return;

  snprintf(line1, sizeof(line1), "S:%d%% %s",
           moisture, light ? "Dark" : "Lite");

  if (!dhtOK) {

    snprintf(line2, sizeof(line2), "DHT Error!");

  } else {

    char tBuff[5], hBuff[5];

    dtostrf(temp, 3, 0, tBuff);
    dtostrf(hum, 3, 0, hBuff);

    snprintf(line2, sizeof(line2),
             "T:%sC H:%s%%", tBuff, hBuff);
  }

  lcdPrint(line1, line2);

  lastMoisture = moisture;
  lastLight = light;

  if (dhtOK) {
    lastTemp = temp;
    lastHum = hum;
  }
}

// ================= Serial Print =================
void printSerial(int soilRaw, int moisture, int light,
                 float temp, float hum, bool dhtOK) {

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

    Serial.println("DHT: Failed after 3 attempts");
  }

  Serial.print("Total Water: ");
  Serial.print(totalLiters, 2);
  Serial.println(" L");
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

// ================= [BACKEND] WiFi =================
// بيحاول يتصل لحد 8 ثواني بس — لو فشل السيستم يكمل أوفلاين عادي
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

// ================= [BACKEND] HTTP POST =================
bool httpPostJson(const char* path, const char* body) {

  if (WiFi.status() != WL_CONNECTED) return false;

  String url = String(BACKEND_URL) + path;
  int code = -1;

  if (url.startsWith("https://")) {

    WiFiClientSecure client;
    client.setInsecure();   // للتجربة فقط، من غير فحص الشهادة

    HTTPClient http;
    http.setTimeout(4000);
    http.begin(client, url);
    http.addHeader("Content-Type", "application/json");
    http.addHeader("x-device-secret", DEVICE_SECRET);

    code = http.POST(String(body));
    http.end();

  } else {

    WiFiClient client;

    HTTPClient http;
    http.setTimeout(4000);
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

// ================= [BACKEND] Irrigation Log =================
void logIrrigation(const char* trigger, unsigned long durationMs,
                   float liters, const char* status) {

  char body[160];

  snprintf(body, sizeof(body),
           "{\"durationSec\":%lu,\"liters\":%.3f,\"trigger\":\"%s\",\"status\":\"%s\"}",
           durationMs / 1000UL, liters, trigger, status);

  httpPostJson("/api/irrigation", body);
}

// ================= [BACKEND] Sync =================
// بتتنادى من اللوب ومن جوه الـ while loops الطويلة، وفيها throttle داخلي
void syncBackend(bool force = false) {

  if (!force && millis() - lastSync < SYNC_INTERVAL_MS) return;
  lastSync = millis();

  if (WiFi.status() != WL_CONNECTED) {

    static unsigned long lastRetry = 0;

    if (millis() - lastRetry > 30000UL) {
      lastRetry = millis();
      WiFi.reconnect();
    }

    return;
  }

  char body[256];

  // light: "Bright" نهار / "Dark" ليل  (مطلوبين بالظبط للـ backend)
  snprintf(body, sizeof(body),
           "{\"soilRaw\":%d,\"moisture\":%d,\"temperature\":%.1f,\"humidity\":%.1f,"
           "\"light\":\"%s\",\"dhtOK\":%s,\"totalLiters\":%.3f,\"pumpState\":%s}",
           curSoilRaw, curMoisture,
           curDhtOK ? curTemp : 0.0f,
           curDhtOK ? curHum : 0.0f,
           curDaytime ? "Bright" : "Dark",
           curDhtOK ? "true" : "false",
           totalLiters,
           pumpRunning ? "true" : "false");

  httpPostJson("/api/sensors", body);
}

// ================= Setup =================
void setup() {

  Serial.begin(9600);

  // ADC Resolution
  analogReadResolution(12);

  // Pins
  pinMode(SOIL_PIN, INPUT);
  pinMode(LDR_PIN, INPUT);
  pinMode(FLOW_PIN, INPUT_PULLUP);
  pinMode(RELAY_PIN, OUTPUT);

  // Pump OFF (Active HIGH)
  pumpOFF();

  // Flow Interrupt
  attachInterrupt(
    digitalPinToInterrupt(FLOW_PIN),
    flowISR,
    FALLING
  );

  // DHT
  dht.begin();

  // LCD I2C
  Wire.begin(SDA_PIN, SCL_PIN);

  lcd.init();
  lcd.backlight();

  // EEPROM Initialization
  EEPROM.begin(EEPROM_SIZE);

  EEPROM.get(EEPROM_ADDR, totalLiters);

  if (isnan(totalLiters) ||
      totalLiters < 0 ||
      totalLiters > 9999) {

    totalLiters = 0.0;

    EEPROM.put(EEPROM_ADDR, totalLiters);

    EEPROM.commit();
  }

  savedLiters = totalLiters;

  // Starting Screen
  lcdPrint("Smart Irrigation", "System Starting");

  Serial.println("=== SYSTEM START ===");

  Serial.print("Saved Total: ");
  Serial.print(totalLiters, 2);
  Serial.println(" L");

  // [BACKEND]
  lcdPrint("Smart Irrigation", "Connecting WiFi");
  wifiBegin();

  delay(2000);
}

// ================= Main Loop =================
void loop() {

  // ======= 1. Sensor Reading =======

  long total = 0;

  for (int i = 0; i < 10; i++) {

    total += analogRead(SOIL_PIN);

    delay(5);
  }

  int soilRaw = constrain(total / 10, 0, 4095);

  int moisture = constrain(
    map(soilRaw, 4095, 0, 0, 100),
    0, 100
  );

  int light = digitalRead(LDR_PIN);

  float temp = 0;
  float hum = 0;

  bool dhtOK = readDHT(temp, hum);

  // ======= 2. Serial =======

  printSerial(soilRaw, moisture, light,
              temp, hum, dhtOK);

  // ======= 3. Update Screen =======

  updateSensorScreen(moisture, light,
                     temp, hum, dhtOK);

  // ======= 4. Hysteresis =======

  if (soilRaw > DRY_THRESHOLD)
    soilWasDry = true;

  if (soilRaw < WET_THRESHOLD)
    soilWasDry = false;

  // ======= 5. Cooldown =======

  bool cooldownOK =
    (lastIrrigationTime == 0) ||
    (millis() - lastIrrigationTime >= COOLDOWN_MS);

  // ======= 6. LDR =======

  bool isDaytime = (light == 0);

  // ======= [BACKEND] Snapshot + Sync =======

  curMoisture = moisture;
  curSoilRaw = soilRaw;
  curDaytime = isDaytime;
  curDhtOK = dhtOK;
  curTemp = temp;
  curHum = hum;

  syncBackend();

  // ======= 7. Irrigation Condition =======

  if (soilWasDry && isDaytime && cooldownOK) {

    // ======= Pre Irrigation =======

    float prTemp = 0;
    float prHum = 0;

    bool prOK = readDHT(prTemp, prHum);

    snprintf(line1, sizeof(line1), "Soil DRY!");

    if (prOK) {

      char tBuff[5], hBuff[5];

      dtostrf(prTemp, 3, 0, tBuff);
      dtostrf(prHum, 3, 0, hBuff);

      snprintf(line2, sizeof(line2),
               "T:%sC H:%s%%", tBuff, hBuff);

    } else {

      snprintf(line2, sizeof(line2), "DHT Error!");
    }

    lcdPrint(line1, line2);

    Serial.println("Soil DRY -> Need Water!");

    delay(2000);

    // ======= Pump ON =======

    Serial.println("Pump ON -> Irrigating");

    noInterrupts();
    pulseCount = 0;
    interrupts();

    pumpON();

    syncBackend(true);   // [BACKEND] الفرونت يعرف إن الطلمبة اشتغلت

    unsigned long pumpStart = millis();

    bool timedOut = false;

    float liters = 0.0;

    while (liters < TARGET_VOLUME) {

      // Pump Timeout
      if (millis() - pumpStart >= PUMP_TIMEOUT_MS) {

        timedOut = true;

        break;
      }

      unsigned long pulses = safeReadPulses();

      liters = pulses * LITERS_PER_PULSE;

      Serial.print("Pulses: ");
      Serial.print(pulses);

      Serial.print(" | Liters: ");
      Serial.println(liters, 3);

      char lBuff[5], tgBuff[5];

      dtostrf(liters, 4, 2, lBuff);
      dtostrf(TARGET_VOLUME, 4, 2, tgBuff);

      snprintf(line1, sizeof(line1), "Pump ON");

      snprintf(line2, sizeof(line2),
               "W:%s/%sL", lBuff, tgBuff);

      lcdPrint(line1, line2);

      syncBackend();   // [BACKEND] نفضل نبعت وإحنا بنروي

      delay(200);
    }

    // ======= Pump OFF =======

    pumpOFF();

    soilWasDry = false;

    totalLiters += liters;

    saveIfChanged();

    lastIrrigationTime = millis();

    lastMoisture = -1;
    lastTemp = -999;
    lastHum = -999;

    // [BACKEND] سجل الريّة + حدّث الحالة
    logIrrigation("Auto", millis() - pumpStart, liters,
                  timedOut ? "Timeout" : "Completed");
    syncBackend(true);

    // ======= Post Irrigation =======

    float poTemp = 0;
    float poHum = 0;

    bool poOK = readDHT(poTemp, poHum);

    char tBuff[5], hBuff[5];

    if (poOK) {

      dtostrf(poTemp, 3, 0, tBuff);
      dtostrf(poHum, 3, 0, hBuff);
    }

    if (timedOut) {

      Serial.println("TIMEOUT -> Pump OFF");

      snprintf(line1, sizeof(line1), "TIMEOUT!");

    } else {

      Serial.println("TARGET REACHED -> Pump OFF");

      snprintf(line1, sizeof(line1), "Target Done!");
    }

    if (poOK) {

      snprintf(line2, sizeof(line2),
               "T:%sC H:%s%%", tBuff, hBuff);

    } else {

      snprintf(line2, sizeof(line2), "DHT Error!");
    }

    lcdPrint(line1, line2);

    Serial.print("Total Water: ");
    Serial.print(totalLiters, 2);
    Serial.println(" L");

    delay(3000);

    // ======= Soaking =======

    unsigned long soakStart = millis();

    bool showSoak = true;

    unsigned long lastSwitch = millis();

    while (millis() - soakStart < SOAKING_MS) {

      unsigned long remaining =
        (SOAKING_MS - (millis() - soakStart)) / 1000;

      if (showSoak) {

        snprintf(line1, sizeof(line1),
                 "Water Soaking...");

      } else {

        float sTemp = 0;
        float sHum = 0;

        bool sOK = readDHT(sTemp, sHum);

        if (sOK) {

          char sBuff[5], uBuff[5];

          dtostrf(sTemp, 3, 0, sBuff);
          dtostrf(sHum, 3, 0, uBuff);

          snprintf(line1, sizeof(line1),
                   "T:%sC H:%s%%", sBuff, uBuff);

        } else {

          snprintf(line1, sizeof(line1),
                   "DHT Error!");
        }
      }

      snprintf(line2, sizeof(line2),
               "Wait: %lus", remaining);

      lcdPrint(line1, line2);

      syncBackend();   // [BACKEND] عشان الداشبورد ميبقاش Offline أثناء الـ Soaking

      if (millis() - lastSwitch >= 3000) {

        showSoak = !showSoak;

        lastSwitch = millis();
      }

      delay(500);
    }

  } else {

    // ======= Pump OFF =======

    pumpOFF();

    char tBuff[5], hBuff[5];

    if (dhtOK) {

      dtostrf(temp, 3, 0, tBuff);
      dtostrf(hum, 3, 0, hBuff);
    }

    // ======= Night Mode =======

    if (!isDaytime) {

      Serial.println("Night Mode -> Pump OFF");

      snprintf(line1, sizeof(line1),
               "Night S:%d%%", moisture);

      if (dhtOK) {

        snprintf(line2, sizeof(line2),
                 "T:%sC H:%s%%", tBuff, hBuff);

      } else {

        snprintf(line2, sizeof(line2),
                 "DHT Error!");
      }

      lcdPrint(line1, line2);

    }

    // ======= Cooldown Mode =======

    else if (!cooldownOK) {

      Serial.println("Cooldown Active -> Pump OFF");

      snprintf(line1, sizeof(line1),
               "Cooldown S:%d%%", moisture);

      if (dhtOK) {

        snprintf(line2, sizeof(line2),
                 "T:%sC H:%s%%", tBuff, hBuff);

      } else {

        snprintf(line2, sizeof(line2),
                 "DHT Error!");
      }

      lcdPrint(line1, line2);

    }

    // ======= Soil Wet =======

    else {

      Serial.println("Soil Wet -> Pump OFF");

      snprintf(line1, sizeof(line1),
               "Fine! S:%d%%", moisture);

      if (dhtOK) {

        snprintf(line2, sizeof(line2),
                 "T:%sC H:%s%%", tBuff, hBuff);

      } else {

        snprintf(line2, sizeof(line2),
                 "DHT Error!");
      }

      lcdPrint(line1, line2);
    }

    delay(3000);
  }

  delay(READ_INTERVAL);
}
