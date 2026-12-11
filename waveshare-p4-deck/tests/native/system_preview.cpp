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
int main() {
  lv_init(); auto* display=lv_display_create(1280,720);
  lv_display_set_color_format(display,LV_COLOR_FORMAT_RGB888);
  static uint8_t buffer[1280*80*3];
  lv_display_set_buffers(display,buffer,nullptr,sizeof(buffer),LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(display,flush);
  auto* history = p4sys_setup(); lv_screen_load(p4sys_bars_setup());
  tcStore.set(TC_CH_SYS_CPU_PCT,42); tcStore.set(TC_CH_SYS_RAM_PCT,67);
  tcStore.set(TC_CH_SYS_GPU_PCT,96); tcStore.set(TC_CH_SYS_VRAM_PCT,78);
  tcStore.set(TC_CH_SYS_RAM_USED_GB,21.4); tcStore.set(TC_CH_SYS_RAM_TOTAL_GB,32);
  tcStore.set(TC_CH_SYS_GPU_TEMP_C,72);
  tcStore.set(TC_CH_SYS_VRAM_USED_GB,12.5); tcStore.set(TC_CH_SYS_VRAM_TOTAL_GB,16);
  step();
  std::ofstream f("system-load.ppm",std::ios::binary); f<<"P6\n1280 720\n255\n";
  f.write((char*)pixels.data(),pixels.size()); f.close();
  lv_screen_load(history); step();
  std::ofstream historyFile("system-history.ppm",std::ios::binary);
  historyFile<<"P6\n1280 720\n255\n";
  historyFile.write((char*)pixels.data(),pixels.size());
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
  step(true); assert(lv_bar_get_value(s_bars.chart[2])==0);
  assert(!strcmp(lv_label_get_text(s_bars.val[2]),"--"));
  puts("System history/bar live, zero, clamp, missing and disconnect checks passed");
}
