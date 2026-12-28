#pragma once
#ifdef TDONGLE_S3
#include <stdint.h>
#include "tdongle_controls.h"

// Nintendo's BLE central and Xbox's Wi-Fi radio run together in mixed mode.
// The input source preference is independent of the USB output.
void nintendo_begin();
void nintendo_started();
void nintendo_tick();
tdongle::Input input_mode();
bool xbox_enabled();
// The BLE stack stays initialized while Xbox-only mode suspends input.
bool nintendo_ble_ready();
bool nintendo_enabled();
// Main loop only. Persist and apply without restarting the dongle.
bool input_save(tdongle::Input value);
uint8_t nintendo_count();
void nintendo_forget();
uint32_t nintendo_drops();
void nintendo_status(char *out, unsigned size);
#endif
