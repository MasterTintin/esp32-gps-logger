#pragma once

// ---- GPS (UART2) ----
#define GPS_RX_PIN   16  
#define GPS_TX_PIN   17   
#define GPS_PPS_PIN  4    
#define GPS_BAUD     9600

// ---- microSD (VSPI) ----
#define SD_CS_PIN    5
#define SD_SCK_PIN   18
#define SD_MISO_PIN  19
#define SD_MOSI_PIN  23

// ---- OLED (I2C) ----
#define OLED_SDA_PIN 21
#define OLED_SCL_PIN 22
#define OLED_ADDR    0x3C

// ---- Buttons / LEDs ----
#define BTN_LOG_PIN  25   // เริ่ม/หยุดบันทึก
#define BTN_WPT_PIN  26   // ปักหมุด waypoint
#define LED_FIX_PIN  27   // ติดเมื่อ GPS fix
#define LED_SD_PIN   14   // กระพริบตอนเขียน SD

// ---- Logging ----
#define LOG_INTERVAL_US  5000000UL  
#define DEBOUNCE_MS      200