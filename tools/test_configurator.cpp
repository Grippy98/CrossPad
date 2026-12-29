#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include "configurator_protocol.h"

using configwire::Command;

static void commands() {
  Command cmd{};
  assert(cmd.parse("H", 1) && cmd.op == 'H');
  assert(cmd.parse("C", 1) && cmd.op == 'C');
  assert(tdongle::outputCount == 5);
  for (int input = 0; input <= 2; ++input) {
    const char flag = char('0' + input);
    const char pair[] = {'P', flag};
    if (input < 2) assert(cmd.parse(pair, 2) && cmd.op == 'P' && cmd.value == input);
    for (int output = 0; output < tdongle::outputCount; ++output) {
      const char mode[] = {'S', flag, char('0' + output)};
      assert(cmd.parse(mode, 3) && cmd.op == 'S' && cmd.value == input && cmd.slot == output);
    }
  }
  for (int slot = 0; slot < MAX_PADS; ++slot) {
    const char player = char('1' + slot);
    const char state[] = {'T', player};
    assert(cmd.parse(state, 2) && cmd.op == 'T' && cmd.slot == slot);
    for (int motor = 0; motor < 4; ++motor) {
      const char vibrate[] = {'V', player, char('0' + motor)};
      assert(cmd.parse(vibrate, 3) && cmd.op == 'V' && cmd.slot == slot && cmd.value == motor);
    }
  }

  char map[] = "MABCDEFGHIJKLMNOP";
  for (int offset = 0; offset < 17; ++offset) {
    for (int i = 0; i < 16; ++i) map[i+1] = char('A' + (i + offset) % 17);
    assert(cmd.parse(map, 17) && cmd.op == 'M');
    for (int i = 0; i < 16; ++i) assert(cmd.map[i] == (i + offset) % 17);
  }
  const char *bad[] = {
      "", "h", "H ", "Hello", "C0", "C ", "P", "P2", "P01",
      "S", "S0", "S30", "S05", "S15", "S25", "S29", "S0/", "S111",
      "T", "T0", "T9", "T11", "V", "V1", "V00", "V90", "V1/", "V84", "V100",
      "MABCDEFGHIJKLMNO", "MABCDEFGHIJKLMNOPQ", "M@BCDEFGHIJKLMNOP", "MABCDEFGHIJKLMNOR"
  };
  for (const char *s : bad) assert(!cmd.parse(s, strlen(s)));
}

static void framing() {
  configwire::Frame frame;
  std::string console, accepted;
  unsigned errors = 0;
  auto handle = [&](const char *data, uint8_t n) {
    Command cmd{};
    if (cmd.parse(data, n)) accepted += cmd.op;
    else ++errors;
  };
  auto feed = [&](const std::string &chunk) {
    for (char c : chunk) if (!frame.feed(c, handle)) console += c;
  };

  feed("s@H\r");
  assert(accepted.empty() && !errors && console == "s");
  feed("\n@MABCDEFG");
  feed("HIJKLMNOP\n@V83\r\n@T1\n@P0\n@S12\nr");
  assert(accepted == "HMVTPS" && !errors && console == "sr");
  accepted.clear();
  feed("@C\n@S04\n@S14\r\n@S24\n");
  assert(accepted == "CSSS" && !errors && console == "sr");

  // No byte in a packet may escape to console handlers, even across reads
  // or after the parser already knows that the packet is invalid.
  const std::string malformed[] = {
      "@", "@f", "@@H", "@C1", "@S25", "@MAB", "@T", "@P1\r\r", "@S10\rf", "@H\t", "@H\x7f",
      std::string("@H\0", 3), std::string("@H\xff", 3), "@BfRvp@H",
      "@M" + std::string(512, 'A') + "fBRvplsw@H"
  };
  for (const auto &packet : malformed) {
    const unsigned before = errors;
    accepted.clear();
    console.clear();
    feed(packet);
    assert(errors == before && accepted.empty() && console.empty());
    feed("\n@H\ns");
    assert(errors == before + 1 && accepted == "H" && console == "s");
  }
}

static void telemetry() {
  // Independent mapping in the order consumed by the web app and remap API.
  const uint16_t bits[] = {
      GIP_BTN_A, GIP_BTN_B, GIP_BTN_X, GIP_BTN_Y, GIP_BTN_LB, GIP_BTN_RB,
      GIP_BTN_VIEW, GIP_BTN_MENU, GIP_BTN_L3, GIP_BTN_R3,
      GIP_BTN_DUP, GIP_BTN_DDOWN, GIP_BTN_DLEFT, GIP_BTN_DRIGHT
  };
  for (unsigned word = 0; word <= 0xffff; ++word) {
    PadInput pad{};
    pad.buttons = 3; // Non-button GIP flags must stay out of telemetry.
    for (int i = 0; i < 14; ++i) if (word & (1u << i)) pad.buttons |= bits[i];
    pad.guide = (word & 0x4000) != 0;
    pad.share = (word & 0x8000) != 0;
    assert(configwire::buttons(pad) == word);
  }
  // Raw HID Y is negative at the top. Avoid overflow at full travel.
  for (int y = -32768; y <= 32767; ++y) {
    const int expected = y < -32767 ? 32767 : -y;
    assert(configwire::upPositive(int16_t(y)) == expected);
  }
}

int main() {
  commands();
  framing();
  telemetry();
  puts("Configurator commands, frame isolation, 16-button states and Y polarity passed");
}
