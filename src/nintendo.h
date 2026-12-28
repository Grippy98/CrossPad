#pragma once
#ifdef TDONGLE_S3
#include <stdint.h>

// Nintendo's BLE central and Xbox's Wi-Fi radio run together in mixed mode.
// The input source preference is independent of the USB boot partition.
void nintendo_begin();
void nintendo_started();
void nintendo_tick();
bool nintendo_mixed();
bool nintendo_enabled();
bool nintendo_save_mixed(bool mixed);
uint8_t nintendo_count();
void nintendo_forget();
uint32_t nintendo_drops();
void nintendo_status(char *out, unsigned size);
#endif
