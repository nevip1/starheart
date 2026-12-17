#pragma once
using gpio_num_t=int;
int gpio_get_level(int pin){return digitalRead(pin);}
