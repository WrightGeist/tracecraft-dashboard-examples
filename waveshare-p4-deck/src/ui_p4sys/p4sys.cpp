// TraceCraft P4 deck — SYSTEM diagnostics page. 1280x720 landscape.
//
// The host PC's vitals as history graphs or utilization bars — CPU / RAM / GPU / VRAM — from the
// recorder's sys_* channels (GH: host-metrics). Four stacked rows, each with the
// metric name + a big live %, a secondary detail (GPU temperature, RAM/VRAM
// used / total GB), and a wide scrolling trace with a 0..100 Y axis so you can read
// the magnitude of a spike at a glance.
//
// Race-server ping has its own millisecond axis above the four history rows
// and a numeric readout in the load page header.
// The four rows are LIVE-ONLY, sim-agnostic host stats (they stream even with no sim
// attached) and are never written to a session recording. Fields the machine can't
// report (a temp with no readable sensor, VRAM % with no driver capacity) simply
// don't arrive and show as "--" — never invented. Typography is Barlow, the deck's
// house font.
#include <Arduino.h>
#include <lvgl.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "p4sys.h"
#include "tc_generated.h"

LV_FONT_DECLARE(barlow_semibold_32);   // heading and secondary details
LV_FONT_DECLARE(barlow_semibold_40);   // metric names
LV_FONT_DECLARE(barlow_bold_text_56);  // utilization readouts
LV_FONT_DECLARE(barlow_semibold_28);   // axes
LV_FONT_DECLARE(barlow_semibold_24);   // ping caption

namespace {

// ---- palette — iOS dark-mode system colors (shared vocabulary with the weather page)
constexpr uint32_t kBg     = 0x0c0d10;   // page backdrop (matches kPageBg)
constexpr uint32_t kPlot   = 0x14161a;   // chart well
constexpr uint32_t kGrid   = 0x2a2e34;   // gridlines
constexpr uint32_t kInk    = 0xf1f2f5;   // primary label
constexpr uint32_t kDim    = 0x8a919c;   // secondary / captions
constexpr uint32_t kMiss   = 0x5d5d61;   // unavailable ink
// One identity color per metric (also the trace + value color).
constexpr uint32_t kCpu    = 0x0a84ff;   // blue
constexpr uint32_t kRam    = 0x30d158;   // green
constexpr uint32_t kGpu    = 0xff9f0a;   // amber
constexpr uint32_t kVram   = 0xbf5af2;   // purple
constexpr uint32_t kPing   = 0x64d2ff;   // cyan

// ---- geometry (1280x720) --------------------------------------------------------
constexpr int kW = 1280;
constexpr int kRowTop = 56, kBarRowH = 162, kTraceRowH = 130;
constexpr int kColX = 28, kColW = 258;            // left column (name / value / detail)
constexpr int kYLabX = 254, kYLabW = 80;          // Y-axis number column
constexpr int kChartX = 340, kChartH = 104, kTallChartH = 136;
constexpr int kChartW = kW - kChartX - 28;        // 912
constexpr int kPoints = 120;                       // 120 x 500 ms ≈ 60 s window

// A sim that never publishes ping: say so, then give its row to the other four.
constexpr uint32_t kNoticeMs = 2500, kFadeMs = 300, kGrowMs = 600;
constexpr int32_t kGrown = 1024;

constexpr uint32_t kTickMs = 500;   // host metrics update ~1 Hz; 2 Hz sampling is smooth

lv_color_t hex(uint32_t c) { return lv_color_hex(c); }

// ---- metric table ---------------------------------------------------------------
// SEC_NONE: this metric has no second line. CPU is the only one — there is
// no host CPU temperature channel, because no user-mode source reports a
// trustworthy package temp (the ACPI zone reads a board sensor tens of
// degrees low). Better a row with one honest number than a second line
// quoting a wrong one.
enum SecKind { SEC_TEMP, SEC_GB, SEC_NONE };
struct Metric {
  const char* name; uint32_t color;
  int pctCh;                 // TC_CH_SYS_*_PCT
  SecKind sec; int aCh, bCh; // TEMP: aCh=temp; GB: aCh=used, bCh=total
};
const Metric kMetrics[4] = {
  { "CPU",  kCpu,  TC_CH_SYS_CPU_PCT,  SEC_NONE, -1, -1 },
  { "RAM",  kRam,  TC_CH_SYS_RAM_PCT,  SEC_GB,   TC_CH_SYS_RAM_USED_GB, TC_CH_SYS_RAM_TOTAL_GB },
  { "GPU",  kGpu,  TC_CH_SYS_GPU_PCT,  SEC_TEMP, TC_CH_SYS_GPU_TEMP_C, -1 },
  { "VRAM", kVram, TC_CH_SYS_VRAM_PCT, SEC_GB,   TC_CH_SYS_VRAM_USED_GB, TC_CH_SYS_VRAM_TOTAL_GB },
};

// ---- widgets + caches -----------------------------------------------------------
struct SystemPage {
  bool bars = false;
  lv_obj_t* ping = nullptr;
  lv_obj_t* pingCaption = nullptr;
  lv_obj_t* pingNotice = nullptr;
  lv_obj_t* scr = nullptr;
  bool pingOn = true;        // what the page is laid out for, not what the sim says now
  lv_obj_t* name[4] = {};
  lv_obj_t* axis[4][5] = {};
  char pingShown[16] = {};
  lv_obj_t* val[4] = {};
  lv_obj_t* sec[4] = {};
  lv_obj_t* chart[4] = {};
  lv_chart_series_t* ser[4] = {};
  uint32_t tickMs = 0;
  int valShown[4] = { INT32_MIN, INT32_MIN, INT32_MIN, INT32_MIN };
  char secShown[4][24] = {};
};
SystemPage s_history, s_bars;
int32_t s_grow = 0;          // SYSTEM's rows: 0 = five rows, kGrown = four taller ones
struct PingHistory {
  lv_obj_t* chart;
  lv_chart_series_t* series;
  lv_obj_t* ticks[5];
  int scale = 100;
} s_ping;

lv_obj_t* mkLabel(lv_obj_t* p, const lv_font_t* f, uint32_t col, const char* t) {
  lv_obj_t* l = lv_label_create(p);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, hex(col), 0);
  lv_label_set_text(l, t);
  return l;
}

void setText(lv_obj_t* l, char* cache, size_t cap, const char* txt) {
  if (strncmp(txt, cache, cap - 1) == 0) return;
  strncpy(cache, txt, cap - 1); cache[cap - 1] = '\0';
  lv_label_set_text(l, txt);
}

lv_obj_t* makeTrace(lv_obj_t* scr, int y, uint32_t color, lv_chart_series_t*& series,
                    lv_obj_t** ticks = nullptr) {
  lv_obj_t* c = lv_chart_create(scr);
  lv_obj_set_size(c, kChartW, kChartH);
  lv_obj_set_pos(c, kChartX, y + 8);
  lv_chart_set_type(c, LV_CHART_TYPE_LINE);
  lv_chart_set_point_count(c, kPoints);
  lv_chart_set_update_mode(c, LV_CHART_UPDATE_MODE_SHIFT);
  lv_chart_set_range(c, LV_CHART_AXIS_PRIMARY_Y, 0, 100);
  lv_chart_set_div_line_count(c, 5, 0);
  lv_obj_set_style_bg_color(c, hex(kPlot), 0);
  lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(c, 0, 0);
  lv_obj_set_style_radius(c, 6, 0);
  lv_obj_set_style_pad_all(c, 0, 0);
  lv_obj_set_style_line_width(c, 2, LV_PART_ITEMS);
  lv_obj_set_style_width(c, 0, LV_PART_INDICATOR);
  lv_obj_set_style_height(c, 0, LV_PART_INDICATOR);
  lv_obj_set_style_line_color(c, hex(kGrid), LV_PART_MAIN);
  lv_obj_set_style_line_width(c, 1, LV_PART_MAIN);
  lv_obj_remove_flag(c, LV_OBJ_FLAG_SCROLLABLE);
  series = lv_chart_add_series(c, hex(color), LV_CHART_AXIS_PRIMARY_Y);
  for (int k = 0; k <= 4; k++) {
    char b[8]; snprintf(b, sizeof(b), "%d", 25 * k);
    lv_obj_t* label = mkLabel(scr, &barlow_semibold_24, kDim, b);
    lv_obj_set_width(label, kYLabW);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(label, kYLabX, y + 8 + kChartH * (4 - k) / 4 - 13);
    if (ticks) ticks[k] = label;
  }
  return c;
}

void addPingSample(int ping) {
  // Advance through missing samples so reconnecting leaves a gap in the line.
  lv_chart_set_next_value(s_ping.chart, s_ping.series, ping < 0 ? LV_CHART_POINT_NONE : ping);
  // Keep spikes in view until they scroll out. Scale in steps to avoid jitter.
  const int32_t* points = lv_chart_get_y_array(s_ping.chart, s_ping.series);
  int scale = 100;
  for (int i = 0; i < kPoints; ++i) {
    if (points[i] == LV_CHART_POINT_NONE) continue;
    while (scale < points[i]) scale *= 2;
  }
  if (scale == s_ping.scale) return;
  s_ping.scale = scale;
  lv_chart_set_range(s_ping.chart, LV_CHART_AXIS_PRIMARY_Y, 0, scale);
  for (int k = 1; k <= 4; ++k)
    lv_label_set_text_fmt(s_ping.ticks[k], "%d", scale / 4 * k);
}

} // namespace

static void growRows(void*, int32_t grow) {
  s_grow = grow;
  auto mix = [grow](int five, int four) { return five + (four - five) * (int)grow / (int)kGrown; };
  SystemPage& s = s_history;
  const int chartH = mix(kChartH, kTallChartH);
  for (int i = 0; i < 4; i++) {
    const int y = kRowTop + mix((i + 1) * kTraceRowH, i * kBarRowH);
    lv_obj_set_pos(s.name[i], kColX, y + 2);
    lv_obj_set_pos(s.val[i], kColX, y + mix(40, 46));
    lv_obj_set_pos(s.sec[i], kColX, y + mix(96, 112));
    lv_obj_set_pos(s.chart[i], kChartX, y + 8);
    lv_obj_set_height(s.chart[i], chartH);
    for (int k = 0; k <= 4; k++)
      lv_obj_set_pos(s.axis[i][k], kYLabX, y + 8 + chartH * (4 - k) / 4 - 13);
  }
}

static lv_obj_t* setupPage(SystemPage& s, bool bars) {
  s.bars = bars;
  lv_obj_t* scr = lv_obj_create(NULL);   // own screen — the deck pager loads it
  lv_obj_set_style_bg_color(scr, hex(kBg), 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
  s.scr = scr;

  lv_obj_t* title = mkLabel(scr, &barlow_semibold_32, kInk, bars ? "SYSTEM / LOAD" : "SYSTEM");
  lv_obj_set_style_text_letter_space(title, 3, 0);
  lv_obj_set_pos(title, kColX + 4, 10);
  lv_obj_t* caption = mkLabel(scr, bars ? &barlow_semibold_24 : &barlow_semibold_32,
                              bars ? kDim : kPing, "SERVER PING");
  lv_obj_set_style_text_letter_space(caption, 1, 0);
  s.pingCaption = caption;
  s.ping = mkLabel(scr, bars ? &barlow_semibold_40 : &barlow_bold_text_56, kInk, "-- ms");
  if (bars) {
    lv_obj_set_pos(caption, kChartX, 22);
    lv_obj_set_pos(s.ping, kChartX + 154, 4);
  } else {
    lv_obj_set_pos(caption, kColX, kRowTop + 2);
    lv_obj_set_pos(s.ping, kColX, kRowTop + 40);
    s_ping.chart = makeTrace(scr, kRowTop, kPing, s_ping.series, s_ping.ticks);
  }
  s.pingNotice = mkLabel(scr, bars ? &barlow_semibold_24 : &barlow_semibold_32, bars ? kInk : kDim,
                         "Not available in this sim");
  if (bars) {
    lv_obj_set_pos(s.pingNotice, kChartX + 154, 22);
  } else {
    lv_obj_set_width(s.pingNotice, kChartW);
    lv_obj_set_style_text_align(s.pingNotice, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(s.pingNotice, kChartX, kRowTop + 40);
  }
  lv_obj_add_flag(s.pingNotice, LV_OBJ_FLAG_HIDDEN);
  lv_obj_t* sub = mkLabel(scr, &barlow_semibold_24, kDim,
                          bars ? "HOST PC  /  LIVE ONLY" : "60 s HISTORY  /  LIVE ONLY");
  lv_obj_set_style_text_letter_space(sub, 1, 0);
  lv_obj_align(sub, LV_ALIGN_TOP_RIGHT, -28, 22);

  for (int i = 0; i < 4; i++) {
    const Metric& m = kMetrics[i];
    const int y = kRowTop + (bars ? i * kBarRowH : (i + 1) * kTraceRowH);

    // Left column: name / big value / secondary detail.
    lv_obj_t* name = mkLabel(scr, bars ? &barlow_semibold_40 : &barlow_semibold_32, m.color, m.name);
    lv_obj_set_style_text_letter_space(name, 1, 0);
    lv_obj_set_pos(name, kColX, y + 2);
    s.name[i] = name;
    s.val[i] = mkLabel(scr, &barlow_bold_text_56, kInk, "--");
    lv_obj_set_pos(s.val[i], kColX, y + (bars ? 46 : 40));
    s.sec[i] = mkLabel(scr, bars ? &barlow_semibold_32 : &barlow_semibold_24, kDim, m.sec == SEC_NONE ? "" : "--");
    lv_obj_set_pos(s.sec[i], kColX, y + (bars ? 112 : 96));

    if (bars) {
      lv_obj_t* bar = lv_bar_create(scr);
      lv_obj_set_pos(bar, kChartX, y + 34);
      lv_obj_set_size(bar, kChartW, 64);
      lv_bar_set_range(bar, 0, 100);
      lv_bar_set_value(bar, 0, LV_ANIM_OFF);
      lv_obj_set_style_bg_color(bar, hex(kPlot), LV_PART_MAIN);
      lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
      lv_obj_set_style_border_width(bar, 0, LV_PART_MAIN);
      lv_obj_set_style_radius(bar, 4, LV_PART_MAIN);
      lv_obj_set_style_pad_all(bar, 0, LV_PART_MAIN);
      lv_obj_set_style_bg_color(bar, hex(m.color), LV_PART_INDICATOR);
      lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_INDICATOR);
      lv_obj_set_style_radius(bar, 4, LV_PART_INDICATOR);
      lv_obj_remove_flag(bar, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_remove_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
      s.chart[i] = bar;
      for (int k = 0; k <= 4; k++) {
        const int x = kChartX + (kChartW - 1) * k / 4;
        lv_obj_t* tick = lv_obj_create(scr);
        lv_obj_remove_style_all(tick);
        lv_obj_set_pos(tick, x, y + 100);
        lv_obj_set_size(tick, 1, 8);
        lv_obj_set_style_bg_color(tick, hex(kGrid), 0);
        lv_obj_set_style_bg_opa(tick, LV_OPA_COVER, 0);
        char b[8]; snprintf(b, sizeof(b), "%d", 25 * k);
        lv_obj_t* label = mkLabel(scr, &barlow_semibold_28, kDim, b);
        lv_obj_set_width(label, 52);
        lv_obj_set_style_text_align(label, k == 0 ? LV_TEXT_ALIGN_LEFT : k == 4 ? LV_TEXT_ALIGN_RIGHT : LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(label, k == 0 ? x : k == 4 ? x - 51 : x - 26, y + 112);
      }
      continue;
    }

    s.chart[i] = makeTrace(scr, y, m.color, s.ser[i], s.axis[i]);
  }

  return scr;
}

static void setHidden(lv_obj_t* o, bool hidden) {
  if (hidden) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
  else        lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
}

static void hidePingReadout(SystemPage& s, bool hidden) {
  setHidden(s.ping, hidden);
  if (s.bars) return;
  setHidden(s_ping.chart, hidden);
  for (lv_obj_t* t : s_ping.ticks) setHidden(t, hidden);
}

// One opacity for everything in the ping section; what is hidden stays hidden.
static void fadePing(void* page, int32_t opa) {
  SystemPage& s = *static_cast<SystemPage*>(page);
  auto set = [opa](lv_obj_t* o) { lv_obj_set_style_opa(o, (lv_opa_t)opa, 0); };
  set(s.pingCaption); set(s.pingNotice); set(s.ping);
  if (s.bars) return;
  set(s_ping.chart);
  for (lv_obj_t* t : s_ping.ticks) set(t);
}

static void animate(void* var, lv_anim_exec_xcb_t exec, int32_t from, int32_t to,
                    uint32_t ms, uint32_t delayMs) {
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, var);
  lv_anim_set_exec_cb(&a, exec);
  lv_anim_set_values(&a, from, to);
  lv_anim_set_duration(&a, ms);
  lv_anim_set_delay(&a, delayMs);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
  lv_anim_start(&a);
}

// A sim that never publishes ping has its section say so, then fade, and on SYSTEM
// the other rows grow into the space; a sim that does publish it runs that back.
// Only on the page being looked at: a section that left unseen would look like a bug.
static void layOutPing(SystemPage& s, bool waiting) {
  const bool on = tcStore.supported(TC_CH_NET_PING_MS);
  if (on == s.pingOn || waiting || lv_screen_active() != s.scr) return;
  s.pingOn = on;
  lv_anim_delete(&s, fadePing);
  if (!s.bars) lv_anim_delete(&s_grow, growRows);
  hidePingReadout(s, !on);
  setHidden(s.pingNotice, on);
  if (!on) {
    fadePing(&s, LV_OPA_COVER);
    animate(&s, fadePing, LV_OPA_COVER, LV_OPA_TRANSP, kFadeMs, kNoticeMs);
    if (!s.bars) animate(&s_grow, growRows, s_grow, kGrown, kGrowMs, kNoticeMs + kFadeMs);
    return;
  }
  const bool makeRoom = !s.bars && s_grow > 0;
  fadePing(&s, LV_OPA_TRANSP);
  if (makeRoom) animate(&s_grow, growRows, s_grow, 0, kGrowMs, 0);
  animate(&s, fadePing, LV_OPA_TRANSP, LV_OPA_COVER, kFadeMs, makeRoom ? kGrowMs : 0);
}

static void tickPage(SystemPage& s, bool waiting) {
  const uint32_t now = millis();
  if (now - s.tickMs < kTickMs) return;
  s.tickMs = now;
  layOutPing(s, waiting);

  // Legacy frames mark every channel present, even an unsupported zero.
  int ping = !waiting && tcStore.presenceKnown() && tcStore.has(TC_CH_NET_PING_MS)
      ? tcStore.getInt(TC_CH_NET_PING_MS) : -1;
  // Five digits fit the readout. Reject corrupt values before LVGL multiplies by height.
  if (ping > 99999) ping = -1;
  char text[16] = "-- ms";
  if (ping >= 0) snprintf(text, sizeof(text), "%d ms", ping);
  setText(s.ping, s.pingShown, sizeof(s.pingShown), text);
  if (!s.bars) addPingSample(ping);

  for (int i = 0; i < 4; i++) {
    const Metric& m = kMetrics[i];
    const int pct = (int)tcStore.getInt(m.pctCh);
    // Presence is separate from value: an idle GPU can legitimately read 0%.
    const bool on = !waiting && tcStore.has(m.pctCh);

    if (on) {
      const int p = pct < 0 ? 0 : pct > 100 ? 100 : pct;
      if (!s.bars) lv_chart_set_next_value(s.chart[i], s.ser[i], p);
      if (pct != s.valShown[i]) {
        s.valShown[i] = pct;
        if (s.bars) lv_bar_set_value(s.chart[i], p, LV_ANIM_OFF);
        char b[8]; snprintf(b, sizeof(b), "%d%%", p);
        lv_label_set_text(s.val[i], b);
        lv_obj_set_style_text_color(s.val[i],
            hex(p >= 90 ? 0xff453a : p >= 75 ? 0xffd60a : kInk), 0);   // load tint
      }
      // Secondary detail.
      char detail[24];
      if (m.sec == SEC_NONE) {
        detail[0] = '\0';
      } else if (m.sec == SEC_TEMP) {
        const int t = (int)tcStore.getInt(m.aCh);
        if (t > 0) snprintf(detail, sizeof(detail), "%d\xC2\xB0""C", t);
        else       snprintf(detail, sizeof(detail), "temp n/a");
      } else {
        const float used = tcStore.getFloat(m.aCh), total = tcStore.getFloat(m.bCh);
        if (total > 0) snprintf(detail, sizeof(detail), "%.1f / %.0f GB", used < 0 ? 0.0f : used, total);
        else           snprintf(detail, sizeof(detail), "-- GB");
      }
      setText(s.sec[i], s.secShown[i], sizeof(s.secShown[i]), detail);
    } else if (s.valShown[i] != INT32_MIN) {
      // Went idle: blank the value + detail, freeze the trace (no phantom 0s).
      s.valShown[i] = INT32_MIN;
      if (s.bars) lv_bar_set_value(s.chart[i], 0, LV_ANIM_OFF);
      lv_label_set_text(s.val[i], "--");
      lv_obj_set_style_text_color(s.val[i], hex(kMiss), 0);
      setText(s.sec[i], s.secShown[i], sizeof(s.secShown[i]), m.sec == SEC_NONE ? "" : "--");
    }
  }
}

lv_obj_t* p4sys_setup() { return setupPage(s_history, false); }
lv_obj_t* p4sys_bars_setup() { return setupPage(s_bars, true); }
void p4sys_tick(bool waiting) {
  tickPage(s_history, waiting);
  tickPage(s_bars, waiting);
}
