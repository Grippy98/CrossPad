#pragma once

#if defined(TDONGLE_S3) && !defined(XINPUT_MODE) && !defined(SWITCH2_MODE)
#define CROSSPAD_CONFIGURATOR
#include <stdint.h>

// Called on the gamepad task, including when the serial port isn't open.
bool configurator_byte(char c);
void configurator_tick();
bool tdongle_set_modes(bool mixed, uint8_t output);
void tdongle_restart();
#endif
