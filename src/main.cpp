#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <TinyGPSPlus.h>
#include "config.h"

// ---------- ข้อมูล GPS ที่ใช้ร่วมกันทั้งโหมดจริงและ mock ----------
struct GpsData {
  bool valid = false;
  double lat = 0, lon = 0, alt = 0, speedKmph = 0;
  int sats = 0;
  int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
};

// ---------- Objects ----------
TinyGPSPlus gps;
HardwareSerial gpsSerial(2);
Adafruit_SSD1306 oled(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);
hw_timer_t *logTimer = nullptr;
GpsData cur;

// ---------- Flags ที่ตั้งจาก ISR ----------
volatile bool logTickFlag = false;
volatile bool btnEdgeFlag = false;
volatile bool btnLevel = HIGH;
volatile uint32_t btnEdgeMs = 0;
volatile uint32_t lastEdgeMs = 0;

// ---------- State ----------
bool oledOk = false;
bool sdOk = false;
bool logging = false;
char logFileName[32];
double totalDistM = 0, maxSpeedKmph = 0;
double prevLat = 0, prevLon = 0;
bool hasPrev = false;
uint32_t logCount = 0;
uint32_t pressStartMs = 0;
char msg[22] = "";
uint32_t msgUntilMs = 0;

void IRAM_ATTR onLogTimer() { logTickFlag = true; }

void IRAM_ATTR onButton() {
  uint32_t now = millis();
  if (now - lastEdgeMs < DEBOUNCE_MS) return;  // debounce
  lastEdgeMs = now;
  btnLevel = digitalRead(BTN_PIN);
  btnEdgeMs = now;
  btnEdgeFlag = true;
}

// ---------- ข้อความสั้นๆ บนจอ ----------
void setMsg(const char *s) {
  snprintf(msg, sizeof(msg), "%s", s);
  msgUntilMs = millis() + 2000;
}

// ---------- อ่าน GPS ----------
void readGps() {
#if USE_MOCK_GPS
  uint32_t t = millis();
  double ang = (t / 1000.0) * 0.03;          // เดินวนช้าๆ
  cur.valid = true;
  cur.lat = MOCK_LAT + 0.0005 * sin(ang);
  cur.lon = MOCK_LON + 0.0005 * cos(ang);
  cur.alt = 5.0;
  cur.speedKmph = 6.0 + sin(ang * 3);
  cur.sats = 8;
  uint32_t s = t / 1000;                     // เวลาจำลอง เริ่ม 2026-12-07 13:00:00
  cur.year = 2026; cur.month = 12; cur.day = 7;
  cur.hour = 13 + (s / 3600) % 11;
  cur.minute = (s / 60) % 60;
  cur.second = s % 60;
#else
  while (gpsSerial.available()) gps.encode(gpsSerial.read());
  cur.valid = gps.location.isValid() && gps.location.age() < 3000;
  cur.sats = gps.satellites.isValid() ? (int)gps.satellites.value() : 0;
  if (cur.valid) {
    cur.lat = gps.location.lat();
    cur.lon = gps.location.lng();
    cur.alt = gps.altitude.meters();
    cur.speedKmph = gps.speed.kmph();
  }
  if (gps.date.isValid() && gps.time.isValid()) {
    cur.year = gps.date.year(); cur.month = gps.date.month(); cur.day = gps.date.day();
    cur.hour = gps.time.hour(); cur.minute = gps.time.minute(); cur.second = gps.time.second();
  }
#endif
}

// ---------- SD ----------
void makeLogFileName() {
  if (cur.year > 2000) {
    snprintf(logFileName, sizeof(logFileName), "/%02d%02d%02d_%02d%02d.csv",
             cur.year % 100, cur.month, cur.day, cur.hour, cur.minute);
  } else {
    snprintf(logFileName, sizeof(logFileName), "/log_%lu.csv", (unsigned long)(millis() / 1000));
  }
}

void writeRecord(const char *type) {
  File f = SD.open(logFileName, FILE_APPEND);
  if (!f) { sdOk = false; return; }
  char line[128];
  snprintf(line, sizeof(line), "%s,%04d-%02d-%02d %02d:%02d:%02d,%.6f,%.6f,%.1f,%.1f,%d",
           type, cur.year, cur.month, cur.day, cur.hour, cur.minute, cur.second,
           cur.lat, cur.lon, cur.alt, cur.speedKmph, cur.sats);
  f.println(line);
  f.close();
  logCount = logCount + 1;
  Serial.println(line);
}

void startLogging() {
  if (!sdOk) sdOk = SD.begin(SD_CS_PIN);      
  if (!sdOk) { setMsg("SD ERROR"); return; }
  makeLogFileName();
  File f = SD.open(logFileName, FILE_WRITE);
  if (!f) { sdOk = false; setMsg("FILE ERROR"); return; }
  f.println("type,datetime,lat,lon,alt_m,speed_kmph,sats");
  f.close();
  totalDistM = 0; maxSpeedKmph = 0; hasPrev = false; logCount = 0;
  logging = true;
  setMsg("REC START");
  Serial.printf("Logging to %s\n", logFileName);
}

void stopLogging() {
  logging = false;
  setMsg("REC STOP");
}

// ---------- OLED ----------
void updateDisplay() {
  if (!oledOk) return;
  char l[24];
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);

  snprintf(l, sizeof(l), "%s SAT:%d %s", logging ? "REC" : "IDLE", cur.sats,
           cur.valid ? (USE_MOCK_GPS ? "MOCK" : "FIX") : "---");
  oled.setCursor(0, 0);  oled.print(l);

  snprintf(l, sizeof(l), "%.5f,%.5f", cur.lat, cur.lon);
  oled.setCursor(0, 8);  oled.print(l);

  snprintf(l, sizeof(l), "V:%.1f Max:%.1f", cur.speedKmph, maxSpeedKmph);
  oled.setCursor(0, 16); oled.print(l);

  oled.setCursor(0, 24);
  if (millis() < msgUntilMs) {
    oled.print(msg);
  } else if (!sdOk) {
    oled.print("SD: not ready");
  } else {
    snprintf(l, sizeof(l), "D:%.2fkm P:%lu", totalDistM / 1000.0, (unsigned long)logCount);
    oled.print(l);
  }
  oled.display();
}

// ---------- จัดการปุ่ม ----------
void handleButton() {
  if (!btnEdgeFlag) return;
  noInterrupts();
  bool level = btnLevel;
  uint32_t ms = btnEdgeMs;
  btnEdgeFlag = false;
  interrupts();

  if (level == LOW) {                 // กดลง
    pressStartMs = ms;
  } else {                            // ปล่อย
    uint32_t dur = ms - pressStartMs;
    if (dur >= LONG_PRESS_MS) {
      if (logging) stopLogging(); else startLogging();
    } else {
      if (logging && cur.valid) { writeRecord("WPT"); setMsg("WAYPOINT SAVED"); }
      else setMsg("HOLD 1s TO REC");
    }
  }
}

// ---------- Setup ----------
void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  pinMode(BTN_PIN, INPUT_PULLUP);

  Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN);
  oledOk = oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR);
  if (oledOk) { oled.clearDisplay(); oled.display(); }
  else Serial.println("OLED not found");

#if !USE_MOCK_GPS
  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
#endif

  SPI.begin(SD_SCK_PIN, SD_MISO_PIN, SD_MOSI_PIN, SD_CS_PIN);
  sdOk = SD.begin(SD_CS_PIN);
  Serial.println(sdOk ? "SD ready" : "SD not ready");

  // Interrupt จากปุ่ม (ทั้งกดลงและปล่อย)
  attachInterrupt(digitalPinToInterrupt(BTN_PIN), onButton, CHANGE);

  // Timer interrupt (Arduino-ESP32 core 3.x)
  logTimer = timerBegin(1000000);                    // 1 MHz
  timerAttachInterrupt(logTimer, &onLogTimer);
  timerAlarm(logTimer, LOG_INTERVAL_US, true, 0);    // ทุก 5 วินาที วนซ้ำ
}

// ---------- Loop ----------
void loop() {
  readGps();
  handleButton();

  // timer tick: บันทึกจุด + คำนวณสถิติ
  if (logTickFlag) {
    logTickFlag = false;
    if (logging && sdOk && cur.valid) {
      if (hasPrev) totalDistM += TinyGPSPlus::distanceBetween(prevLat, prevLon, cur.lat, cur.lon);
      prevLat = cur.lat; prevLon = cur.lon; hasPrev = true;
      if (cur.speedKmph > maxSpeedKmph) maxSpeedKmph = cur.speedKmph;
      writeRecord("TRK");
    }
  }

  // LED
  digitalWrite(LED_PIN, cur.valid ? HIGH : ((millis() / 500) % 2));

  static uint32_t lastDisp = 0;
  if (millis() - lastDisp > 500) {
    lastDisp = millis();
    updateDisplay();
  }
}