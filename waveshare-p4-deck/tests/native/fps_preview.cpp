#include <lvgl.h>
#include <cassert>
#include <fstream>
#include <vector>
#include "TraceCraft.h"
uint32_t testMillis=100;
tracecraft::TestStore tracecraft::tcStore;
using tracecraft::tcStore;
#include "../../src/ui_p4fps/p4fps.cpp"

static std::vector<uint8_t> pixels(1280*720*3);
static void flush(lv_display_t* display,const lv_area_t* area,uint8_t* data) {
  for(int y=area->y1;y<=area->y2;y++) for(int x=area->x1;x<=area->x2;x++) {
    int offset=(y*1280+x)*3;
    pixels[offset]=data[2];pixels[offset+1]=data[1];pixels[offset+2]=data[0];data+=3;
  }
  lv_display_flush_ready(display);
}


int main() {
  lv_init(); auto* display=lv_display_create(1280,720);
  lv_display_set_color_format(display,LV_COLOR_FORMAT_RGB888);
  static uint8_t buffer[1280*80*3];
  lv_display_set_buffers(display,buffer,nullptr,sizeof(buffer),LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(display,flush);
  lv_screen_load(p4fps_setup());
  for(int i=0;i<240;i++) {
    tcStore.set(TC_CH_GAME_FPS,110+(i%31)); testMillis+=250; lv_tick_inc(250); p4fps_tick(false);
  }
  lv_refr_now(nullptr);
  std::ofstream f("fps.ppm",std::ios::binary); f<<"P6\n1280 720\n255\n";
  f.write((char*)pixels.data(),pixels.size());
}
