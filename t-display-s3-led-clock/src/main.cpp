#include <TraceCraftApp.h>
#include <Preferences.h>
#include <esp_heap_caps.h>
#include "boards/tdisplay_s3.h"
#include "tc_generated.h"

#include "clock.h"
#include "glyphs.h"

using namespace tracecraft;

namespace {
constexpr int width = 320, height = 170;
constexpr int pitch = 10;
constexpr int cols = width / pitch, rows = height / pitch;
static_assert(cols * pitch == width && rows * pitch == height, "LED cells must tile the panel");
App app;
Clock session;
Preferences prefs;
bool keepTime, magenta, demo;
uint8_t unlitLevel;
// Keep the original three IDs stable in saved preferences.
enum PadLevel : uint8_t { Normal, Dim, Black, ExtraDim, PadLevelCount };
uint32_t demoStart;
uint32_t poweredAt;
lv_obj_t* canvas;
uint16_t* pixels;
Frame previous;
bool painted;

void createMatrix() {
  lv_obj_t* screen = lv_screen_active();
  lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
  pixels = static_cast<uint16_t*>(heap_caps_calloc(width * height, sizeof(uint16_t),
                                                    MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!pixels) abort();
  canvas = lv_canvas_create(screen);
  lv_canvas_set_buffer(canvas, pixels, width, height, LV_COLOR_FORMAT_RGB565);
  lv_obj_center(canvas);
}

using Grid = bool[rows][cols];

void cells(const Frame& frame, Grid& grid) {
  if (frame.checker) {
    for (int y = 0; y < rows; ++y)
      for (int x = 0; x < cols; ++x) grid[y][x] = (x / 3 + y / 3) % 2 == 0;
    return;
  }
  // Shorter, wider numerals keep the countdown readable. Single flag letters
  // can use a 2x copy of the original bitmap in both dimensions.
  const bool flagLetter = strlen(frame.text) == 1 && isupper(frame.text[0]);
  const int glyphWidth = flagLetter ? 10 : 6;
  const int glyphHeight = flagLetter ? 14 : 10;
  int span = -1;
  for (const char* c = frame.text; *c; ++c)
    span += (*c == ':' ? 2 : glyphWidth) + 1;

  int left = (cols - span) / 2;
  const int top = (rows - glyphHeight) / 2;
  for (const char* c = frame.text; *c; ++c) {
    const int destWidth = *c == ':' ? 2 : glyphWidth;
    for (const auto& glyph : glyphs) {
      if (glyph.name != *c) continue;
      for (int y = 0; y < glyphHeight; ++y) {
        const int sourceY = (2 * y + 1) * glyph.height / (2 * glyphHeight);
        for (int x = 0; x < destWidth; ++x) {
          const int sourceX = (2 * x + 1) * glyph.width / (2 * destWidth);
          if (left + x >= 0 && left + x < cols)
            grid[top + y][left + x] = (glyph.rows[sourceY] >> (glyph.width - 1 - sourceX)) & 1;
        }
      }
      break;
    }
    left += destWidth + 1;
  }
}

constexpr uint16_t rgb565(int r, int g, int b) {
  return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
}

struct PadColors { uint16_t center, edge, gap; PadLevel next; };
constexpr PadColors unlitPads[PadLevelCount] = {
  {rgb565(24,21,16), rgb565(16,15,10), rgb565(7,7,8), Dim},
  {rgb565(12,10,8),  rgb565(8,6,0),    0, ExtraDim},
  {0, 0, 0, Normal},
  {rgb565(8,4,0),    0,                0, Black}
};

// Build two LED tiles once per changed frame. The center of a lit die runs
// toward white, while the surrounding glass picks up a dimmer colored glow.
void paint(const Frame& f) {
  if (painted && previous.color == f.color && previous.invert == f.invert &&
      previous.checker == f.checker && strcmp(previous.text, f.text) == 0) return;
  const auto& pad = unlitPads[unlitLevel];
  Grid grid{};
  cells(f, grid);
  static uint16_t tile[2][pitch][pitch];
  for (int y = 0; y < pitch; ++y) {
    for (int x = 0; x < pitch; ++x) {
      float dx = fabsf((x + 0.5f) * 16 / pitch - 8), dy = fabsf((y + 0.5f) * 16 / pitch - 8);
      float radius = sqrtf(dx*dx + dy*dy);
      bool die = fmaxf(dx,dy) < 5.5f && radius < 6.5f;
      float glow = (f.invert || f.checker ? 0.13f : 0.45f) * fmaxf(0, 1-radius/12);
      auto channel = [&](int shift) {
        int color = (f.color >> shift) & 255;
        if (!die) return int(6 + color * glow);
        float hot = fmaxf(0, 0.75f-radius/5);
        return int(color * (1-hot) + 255*hot - color*fmaxf(0, radius-4)*0.055f);
      };
      tile[1][y][x] = rgb565(channel(16), channel(8), channel(0));
      tile[0][y][x] = fmaxf(dx,dy) < 3 ? pad.center :
                       die ? pad.edge : pad.gap;
    }
  }
  for (int y = 0; y < rows; ++y) {
    const int top = y * pitch;
    const int bottom = top + pitch;
    for (int x = 0; x < cols; ++x) {
      const int left = x * pitch;
      const int right = left + pitch;
      const auto& cell = tile[grid[y][x] != f.invert];
      for (int line = top; line < bottom; ++line)
        memcpy(pixels + line * width + left, cell[line - top], (right - left) * sizeof(uint16_t));
    }
  }
  lv_obj_invalidate(canvas);
  previous = f;
  painted = true;
}

void toggleDemo(uint32_t now) {
  demo = !demo;
  demoStart = now;
  session = Clock{};
}

void controls(uint32_t now) {
  static bool wasPressed;
  static uint32_t polled;
  if (now - polled < 25) return;
  polled = now;
  bool pressed = digitalRead(0) == LOW;
  if (pressed && !wasPressed) toggleDemo(now);
  wasPressed = pressed;

  static bool wasOptionDown;
  static uint32_t pressedAt;
  bool optionDown = digitalRead(14) == LOW;
  if (optionDown && !wasOptionDown) pressedAt = now;
  if (!optionDown && wasOptionDown) {
    const uint32_t held = now - pressedAt;
    if (held >= 2000) prefs.putBool("flag-time", keepTime = !keepTime);
    else if (held >= 750) prefs.putBool("magenta", magenta = !magenta);
    else {
      unlitLevel = unlitPads[unlitLevel].next;
      prefs.putUChar("unlit", unlitLevel);
      painted = false; // Redraw even if the clock is holding the same value.
    }
  }
  wasOptionDown = optionDown;
}
} // namespace

void setup() {
  app.begin(TRACECRAFT_DEVICE_NAME, board::renderer(), board::hasPSRAM());
  pinMode(0, INPUT_PULLUP);
  pinMode(14, INPUT_PULLUP);
  prefs.begin("led-clock", false);
  keepTime = prefs.getBool("flag-time", false);
  magenta = prefs.getBool("magenta", false);
  unlitLevel = prefs.getUChar("unlit", ExtraDim);
  if (unlitLevel >= PadLevelCount) unlitLevel = ExtraDim;
  createMatrix();
  poweredAt = millis();
}

void loop() {
  app.loop();
  uint32_t now = millis();
  controls(now);
  // The USB demo launcher sends this reserved flag once. Latch its edge so
  // even a stale last frame cannot replay the demo after its 58 seconds.
  static bool demoCommandHeld;
  const bool demoCommand = !app.waiting() &&
                           strcmp(tcStore.getStr(TC_CH_FLAG), "@clock-demo") == 0;
  if (demoCommand && !demoCommandHeld && !demo) toggleDemo(now);
  demoCommandHeld = demoCommand;
  static uint32_t lastReport;
  if (now - lastReport >= 5000) {
    lastReport = now;
    usb::log().printf("[clock] %dx%d LEDs, %dx%d pixels per cell, frame %s\n",
                      cols, rows, pitch, pitch, previous.text);
  }
  if (!demo && app.waiting() && now - poweredAt < 2000) {
    Frame lampTest;
    strcpy(lampTest.text, "88:88");
    paint(lampTest);
    return;
  }
  if (demo && now - demoStart >= 58000) toggleDemo(now);
  if (demo) paint(session.demo(now - demoStart, now, magenta));
  else if (app.waiting()) {
    session = Clock{};
    Frame idle;
    strcpy(idle.text, "--:--");
    paint(idle);
  } else {
    Tick tick;
    if (tcStore.has(TC_CH_SESSION_TIME_LEFT)) tick.seconds = tcStore.getFloat(TC_CH_SESSION_TIME_LEFT);
    tick.flag = tcStore.getStr(TC_CH_FLAG);
    tick.limiter = tcStore.getBool(TC_CH_PIT_LIMITER);
    if (tcStore.has(TC_CH_LAP_NUM)) tick.lap = tcStore.getInt(TC_CH_LAP_NUM);
    tick.position = tcStore.getInt(TC_CH_POSITION);
    paint(session.live(tick, now, keepTime, magenta));
  }
}
