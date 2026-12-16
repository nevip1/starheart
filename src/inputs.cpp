// inputs.cpp – Touch, IMU und Motor
// Touch und IMU teilen sich den I2C-Bus (SDA 47, SCL 48). Wire.begin() passiert in main.cpp.
#include "inputs.h"
#include "board.h"
#include <Arduino.h>
#include <Wire.h>

static bool i2cWrite(uint8_t addr, uint8_t reg, uint8_t val) {
  Wire.beginTransmission(addr);
  Wire.write(reg); Wire.write(val);
  return Wire.endTransmission() == 0;
}
static bool i2cRead(uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t n) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((uint16_t)addr, (size_t)n) != n) return false;
  for (uint8_t i = 0; i < n; i++) buf[i] = Wire.read();
  return true;
}

// ---------------- Touch (FocalTech FT3168 / FT6146, Adresse 0x38) ----------------
namespace touch {
static bool s_ok = false;
bool begin() {
  s_ok = i2cWrite(I2C_TOUCH, 0x00, 0x00);   // normaler Betriebsmodus
  return s_ok;
}
bool read(int16_t &x, int16_t &y) {
  if (!s_ok) return false;
  uint8_t n = 0, b[4];
  if (!i2cRead(I2C_TOUCH, 0x02, &n, 1) || (n & 0x0F) == 0) return false;
  if (!i2cRead(I2C_TOUCH, 0x03, b, 4)) return false;
  x = ((b[0] & 0x0F) << 8) | b[1];
  y = ((b[2] & 0x0F) << 8) | b[3];
  if (x >= LCD_W) x = LCD_W - 1;
  if (y >= LCD_H) y = LCD_H - 1;
  return true;
}
}  // namespace touch

// ---------------- IMU (QMI8658, Adresse 0x6B) ----------------
namespace imu {
static bool s_ok = false;
bool begin() {
  uint8_t who = 0;
  if (!i2cRead(I2C_IMU, 0x00, &who, 1) || who != 0x05) return false;
  i2cWrite(I2C_IMU, 0x02, 0x40);   // CTRL1: Adressen automatisch weiterzählen, Little Endian
  i2cWrite(I2C_IMU, 0x03, 0x16);   // CTRL2: Beschleunigung ±4 g, 125 Hz
  i2cWrite(I2C_IMU, 0x08, 0x01);   // CTRL7: nur Beschleunigungssensor an (spart Strom)
  delay(20);
  s_ok = true;
  return true;
}
bool read(float &ax, float &ay, float &az) {
  if (!s_ok) return false;
  uint8_t b[6];
  if (!i2cRead(I2C_IMU, 0x35, b, 6)) return false;
  const float k = 1.0f / 8192.0f;  // ±4 g
  ax = (int16_t)(b[0] | (b[1] << 8)) * k;
  ay = (int16_t)(b[2] | (b[3] << 8)) * k;
  az = (int16_t)(b[4] | (b[5] << 8)) * k;
  return true;
}
}  // namespace imu

// ---------------- Vibrationsmotor (PWM über AO3400) ----------------
namespace motor {
static uint32_t s_until = 0;
static bool s_on = false;
void begin() {
#if MOTOR_ENABLED
  ledcAttach(PIN_MOTOR, 20000, 8);   // 20 kHz: nicht hörbar
  ledcWrite(PIN_MOTOR, 0);
#endif
}
void buzz(uint16_t ms, uint8_t strength) {
#if MOTOR_ENABLED
  ledcWrite(PIN_MOTOR, strength);
  s_until = millis() + ms; s_on = true;
#else
  (void)ms; (void)strength;
#endif
}
void update() {
#if MOTOR_ENABLED
  if (s_on && (int32_t)(millis() - s_until) >= 0) { ledcWrite(PIN_MOTOR, 0); s_on = false; }
#endif
}
}  // namespace motor
