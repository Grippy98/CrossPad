#include "configurator.h"
#ifdef CROSSPAD_CONFIGURATOR
#include "configurator_protocol.h"
#include "hid.h"
#include "nintendo.h"
#include "nintendo_input.h"
#include "pairing.h"
#include "remap.h"
#include "stats.h"
#include "tdongle_usb.h"

namespace {
configwire::Frame frame;
int pulseSlot = -1;
uint32_t pulseAt;

void stopPulse() {
  if (pulseSlot >= 0) gip_rumble(pulseSlot, 0, 0, 0, 0);
  pulseSlot = -1;
}

void info() {
  char map[17] = {};
  for (int i = 0; i < 16; ++i) map[i] = 'A' + remap_get()[i];
  USBSerial.printf("\n@H,2," CROSSPAD_VERSION ",%d,%d,%d,%d,%d,%s\n",
      static_cast<int>(input_mode()), nintendo_enabled(), pairing_count(), nintendo_count(), hid_slots(), map);
}

void telemetry(int slot) {
  unsigned ready = 0;
  for (int i = 0; i < MAX_PADS; ++i)
    if (gip_pad(i).stage == PAD_READY) ready |= 1u << i;
  const Pad &pad = gip_pad(slot);
  const bool live = pad.stage == PAD_READY;
  const int kind = !live ? -1 : !pad.nintendo ? 0 :
      pad.pid == nintendo::Pro ? 1 : pad.pid == nintendo::Left ? 2 : 3;
  const int battery = live && pad.battKnown && pad.battType ? pad.battLevel : -1;
  const PadInput in = live ? pad.in : PadInput{};
  const int seconds = pairing_beacon_flag() ? (pairing_ms_left() + 999) / 1000 : 0;
  // Poll on demand only. No device addresses or identifiers are exported.
  USBSerial.printf("\n@T,%d,%u,%d,%d,%d,%d,%d,%u,%d,%d,%d,%d,%u,%u\n",
      slot + 1, ready, seconds, kind, live ? pad.rssi : 0, battery,
      live ? stats_pad_rate(slot) : 0, configwire::buttons(in), in.lx,
      configwire::upPositive(in.ly), in.rx, configwire::upPositive(in.ry),
      in.lt > 1023 ? 1023 : in.lt, in.rt > 1023 ? 1023 : in.rt);
}

void handle(const char *data, uint8_t size) {
  configwire::Command command{};
  if (!command.parse(data, size)) {
    USBSerial.print("\n@E,Invalid request\n");
    return;
  }
  const uint8_t slot = command.slot;
  switch (command.op) {
    case 'H': return info();
    case 'C':
      // Optional protocol 2 capability query. Keep the original @H shape.
      USBSerial.printf("\n@C,%u\n", unsigned(tdongle::outputCount));
      return;
    case 'T': return telemetry(slot);
    case 'V': {
      const Pad &p = gip_pad(slot);
      if (p.stage != PAD_READY || p.nintendo) {
        USBSerial.print("\n@E,Select a connected Xbox controller\n");
        return;
      }
      stopPulse();
      uint8_t motor[4] = {};
      motor[command.value] = 70;
      pulseSlot = slot;
      pulseAt = millis();
      gip_rumble(slot, motor[0], motor[1], motor[2], motor[3]);
      break;
    }
    case 'P':
      if (command.value) pairing_start(60000);
      else pairing_stop();
      break;
    case 'M':
      if (!remap_save(command.map)) {
        USBSerial.print("\n@E,Could not save button mapping\n");
        return;
      }
      break;
    case 'S':
      if (!tdongle::setModes(static_cast<tdongle::Input>(command.value),
                              static_cast<tdongle::Mode>(slot), true)) {
        USBSerial.print(command.value && !nintendo_ble_ready()
            ? "\n@E,Bluetooth unavailable. Restart CrossPad and try again.\n"
            : "\n@E,Could not save modes\n");
        return;
      }
      stopPulse();
      // Output changes are queued so this reply can drain before detach.
      USBSerial.print(slot ? "\n@S,OK\n" : "\n@S,LIVE\n");
      return;
  }
  USBSerial.printf("\n@%c,OK\n", command.op);
}
}  // namespace

void configurator_reset() {
  frame = {};
  stopPulse();
}

bool configurator_byte(char c) { return frame.feed(c, handle); }
void configurator_tick() {
  if (pulseSlot >= 0 && (millis() - pulseAt >= 550 || gip_pad(pulseSlot).stage != PAD_READY))
    stopPulse();
}
#endif
