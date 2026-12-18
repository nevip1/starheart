// inputs.h – Touch (FT3168/FT6146), Bewegungssensor (QMI8658), Vibrationsmotor
#pragma once
#include <stdint.h>

namespace sensors {
void begin();
void service();
void report();
bool ready(uint8_t addr);
}

namespace touch {
bool begin();                          // true, wenn der Touch-Chip antwortet
enum class State { Up, Down, Error };
State read(int16_t &x, int16_t &y);     // true, solange ein Finger drauf ist (Display-Pixel)
}

namespace imu {
bool begin();                          // true, wenn WHO_AM_I == 0x05
bool read(float &ax, float &ay, float &az);   // Beschleunigung in g
}

namespace motor {
void begin();
void buzz(uint16_t ms, uint8_t strength = 200);   // kurz vibrieren
void update();                                     // in loop() aufrufen
}


struct Calendar;
namespace localClock {
bool read(Calendar &c);
bool set(const Calendar &c,int second=0);
}
namespace imu {float rotation();}

namespace imu {void standby();}
namespace motor {void stop();}
