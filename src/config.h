#pragma once

// ===== โหมด GPS =====
// 1 = ใช้พิกัดจำลอง (ทดสอบ/เดโมในห้อง)  0 = ใช้ GPS จริง
#define USE_MOCK_GPS 1

// จุดเริ่มต้นของพิกัดจำลอง (ประมาณจุฬาฯ แก้ได้)
#define MOCK_LAT 13.738400
#define MOCK_LON 100.532000

// ===== GPS (UART2) =====
#define GPS_RX_PIN   16   // ต่อกับ TX ของ GPS
#define GPS_TX_PIN   17   // ต่อกับ RX ของ GPS
#define GPS_BAUD     9600

// ===== microSD (VSPI) =====
#define SD_CS_PIN    5
#define SD_SCK_PIN   18
#define SD_MISO_PIN  19
#define SD_MOSI_PIN  23

// ===== OLED (I2C) =====
#define OLED_SDA_PIN 21
#define OLED_SCL_PIN 22
#define OLED_ADDR    0x3C
#define OLED_WIDTH   128
#define OLED_HEIGHT  32    

// ===== ปุ่ม / LED บนบอร์ด =====
#define BTN_PIN      0     // ปุ่ม BOOT
#define LED_PIN      2     // LED บนบอร์ด

// ===== การบันทึก =====
#define LOG_INTERVAL_US   5000000UL  // 5 วินาที
#define DEBOUNCE_MS       30
#define LONG_PRESS_MS     1000