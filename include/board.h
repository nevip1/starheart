// board.h – Pins und Einbau-Einstellungen
// Waveshare ESP32-S3-Touch-AMOLED-1.43 (Pins aus Waveshares Beispielcode)
#pragma once
#include <stdint.h>

// ---- AMOLED (QSPI) ----
#define PIN_LCD_CS     9
#define PIN_LCD_SCK   10
#define PIN_LCD_D0    11
#define PIN_LCD_D1    12
#define PIN_LCD_D2    13
#define PIN_LCD_D3    14
#define PIN_LCD_RST   21
#define PIN_LCD_EN    42   // Display-Stromversorgung, HIGH = an
#define LCD_W        466
#define LCD_H        466
#define LCD_SPI_HZ   40000000

// ---- I2C: Touch (FT3168/FT6146), IMU (QMI8658), RTC (PCF85063) ----
#define PIN_I2C_SDA   47
#define PIN_I2C_SCL   48
#define PIN_TOUCH_INT 7    // TP_INT über R38, Reset mit dem Display geteilt
#define I2C_TOUCH   0x38
#define I2C_IMU     0x6B

// ---- Vibrationsmotor (über AO3400, 100k Pulldown am Gate) ----
#define MOTOR_ENABLED  1    // 0 = Motor noch nicht eingebaut
#define PIN_MOTOR     45

// ---- Einbau ----
// Wie das Board im Stern liegt. 0, 1, 2, 3 = 0°, 90°, 180°, 270° im Uhrzeigersinn.
// Im Stern zeigt der USB-C-Anschluss nach unten. Wenn das Auge auf dem Kopf
// steht: Wert ändern (oder per seriellem Befehl r0..r3 live testen).
#define SCREEN_ROTATION  1

// IMU-Achsen auf Bildschirm-Achsen abbilden (nach dem ersten Test anpassen):
// Neigung nach rechts soll den Blick nach rechts schicken.
#define IMU_SWAP_XY   0
#define IMU_FLIP_X    0
#define IMU_FLIP_Y    0


// microSD: separate SPI bus from the AMOLED; BOOT is active low.
#define PIN_SD_CS   38
#define PIN_SD_MOSI 39
#define PIN_SD_MISO 40
#define PIN_SD_SCLK 41
#define PIN_BOOT    0

// LD2410S OT1 -> IO5, RX only. No TX pin, no shared Wire traffic.
#define STAR_RADAR_RX 5
#define STAR_CELL_ADC 4
