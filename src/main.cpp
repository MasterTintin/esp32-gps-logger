#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <TinyGPSPlus.h>
#include "config.h"

// ---------- Objects ----------
TinyGPSPlus gps;
HardwareSerial gpsSerial(2);
Adafruit_SSD1306 oled(128, 64, &Wire, -1);
hw_timer_t *logTimer = nullptr;

// ---------- Flags ตั้งจาก ISR ----------
volatile bool logTickFlag = false;
volatile bool toggleLogFlag = false;
volatile bool waypointFlag = false;
volatile uint32_t ppsCount = 0;
volatile uint32_t lastBtnLogMs = 0;
volatile uint32_t lastBtnWptMs = 0;

// ---------- State ----------
bool logging = false;
bool sdOk = false;
char logFileName[24];
double totalDistM = 0, maxSpeedKmph = 0;
double prevLat = 0, prevLon = 0;
bool hasPrev = false;
uint32_t logCount = 0;

// ---------- ISRs (สั้นๆ แค่ตั้ง flag) ----------
void IRAM_ATTR onLogTimer() { logTickFlag = true; }

void IRAM_ATTR onPps() { ppsCount = ppsCount + 1; }

void IRAM_ATTR onBtnLog() {
  uint32_t now = millis();
  if (now - lastBtnLogMs > DEBOUNCE_MS) {
    lastBtnLogMs = now;
    toggleLogFlag = true;
  }
}

void IRAM_ATTR onBtnWpt() {
  uint32_t now = millis();
  if (now - lastBtnWptMs > DEBOUNCE_MS) {
    lastBtnWptMs = now;
    waypointFlag = true;
  }
}

// ---------- SD ----------
void makeLogFileName() {
  // ใช้วันที่/เวลาจาก GPS ถ้ามี ไม่งั้นใช้ millis
  if (gps.date.isValid() && gps.time.isValid()) {
    snprintf(logFileName, sizeof(logFileName), "/%02d%02d%02d_%02d%02d.csv",
             gps.date.year() % 100, gps.date.month(), gps.date.day(),
             gps.time.hour(), gps.time.minute());
  } else {
    snprintf(logFileName, sizeof(logFileName), "/log_%lu.csv", millis() / 1000);
  }
}

void writeRecord(const char *type) {
  File f = SD.open(logFileName, FILE_APPEND);
  if (!f) { sdOk = false; return; }
  digitalWrite(LED_SD_PIN, HIGH);
  f.printf("%s,%04d-%02d-%02d %02d:%02d:%02d,%.6f,%.6f,%.1f,%.1f,%d\n",
           type,
           gps.date.year(), gps.date.month(), gps.date.day(),
           gps.time.hour(), gps.time.minute(), gps.time.second(),
           gps.location.lat(), gps.location.lng(),
           gps.altitude.meters(), gps.speed.kmph(),
           (int)gps.satellites.value());
  f.close();
  digitalWrite(LED_SD_PIN, LOW);
  logCount++;
}

// ---------- OLED ----------
void updateDisplay() {
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(0, 0);
    oled.printf("%s SAT:%d %s", logging ? "REC" : "IDLE",
              (int)gps.satellites.value(), gps.location.isValid() ? "FIX" : "---");
  oled.setCursor(0, 12);
  oled.printf("Lat:%.5f", gps.location.lat());
  oled.setCursor(0, 22);
  oled.printf("Lon:%.5f", gps.location.lng());
  oled.setCursor(0, 32);
  oled.printf("Spd:%.1f Max:%.1f", gps.speed.kmph(), maxSpeedKmph);
  oled.setCursor(0, 42);
  oled.printf("Dist:%.2f km", totalDistM / 1000.0);
  oled.setCursor(0, 52);
  oled.printf("Pts:%lu PPS:%lu", logCount, ppsCount);
  oled.display();
}

// ---------- Setup ----------
void setup() {
  Serial.begin(115200);

  pinMode(LED_FIX_PIN, OUTPUT);
  pinMode(LED_SD_PIN, OUTPUT);
  pinMode(BTN_LOG_PIN, INPUT_PULLUP);
  pinMode(BTN_WPT_PIN, INPUT_PULLUP);
  pinMode(GPS_PPS_PIN, INPUT);

  Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN);
  oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR);
  oled.clearDisplay();
  oled.display();

  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);

  SPI.begin(SD_SCK_PIN, SD_MISO_PIN, SD_MOSI_PIN, SD_CS_PIN);
  sdOk = SD.begin(SD_CS_PIN);

  // Interrupts
  attachInterrupt(digitalPinToInterrupt(GPS_PPS_PIN), onPps, RISING);
  attachInterrupt(digitalPinToInterrupt(BTN_LOG_PIN), onBtnLog, FALLING);
  attachInterrupt(digitalPinToInterrupt(BTN_WPT_PIN), onBtnWpt, FALLING);

   // Timer interrupt
  logTimer = timerBegin(1000000);                  
  timerAttachInterrupt(logTimer, &onLogTimer);
  timerAlarm(logTimer, LOG_INTERVAL_US, true, 0); 
}

// ---------- Loop ----------
void loop() {
  // 1) อ่าน NMEA จาก GPS
  while (gpsSerial.available()) gps.encode(gpsSerial.read());

  digitalWrite(LED_FIX_PIN, gps.location.isValid() ? HIGH : LOW);

  // 2) ปุ่มเริ่ม/หยุด
  if (toggleLogFlag) {
    toggleLogFlag = false;
    logging = !logging;
    if (logging) {
      makeLogFileName();
      File f = SD.open(logFileName, FILE_WRITE);
      if (f) { f.println("type,datetime,lat,lon,alt_m,speed_kmph,sats"); f.close(); }
      totalDistM = 0; maxSpeedKmph = 0; hasPrev = false; logCount = 0;
    }
  }

  // 3) ปุ่ม waypoint
  if (waypointFlag) {
    waypointFlag = false;
    if (logging && gps.location.isValid()) writeRecord("WPT");
  }

  // 4) timer tick: บันทึกจุด + คำนวณสถิติ
  if (logTickFlag) {
    logTickFlag = false;
    if (logging && sdOk && gps.location.isValid()) {
      double lat = gps.location.lat(), lon = gps.location.lng();
      if (hasPrev) {
        totalDistM += TinyGPSPlus::distanceBetween(prevLat, prevLon, lat, lon);
      }
      prevLat = lat; prevLon = lon; hasPrev = true;
      if (gps.speed.kmph() > maxSpeedKmph) maxSpeedKmph = gps.speed.kmph();
      writeRecord("TRK");
    }
  }

  // 5) อัปเดตจอทุก 500 ms
  static uint32_t lastDisp = 0;
  if (millis() - lastDisp > 500) {
    lastDisp = millis();
    updateDisplay();
  }
}