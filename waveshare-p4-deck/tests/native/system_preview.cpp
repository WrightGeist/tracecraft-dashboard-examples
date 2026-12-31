#include <lvgl.h>
#include <cassert>
#include <fstream>
#include <vector>
#include "TraceCraft.h"
uint32_t testMillis=100;
tracecraft::TestStore tracecraft::tcStore;
using tracecraft::tcStore;
#include "../../src/ui_p4sys/p4sys.cpp"

static std::vector<uint8_t> pixels(1280*720*3);
static void flush(lv_display_t* display,const lv_area_t* area,uint8_t* data) {
  for(int y=area->y1;y<=area->y2;y++) for(int x=area->x1;x<=area->x2;x++) {
    int offset=(y*1280+x)*3;
    pixels[offset]=data[2];pixels[offset+1]=data[1];pixels[offset+2]=data[0];data+=3;
  }
  lv_display_flush_ready(display);
}

static void step(bool waiting=false) {
  testMillis+=500; lv_tick_inc(500); p4sys_tick(waiting); lv_refr_now(nullptr);
}
static void save(const char* name) {
  lv_refr_now(nullptr);
  std::ofstream f(name,std::ios::binary); f<<"P6\n1280 720\n255\n";
  f.write((char*)pixels.data(),pixels.size());
}
// Run LVGL's own clock, so animations move.
static void run(int ms) {
  for (int t=0; t<ms; t+=20) { testMillis+=20; lv_tick_inc(20); p4sys_tick(false); lv_timer_handler(); }
}
static bool hidden(lv_obj_t* o) { return lv_obj_has_flag(o,LV_OBJ_FLAG_HIDDEN); }
static int chartY(int i) { lv_obj_update_layout(s_history.scr); return lv_obj_get_y(s_history.chart[i]); }
static int chartH(int i) { lv_obj_update_layout(s_history.scr); return lv_obj_get_height(s_history.chart[i]); }
static void checkSupport() {
  constexpr int five=kRowTop+kTraceRowH+8, four=kRowTop+8;
  lv_screen_load(s_history.scr); tcStore.set(TC_CH_NET_PING_MS,42); run(1000);
  assert(chartY(0)==five && chartH(0)==kChartH && !hidden(s_ping.chart));
  // No sim running: nothing moves behind the wait card.
  tcStore.unsupported[TC_CH_NET_PING_MS]=true; tcStore.present[TC_CH_NET_PING_MS]=false;
  step(true); assert(s_history.pingOn && hidden(s_history.pingNotice));
  // The notice stands while the rows wait, then they take the space.
  run(1000); save("ping-1-notice.ppm");
  assert(!hidden(s_history.pingNotice) && hidden(s_ping.chart) && hidden(s_history.ping));
  assert(chartY(0)==five);
  assert(s_bars.pingOn);                 // the page nobody is looking at has not moved
  run(2600); save("ping-2-growing.ppm");
  assert(chartY(0)<five && chartY(0)>four);
  run(1500); save("ping-3-grown.ppm");
  assert(chartY(0)==four && chartH(0)==kTallChartH && chartY(3)+chartH(3)<720);
  assert(lv_obj_get_style_opa(s_history.pingNotice,LV_PART_MAIN)==LV_OPA_TRANSP);
  assert(lv_obj_get_style_opa(s_history.pingCaption,LV_PART_MAIN)==LV_OPA_TRANSP);
  // The other page tells it when it is opened.
  lv_screen_load(s_bars.scr); run(1000); save("ping-4-load-notice.ppm");
  assert(!s_bars.pingOn && !hidden(s_bars.pingNotice));
  // A sim with ping puts it back.
  lv_screen_load(s_history.scr);
  tcStore.unsupported[TC_CH_NET_PING_MS]=false; tcStore.set(TC_CH_NET_PING_MS,42); run(2000);
  save("ping-5-back.ppm");
  assert(chartY(0)==five && chartH(0)==kChartH && !hidden(s_ping.chart) && hidden(s_history.pingNotice));
  assert(lv_obj_get_style_opa(s_ping.chart,LV_PART_MAIN)==LV_OPA_COVER);
  // Changing sims halfway through leaves nothing half-moved.
  tcStore.unsupported[TC_CH_NET_PING_MS]=true; run(3500);
  assert(chartY(0)<five && chartY(0)>four);
  tcStore.unsupported[TC_CH_NET_PING_MS]=false; run(5000);
  assert(chartY(0)==five && !hidden(s_history.ping));
  assert(lv_obj_get_style_opa(s_history.ping,LV_PART_MAIN)==LV_OPA_COVER);
}
static void checkPing(const char* expected) {
  assert(!strcmp(lv_label_get_text(s_bars.ping),expected));
  assert(!strcmp(lv_label_get_text(s_history.ping),expected));
  const int next = lv_chart_get_x_start_point(s_ping.chart, s_ping.series);
  const auto* points = lv_chart_get_y_array(s_ping.chart, s_ping.series);
  const int sample = points[(next + kPoints - 1) % kPoints];
  assert(sample == (expected[0]=='-' ? LV_CHART_POINT_NONE : atoi(expected)));
}
int main() {
  lv_init(); auto* display=lv_display_create(1280,720);
  lv_display_set_color_format(display,LV_COLOR_FORMAT_RGB888);
  static uint8_t buffer[1280*80*3];
  lv_display_set_buffers(display,buffer,nullptr,sizeof(buffer),LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(display,flush);
  auto* history = p4sys_setup(); lv_screen_load(p4sys_bars_setup());
  step(); checkPing("-- ms");
  tcStore.set(TC_CH_NET_PING_MS,42);
  tcStore.set(TC_CH_SYS_CPU_PCT,42); tcStore.set(TC_CH_SYS_RAM_PCT,67);
  tcStore.set(TC_CH_SYS_GPU_PCT,96); tcStore.set(TC_CH_SYS_VRAM_PCT,78);
  tcStore.set(TC_CH_SYS_RAM_USED_GB,21.4); tcStore.set(TC_CH_SYS_RAM_TOTAL_GB,32);
  tcStore.set(TC_CH_SYS_GPU_TEMP_C,72);
  tcStore.set(TC_CH_SYS_VRAM_USED_GB,12.5); tcStore.set(TC_CH_SYS_VRAM_TOTAL_GB,16);
  step(); checkPing("42 ms");
  std::ofstream f("system-load.ppm",std::ios::binary); f<<"P6\n1280 720\n255\n";
  f.write((char*)pixels.data(),pixels.size()); f.close();
  // Build a minute of history with the other screen active, including two spikes.
  for (int i=0; i<kPoints-1; ++i) {
    int ping = 38 + (i*17 % 11) + (int)(6*sin(i*0.16));
    if (i>=34 && i<=38) ping += 120 - 42*abs(i-36);
    if (i>=84 && i<=88) ping += 65 - 25*abs(i-86);
    tcStore.set(TC_CH_NET_PING_MS,ping);
    tcStore.set(TC_CH_SYS_CPU_PCT,40+8*sin(i*0.2)+i*17%9);
    tcStore.set(TC_CH_SYS_RAM_PCT,62+i/20);
    tcStore.set(TC_CH_SYS_GPU_PCT,92+5*sin(i*0.36));
    tcStore.set(TC_CH_SYS_VRAM_PCT,76+i/40);
    step();
  }
  lv_screen_load(history);
  tcStore.set(TC_CH_SYS_CPU_PCT,42);
  tcStore.set(TC_CH_NET_PING_MS,42); step(); checkPing("42 ms");
  assert(s_ping.scale==200);
  assert(!strcmp(lv_label_get_text(s_ping.ticks[4]),"200"));
  std::ofstream historyFile("system-history.ppm",std::ios::binary);
  historyFile<<"P6\n1280 720\n255\n";
  historyFile.write((char*)pixels.data(),pixels.size());
  checkSupport();
  tcStore.set(TC_CH_NET_PING_MS,1234); step(); checkPing("1234 ms");
  assert(s_ping.scale==1600);
  tcStore.set(TC_CH_NET_PING_MS,0.0); step(); checkPing("0 ms");
  for (int i=1; i<kPoints-1; ++i) step();
  assert(s_ping.scale==1600);
  step(); assert(s_ping.scale==100);
  assert(!strcmp(lv_label_get_text(s_ping.ticks[2]),"50"));
  tcStore.known=false; step(); checkPing("-- ms");
  tcStore.known=true;
  tcStore.set(TC_CH_NET_PING_MS,78); step(); checkPing("78 ms");
  tcStore.present[TC_CH_NET_PING_MS]=false; step(); checkPing("-- ms");
  tcStore.set(TC_CH_NET_PING_MS,INT32_MAX-1); step(); checkPing("-- ms");
  assert(s_ping.scale==100);
  assert(lv_bar_get_value(s_bars.chart[0])==42);
  assert(!strcmp(lv_label_get_text(s_history.val[0]),"42%"));
  tcStore.set(TC_CH_SYS_CPU_PCT,0.0); step();
  assert(lv_bar_get_value(s_bars.chart[0])==0);
  assert(!strcmp(lv_label_get_text(s_bars.val[0]),"0%"));
  tcStore.set(TC_CH_SYS_CPU_PCT,120); step();
  assert(lv_bar_get_value(s_bars.chart[0])==100);
  tcStore.present[TC_CH_SYS_CPU_PCT]=false; step();
  assert(lv_bar_get_value(s_bars.chart[0])==0);
  assert(!strcmp(lv_label_get_text(s_bars.val[0]),"--"));
  tcStore.set(TC_CH_NET_PING_MS,25); step(); checkPing("25 ms");
  step(true); checkPing("-- ms"); assert(lv_bar_get_value(s_bars.chart[2])==0);
  assert(!strcmp(lv_label_get_text(s_bars.val[2]),"--"));
  puts("System load and ping history, scaling, gaps, zero and disconnect checks passed");
}
