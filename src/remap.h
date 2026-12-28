#pragma once
#include "gip.h"

// One source-to-target table for all CrossPad controllers and USB profiles.
// 0..15: A B X Y LB RB View Menu L3 R3 Up Down Left Right Guide Share
// Target 16 disables the source. The main task owns this table.
void remap_begin();
const uint8_t *remap_get();
bool remap_save(const uint8_t *map);
PadInput remap_apply(const PadInput &raw);
