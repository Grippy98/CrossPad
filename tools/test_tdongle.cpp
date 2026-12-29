// Host-side tests. Use tools/test_tdongle.sh after the PlatformIO build.
#include "tdongle_ui.h"
#include "tdongle_usb.h"
#include <cassert>
#include <cstdio>
#include <string>

using namespace tdongle;

static Action gesture(Controls &c, uint32_t start, uint32_t length, bool wake = false) {
  assert(c.update(start, true) == Action::None);
  assert(c.update(start + 25, true) == (wake ? Action::Wake : Action::None));
  assert(c.awake());
  assert(c.update(start + length, false) == Action::None);
  Action a = c.update(start + length + 25, false);
  assert(c.update(start + length + 26, false) == Action::None);
  return a;
}

static void usbTransitions() {
  using Step = UsbChange::Step;
  // Upgrade from a three-slot installation. The first selection in NVS
  // takes priority over the old boot slot, including both wired Switch modes.
  assert(outputCount == 5);
  for (Mode fallback : {Mode::Hid, Mode::XInput, Mode::Switch2}) {
    assert(savedMode(0xff, fallback) == fallback);
    assert(savedMode(outputCount, fallback) == fallback);
    assert(savedMode(3, fallback) == Mode::Switch);
    assert(savedMode(4, fallback) == Mode::SwitchDual);
    for (uint8_t i = 0; i < outputCount; ++i)
      assert(savedMode(i, fallback) == static_cast<Mode>(i));
  }
  for (uint32_t now : {0u, UINT32_MAX - 32, UINT32_MAX - 220}) {
    UsbChange usb;
    assert(!usb.busy() && usb.poll(now) == Step::Idle);
    usb.request(Mode::XInput, now, true);
    usb.request(Mode::Switch2, now + 25, false);
    assert(usb.target == Mode::Switch2 && usb.poll(now + 25) == Step::Idle);
    assert(usb.busy() && usb.poll(now + 149) == Step::Idle);
    assert(usb.poll(now + 150) == Step::Detach);
    assert(usb.poll(now + 151) == Step::Idle);
    // Fast taps coalesce into a single reconnect, even across timer wrap.
    usb.request(Mode::Switch, now + 380, false);
    assert(usb.poll(now + 449) == Step::Idle);
    assert(usb.poll(now + 450) == Step::Attach && usb.target == Mode::Switch);
    assert(!usb.busy() && usb.poll(now + 451) == Step::Idle);
    usb.request(nextMode(usb.target), now + 460, false);
    assert(usb.poll(now + 460) == Step::Detach);
    assert(usb.target == Mode::SwitchDual);
    usb.request(nextMode(usb.target), now + 500, false);
    assert(usb.poll(now + 759) == Step::Idle);
    assert(usb.poll(now + 760) == Step::Attach && !usb.busy());
    assert(usb.target == Mode::Hid);
  }
}

static void controls() {
  assert(nextMode(Mode::Hid) == Mode::XInput);
  assert(nextMode(Mode::XInput) == Mode::Switch2);
  assert(nextMode(Mode::Switch2) == Mode::Switch);
  assert(nextMode(Mode::Switch) == Mode::SwitchDual);
  assert(nextMode(Mode::SwitchDual) == Mode::Hid);
  Controls c;
  c.update(29999, false);
  assert(c.awake());
  c.update(30000, false);
  assert(!c.awake());
  assert(gesture(c, 31000, 80, true) == Action::None);
  assert(gesture(c, 31500, 80) == Action::SwitchMode);
  // Contact bounce at both edges must produce a single gesture.
  assert(c.update(32000, true) == Action::None);
  assert(c.update(32006, false) == Action::None);
  assert(c.update(32013, true) == Action::None);
  assert(c.update(32044, true) == Action::None);
  assert(c.update(32100, false) == Action::None);
  assert(c.update(32105, true) == Action::None);
  assert(c.update(32109, false) == Action::None);
  assert(c.update(32140, false) == Action::SwitchMode);
  assert(c.update(32300, false) == Action::None);
  assert(gesture(c, 33000, 599) == Action::SwitchMode);
  assert(gesture(c, 34000, 600) == Action::None);
  assert(gesture(c, 35000, 1499) == Action::None);
  assert(gesture(c, 37000, 1500) == Action::Pair);
  assert(gesture(c, 40000, 4999) == Action::Pair);
  assert(gesture(c, 46000, 5000) == Action::SwitchInput);
  c.update(81025, false);
  assert(!c.awake());
  assert(gesture(c, 82000, 1700, true) == Action::Pair);
  assert(gesture(c, 85000, 7999) == Action::SwitchInput);
  assert(gesture(c, 94000, 8000) == Action::None);
  assert(gesture(c, 103000, 9999) == Action::None);
  assert(gesture(c, 114000, 10000) == Action::None);
  assert(gesture(c, 155000, 5200, true) == Action::SwitchInput);
  Controls longPress;
  longPress.update(0, true);
  for (uint32_t t : {25, 600, 1500, 5000, 7999}) {
    assert(longPress.update(t, true) == Action::None);
    assert(longPress.held(t) == t);
  }
  // Releasing just before the warning still switches after debounce.
  assert(longPress.update(7999, false) == Action::None);
  assert(longPress.held(8010) == 7999);
  assert(longPress.update(8024, false) == Action::SwitchInput);
  Controls inputWrap(UINT32_MAX - 1000);
  assert(gesture(inputWrap, UINT32_MAX - 800, 5000) == Action::SwitchInput);
  Controls wrap(UINT32_MAX - 1000);
  assert(gesture(wrap, UINT32_MAX - 800, 1600) == Action::Pair);
  // 800 ms before UINT32_MAX plus 1600 ms + debounce wraps to 824.
  wrap.update(30823, false);
  assert(wrap.awake());
  wrap.update(30824, false);
  assert(!wrap.awake());
}

// Capture the LCD's actual strings and verify they fit the physical screen.
class Frame : public GFXcanvas16 {
 public:
  Frame() : GFXcanvas16(160, 80) {}
  std::string content, destination;
  size_t write(uint8_t c) override {
    content += char(c);
    if (getCursorY() == 39) destination += char(c);  // destination, independent of the OUT header
    size_t printed = GFXcanvas16::write(c);
    assert(getCursorX() <= width() && getCursorY() + 8 <= height());
    return printed;
  }
  bool shows(const char *str) const { return content.find(str) != std::string::npos; }
  void render(const Display &s) {
    content.clear();
    destination.clear();
    draw(*this, s);
  }
};

static void display() {
  Frame f;
  Display s = {};
  s.awake = true;
  s.input = Input::Mixed;
  s.channel = 11;
  s.mode = Mode::Switch2;
  s.count = 2;
  s.rows[0] = {0, -1, 1, 106, 0x2066};
  s.rows[1] = {-78, 2, 0, 110, 0x2067};
  f.render(s);
  assert(f.shows("MIXED") && f.shows("SWITCH 2 PRO") && f.shows("CH 11"));
  assert(f.shows("Joy-Con R") && f.shows("Joy-Con L"));
  // An unknown signal is a dash, never maximum bars.
  assert(f.getPixel(128, 35) == f.getPixel(0, 35));
  assert(f.getPixel(128, 51) != f.getPixel(0, 51));
  s.mode = Mode::SwitchDual;
  s.rows[1].player = 2;
  f.render(s);
  assert(f.shows("SWITCH DUAL") && f.shows("P1") && f.shows("P2"));
  s.input = Input::Ble;
  f.render(s);
  assert(f.shows("BLE ONLY") && f.shows("2 PADS") && !f.shows("CH 11"));
  assert(f.shows("Joy-Con R") && f.shows("Joy-Con L"));
  s.count = 3;
  f.render(s);
  assert(f.shows("3 PADS") && f.shows("1/2"));
  s.count = 2;
  s.state = DisplayState::Pairing;
  s.pairSeconds = 60;
  f.render(s);
  assert(f.shows("PAIR 60s") && f.shows("Hold SYNC"));
  assert(!f.shows("Xbox") && !f.shows("Hold Pair"));
  s.bleError = true;
  f.render(s);
  assert(f.shows("BLE unavailable") && f.shows("Restart and try again"));
  assert(!f.shows("SYNC") && !f.shows("Xbox"));
  s.bleError = false;
  s.input = Input::Mixed;
  s.state = DisplayState::Normal;
  s.rows[0].pid = 0x2069;
  s.rows[1].pid = 0x02ea;
  f.render(s);
  assert(f.shows("Pro") && f.shows("Xbox"));
  s.state = DisplayState::Pairing;
  f.render(s);
  assert(f.shows("Hold SYNC") && f.shows("Hold Pair"));
  s.bleError = true;
  f.render(s);
  assert(f.shows("BLE OFF") && f.shows("Hold Xbox Pair") && !f.shows("SYNC"));
  s.bleError = false;
  s.input = Input::Xbox;
  f.render(s);
  assert(f.shows("Hold Xbox Pair") && !f.shows("SYNC"));
  s.state = DisplayState::Normal;
  f.render(s);
  assert(f.shows("XBOX") && f.shows("CH 11"));
  s.state = DisplayState::Holding;
  s.heldMs = 1500;
  f.render(s);
  assert(f.shows("CANCEL PAIRING") && f.shows("Release now"));
  s.heldMs = 5000;
  for (Input input : {Input::Mixed, Input::Xbox, Input::Ble}) {
    s.input = input;
    f.render(s);
    assert(f.shows(inputName(nextInput(input))) && !f.shows("PAIRING"));
  }
  s.heldMs = 8000;
  f.render(s);
  assert(f.shows("BOOTLOADER") && f.shows("Release to cancel"));
  s.state = DisplayState::SwitchingInput;
  for (Input input : {Input::Mixed, Input::Xbox, Input::Ble}) {
    s.input = input;
    f.render(s);
    assert(f.destination == inputName(input));
  }
  s.state = DisplayState::Switching;
  for (Mode mode : {Mode::Hid, Mode::XInput, Mode::Switch2, Mode::Switch, Mode::SwitchDual}) {
    s.mode = mode;
    f.render(s);
    assert(f.destination == modeName(mode));
    if (mode == Mode::SwitchDual) assert(f.destination == "SWITCH DUAL");
  }
  s.state = DisplayState::Error;
  f.render(s);
  assert(f.shows("Restart and try again") && !f.shows("Reflash"));
}

// Render the very same Adafruit GFX drawing code used on the LCD. Each
// 320x170 sheet holds four 160x80 frames for the upstream PNG converter.
static void sheet(const char *file, const Display (&screens)[4]) {
  Frame frame;
  GFXcanvas16 all(320, 170);
  assert(frame.getBuffer() && all.getBuffer());
  all.fillScreen(0);
  for (int i = 0; i < 4; ++i) {
    frame.render(screens[i]);
    all.drawRGBBitmap((i % 2) * 160, (i / 2) * 90, frame.getBuffer(), 160, 80);
  }
  Display asleep = {};
  draw(frame, asleep);
  for (int i = 1; i < 160*80; i++) assert(frame.getBuffer()[i] == frame.getBuffer()[0]);
  FILE *f = fopen(file, "wb");
  assert(f && fwrite(all.getBuffer(), 2, 320*170, f) == 320*170);
  fclose(f);
}

int main() {
  usbTransitions();
  controls();
  display();
  Display s = {};
  s.awake = s.mounted = true;
  s.channel = 6;
  s.input = Input::Mixed;
  Frame waiting;
  waiting.render(s);
  assert(waiting.shows("CrossPad") && waiting.shows("Waiting"));
  Display status[4] = {s,s,s,s};
  s.state = DisplayState::Pairing;
  s.pairSeconds = 52;
  status[1] = s;
  s.state = DisplayState::Normal;
  s.pairSeconds = 0;
  s.mode = Mode::XInput;
  s.count = 2;
  s.rows[0] = {-54, 3, 1, 118, 0x02ea, true};
  s.rows[1] = {0, 1, 2, 103, 0x2066};
  status[2] = s;
  s.mode = Mode::Switch2;
  s.count = 1;
  s.input = Input::Xbox;
  s.rows[0] = {-62, -1, 1, 109, 0x02ea};
  status[3] = s;
  sheet("status.raw", status);

  Display states[4] = {s,s,s,s};
  states[0].count = 7;
  states[0].page = 3;
  states[0].rows[0] = {-102, 2, 0, 99, 0x02ea};
  states[0].mounted = false;
  states[1].state = DisplayState::Switching;
  states[1].mode = Mode::XInput;
  states[2].state = DisplayState::Holding;
  states[2].heldMs = 1600;
  states[3].state = DisplayState::Error;
  states[3].suspended = true;
  sheet("controls.raw", states);
  Display input[4] = {s,s,s,s};
  input[0].state = DisplayState::Holding;
  input[0].heldMs = 5300;
  input[1].state = DisplayState::SwitchingInput;
  input[1].input = Input::Ble;
  input[2].state = DisplayState::Holding;
  input[2].heldMs = 8900;
  input[3].input = Input::Mixed;
  input[3].bleError = true;
  sheet("input.raw", input);
  puts("Passed USB mode, input source, debounce, hold, sleep, wake, timer wrap and LCD rendering");
}
