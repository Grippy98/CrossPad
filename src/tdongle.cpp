// T-Dongle-S3 board backend. This replaces the T-Embed encoder, ring and UI.
#ifdef TDONGLE_S3
#include "config.h"
#include "configurator.h"
#include "bootguard.h"
#include "dlog.h"
#include "hid.h"
#include "knob.h"
#include "leds.h"
#include "nintendo.h"
#include "pairing.h"
#include "stats.h"
#include "tdongle_ui.h"
#include <Adafruit_ST7735.h>
#include <SPI.h>
#include <esp_ota_ops.h>
#include <freertos/queue.h>

extern "C" bool tud_disconnect(void);

using namespace tdongle;
#if defined(SWITCH2_MODE)
static constexpr Mode current = Mode::Switch2;
#define USB_TAG "SWITCH2"
#elif defined(XINPUT_MODE)
static constexpr Mode current = Mode::XInput;
#define USB_TAG "XINPUT"
#else
static constexpr Mode current = Mode::Hid;
#define USB_TAG "HID"
#endif

// ESP-IDF's linker places this after esp_app_desc_t in segment 0. The packer
// checks all three tags too. Refuse a stale or unrelated app in the next slot.
#define TAG_PREFIX "TD-S3:XBOX:1:"
extern "C" const char tdongle_app_tag[] __attribute__((section(".rodata_custom_desc"), used))
    = TAG_PREFIX USB_TAG;

static Controls button;
static QueueHandle_t frames;
static uint32_t errorAt, flashAt, flashColor;
static uint16_t flashDuration;
static bool showError, forceRefresh;

static bool selectMode(Mode mode) {
  static const char *const tags[] = {TAG_PREFIX "HID", TAG_PREFIX "XINPUT", TAG_PREFIX "SWITCH2"};
  const uint8_t index = static_cast<uint8_t>(mode);
  const auto type = static_cast<esp_partition_subtype_t>(ESP_PARTITION_SUBTYPE_APP_OTA_0 + index);
  const esp_partition_t *target = esp_partition_find_first(ESP_PARTITION_TYPE_APP, type, nullptr);
  const esp_partition_t *running = esp_ota_get_running_partition();
  char tag[24];
  constexpr size_t offset = sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t)
                            + sizeof(esp_app_desc_t);
  static_assert(offset == 0x120, "App tag moved");
  if (!running || !target || target->address == running->address ||
      esp_partition_read(target, offset, tag, sizeof(tag)) != ESP_OK ||
      strncmp(tag, tags[index], sizeof(tag)) != 0) return false;
  // This validates the selected image and persists the choice in otadata.
  return esp_ota_set_boot_partition(target) == ESP_OK;
}

void tdongle_restart() {
  tud_disconnect();
  delay(500);  // Let the host observe the detach before changing descriptors.
  ESP.restart();
}

#ifdef CROSSPAD_CONFIGURATOR
bool tdongle_set_modes(bool mixed, uint8_t output) {
  if (output > static_cast<uint8_t>(Mode::Switch2)) return false;
  const bool old = nintendo_mixed();
  if (old != mixed && !nintendo_save_mixed(mixed)) return false;
  if (output && !selectMode(static_cast<Mode>(output))) {
    if (old != mixed && !nintendo_save_mixed(old)) dlog("Input mode rollback failed");
    return false;
  }
  return true;
}
#endif

// The LCD task exclusively owns SPI. A full 160x80 refresh takes about 8 ms
// on the wire, so the gamepad loop posts snapshots without waiting for SPI.
static void panelTask(void *) {
  GFXcanvas16 pixels(160, 80);
  if (!pixels.getBuffer()) {
    dlog("LCD buffer unavailable");
    vTaskDelete(nullptr);
    return;
  }
  SPI.begin(PIN_SPI_SCK, -1, PIN_SPI_MOSI, PIN_LCD_CS);
  Adafruit_ST7735 lcd(&SPI, PIN_LCD_CS, PIN_LCD_DC, PIN_LCD_RST);
  lcd.initR(INITR_MINI160x80_PLUGIN);  // BGR, inverted, landscape offsets (1,26)
  lcd.setRotation(1);
  lcd.setSPISpeed(27000000);
  bool on = true;
  Display s;
  for (;;) {
    if (xQueueReceive(frames, &s, portMAX_DELAY) != pdTRUE) continue;
    if (!s.awake) {
      if (on) {
        digitalWrite(PIN_LCD_BL, HIGH);  // active low
        lcd.enableDisplay(false);
        lcd.enableSleep(true);
        delay(125);
        on = false;
      }
      continue;
    }
    if (!on) {
      lcd.enableSleep(false);
      delay(125);
    }
    draw(pixels, s);
    lcd.drawRGBBitmap(0, 0, pixels.getBuffer(), 160, 80);
    if (!on) lcd.enableDisplay(true);
    digitalWrite(PIN_LCD_BL, LOW);
    on = true;
  }
}

// One APA102, clocked BGR, separate from the TFT SPI bus. Keep brightness low.
static void pixel(uint32_t rgb) {
  static uint32_t last = UINT32_MAX;
  if (last == rgb) return;
  last = rgb;
  auto send = [](uint8_t b) { shiftOut(PIN_LED, PIN_LED_CLK, MSBFIRST, b); };
  for (int i = 0; i < 4; i++) send(0);
  send(0xe3);
  send(rgb); send(rgb >> 8); send(rgb >> 16);
  for (int i = 0; i < 4; i++) send(0xff);
}

void leds_begin() {
  pinMode(PIN_LED_CLK, OUTPUT);
  digitalWrite(PIN_LED_CLK, LOW);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, HIGH);
  pixel(0);
  frames = xQueueCreate(1, sizeof(Display));
  if (frames && xTaskCreatePinnedToCore(panelTask, "td-lcd", 5120, nullptr, 1, nullptr, 0) != pdPASS) {
    vQueueDelete(frames);
    frames = nullptr;
  }
  if (!frames) dlog("LCD task unavailable");
  button = Controls(millis());
  forceRefresh = true;
}

void leds_flash(uint8_t r, uint8_t g, uint8_t b, uint16_t ms) {
  flashAt = millis();
  flashDuration = ms;
  flashColor = (r << 16) | (g << 8) | b;
}

void leds_pad_event(int, PadEvent e) {
  if (e == PADEV_READY) leds_flash(0, 230, 85, 400);
  if (e == PADEV_DISCONNECTED) leds_flash(240, 35, 0, 500);
}

static void snapshot(DisplayState state, uint32_t now) {
  if (!frames) return;
  Display s = {};
  s.awake = button.awake();
  s.mode = current;
  s.state = state;
  s.heldMs = button.held(now);
  s.mounted = hid_mounted();
  s.suspended = hid_suspended();
  s.nintendo = nintendo_mixed();
  s.bleError = s.nintendo && !nintendo_enabled();
  s.known = pairing_count() + (s.nintendo ? nintendo_count() : 0);
  s.channel = radio_channel();
  if (pairing_beacon_flag()) s.pairSeconds = (pairing_ms_left() + 999) / 1000;
  int slots[MAX_PADS];
  for (int i = 0; i < MAX_PADS; ++i) {
    const Pad &p = gip_pad(i);
    if (p.stage == PAD_READY) slots[s.count++] = i;
    else if (p.stage != PAD_FREE) s.connecting = true;
  }
  if (s.count > 2) s.page = (now / 3000) % ((s.count + 1) / 2);
  for (int j = 0; j < 2 && 2*s.page+j < s.count; ++j) {
    int slot = slots[2*s.page+j];
    const Pad &p = gip_pad(slot);
    Reading &r = s.rows[j];
    r.pid = p.nintendo ? p.pid : 0;
    r.rumbling = gip_rumbling(slot);
    r.rssi = p.rssi;
    r.rate = stats_pad_rate(slot);
    r.battery = p.battKnown && p.battType != 0 ? p.battLevel : -1;
    for (int i = 0; i < hid_slots(); ++i)
      if (hid_pad_slot(i) == slot) r.player = i + 1;
  }
  xQueueOverwrite(frames, &s);
}

void knob_tick() {
  uint32_t now = millis();
  Action action = button.update(now, digitalRead(PIN_ENC_KEY) == LOW);
  if (action == Action::None) return;
  forceRefresh = true;
  showError = false;
  if (action == Action::Pair) {
    if (pairing_beacon_flag()) pairing_stop();
    else pairing_start(60000);
  } else if (action == Action::SwitchMode || action == Action::SwitchInput) {
    const bool input = action == Action::SwitchInput;
    const bool saved = input ? nintendo_save_mixed(!nintendo_mixed()) : selectMode(nextMode(current));
    if (!saved) {
      dlog("Failed to save %s mode", input ? "input" : "USB");
      errorAt = millis();
      showError = true;
      return;
    }
    snapshot(input ? DisplayState::SwitchingInput : DisplayState::Switching, millis());
    pixel(0xa84aff);
    tdongle_restart();
  }
}

void leds_tick() {
  static bool wasAwake = true;
  static uint32_t last = 0;
  uint32_t now = millis();
  if (!button.awake()) {
    if (wasAwake) {
      snapshot(DisplayState::Normal, now);
      pixel(0);
    }
    wasAwake = false;
    return;
  }
  wasAwake = true;
  if (!forceRefresh && now - last < 100) return;
  last = now;
  forceRefresh = false;
  if (now - errorAt >= 3500) showError = false;
  DisplayState state = DisplayState::Normal;
  uint32_t rgb = gip_connected_count() ? 0x00cb51 : 0x9c4800;
  if (now - flashAt < flashDuration) rgb = flashColor;
  if (pairing_beacon_flag()) {
    state = DisplayState::Pairing;
    rgb = (now / 200) % 2 ? 0x008aff : 0;
  }
  if (showError) { state = DisplayState::Error; rgb = 0xff3030; }
  if (button.held(now) >= Controls::tapMs) {
    state = DisplayState::Holding;
    rgb = button.held(now) >= Controls::warningMs ? 0xff3030 :
          button.held(now) >= Controls::inputMs ? 0xa84aff : 0x008aff;
  }
  snapshot(state, now);
  pixel(rgb);
}
#endif
