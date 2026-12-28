#pragma once

#ifdef TDONGLE_S3
#define CROSSPAD_CONFIGURATOR
#include <stdint.h>

// Called on the gamepad task, including when the serial port isn't open.
bool configurator_byte(char c);
void configurator_tick();
void configurator_reset();
#endif
