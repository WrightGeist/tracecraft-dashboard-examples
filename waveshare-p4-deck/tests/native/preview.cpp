#include <lvgl.h>
#include <cassert>
#include <fstream>
#include <vector>
#include "TraceCraft.h"
uint32_t testMillis=100;
tracecraft::TestStore tracecraft::tcStore;
#include "../../src/ui_p4dash/p4endurance.cpp"

static std::vector<uint8_t> pixels(1280*720*3);
static void flush(lv_display_t* display,const lv_area_t* area,uint8_t* data) {
  for(int y=area->y1;y<=area->y2;y++) for(int x=area->x1;x<=area->x2;x++) {
    int offset=(y*1280+x)*3;
    pixels[offset]=data[2];pixels[offset+1]=data[1];pixels[offset+2]=data[0];data+=3;
  }
  lv_display_flush_ready(display);
}
static void step(bool waiting=false) {
  testMillis+=100;lv_tick_inc(100);tcStore.sequence++;
  p4endurance_tick(waiting);lv_obj_update_layout(screen);lv_refr_now(nullptr);
}
static void save(const char* name) {
  std::ofstream f(name,std::ios::binary);f<<"P6\n1280 720\n255\n";
  f.write((char*)pixels.data(),pixels.size());
}
static void fits(lv_obj_t* obj,const char* value) {
  lv_point_t size;
  lv_text_get_size(&size,value,lv_obj_get_style_text_font(obj,0),0,0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);
  if(size.x>lv_obj_get_width(obj)) {printf("Does not fit: %s (%d > %d)\n",value,(int)size.x,(int)lv_obj_get_width(obj));std::abort();}
}
int main() {
  lv_init();auto* display=lv_display_create(1280,720);
  lv_display_set_color_format(display,LV_COLOR_FORMAT_RGB888);
  static uint8_t buffer[1280*80*3];
  lv_display_set_buffers(display,buffer,nullptr,sizeof(buffer),LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(display,flush);lv_screen_load(p4endurance_setup());
  auto& s=tcStore;
  s.set(TC_CH_CLASS_POSITION,3);s.set(TC_CH_CLASS_POSITIONS_TOTAL,13);s.set(TC_CH_LAP_NUM,28);
  s.set(TC_CH_FLAG,"green");s.set(TC_CH_GEAR,"4");s.set(TC_CH_SPEED_KMH,218);s.set(TC_CH_RPM,7420);s.set(TC_CH_RPM_SHIFT,8500);
  s.set(TC_CH_TC_LEVEL,3);s.set(TC_CH_ABS_LEVEL,2);s.set(TC_CH_LAP_DELTA,-0.284);s.set(TC_CH_LAST_LAP_STR,"1:48.240");s.set(TC_CH_BRAKE_BIAS_PCT,52.4);
  s.set(TC_CH_AHEAD_NAME,"A. MARTIN");s.set(TC_CH_AHEAD_CLS,"GT3");s.set(TC_CH_AHEAD_GAP,1.842);s.set(TC_CH_AHEAD_LAPS_DOWN,0.0);
  s.set(TC_CH_BEHIND_NAME,"J. WEBER");s.set(TC_CH_BEHIND_CLS,"GT3");s.set(TC_CH_BEHIND_GAP,0.936);s.set(TC_CH_BEHIND_LAPS_DOWN,0.0);
  s.set(TC_CH_CAR_AHEAD_M,43);s.set(TC_CH_CAR_BEHIND_M,18);
  s.set(TC_CH_FUEL_LITERS,42.8);s.set(TC_CH_FUEL_PER_LAP,3.01);s.set(TC_CH_FUEL_LAPS_LEFT,14.2);
  s.set(TC_CH_VIRTUAL_ENERGY_PCT,68);s.set(TC_CH_SESSION_TIME_LEFT,1320);s.set(TC_CH_SESSION_LAPS_LEFT,12);
  s.set(TC_CH_IN_PIT,0.0);step();step();save("endurance-track.ppm");
  assert(!strcmp(lv_label_get_text(marginValue),"+2.2"));
  fits(gear,"N");fits(speed,"399");fits(position,"P100 / 100 CLS");fits(lap,"LAP 999");
  fits(context,"SERVICE ACTIVE");fits(context,"LIMITER OFF");
  s.set(TC_CH_SESSION_TIME_LEFT,86399);step();fits(timeValue,"23:59:59");
  s.set(TC_CH_SESSION_TIME_LEFT,1320);step();
  fits(fuelDetail,"142.8 L / 13.01 L/LAP");fits(absLabel,"ABS OFF");
  fits(nearAhead,"999 m ahead");fits(nearBehind,"999 m back");
  s.set(TC_CH_FUEL_LAPS_LEFT,0.7);s.set(TC_CH_FLAG,"yellow");step();save("endurance-low-fuel.ppm");
  assert(!strcmp(lv_label_get_text(notice),"LOW FUEL"));
  s.set(TC_CH_PIT_ENTRY,1);s.set(TC_CH_PIT_LIMITER,0.0);s.set(TC_CH_SPEED_KMH,72);step();save("endurance-pit-entry.ppm");
  assert(!strcmp(lv_label_get_text(paceCaption),"PIT ENTRY"));assert(!strcmp(lv_label_get_text(context),"LIMITER OFF"));
  s.set(TC_CH_PIT_ENTRY,0.0);s.set(TC_CH_IN_PIT,1);s.set(TC_CH_IN_PIT_BOX,1);s.set(TC_CH_PIT_SERVICE_ACTIVE,1);
  s.set(TC_CH_PIT_WAIT_S,32);s.set(TC_CH_PIT_LIMITER,1);s.set(TC_CH_SPEED_KMH,0.0);s.set(TC_CH_GEAR,"N");step();save("endurance-service.ppm");
  assert(!strcmp(lv_label_get_text(paceCaption),"REPAIR HOLD"));
  s.set(TC_CH_PIT_WAIT_S,0.0);step();assert(!strcmp(lv_label_get_text(pace),"SERVICE ACTIVE"));
  s.set(TC_CH_PENALTY_DUE,"Drive-through");step();save("endurance-penalty.ppm");
  assert(strstr(lv_label_get_text(notice),"PENALTY"));
  s.set(TC_CH_AHEAD_LAPS_DOWN,2);step();assert(!strcmp(lv_label_get_text(aheadGap),"2 LAPS"));
  s.present[TC_CH_AHEAD_LAPS_DOWN]=false;s.present[TC_CH_AHEAD_GAP_STR]=false;
  step();assert(!strcmp(lv_label_get_text(aheadGap),"--"));
  s.set(TC_CH_TC_PULSED,1);step();assert(lv_obj_get_style_bg_opa(tc,0)==LV_OPA_COVER);
  s.set(TC_CH_TC_PULSED,0.0);step();step();assert(lv_obj_get_style_bg_opa(tc,0)==LV_OPA_TRANSP);
  s.present.fill(false);step();save("endurance-missing.ppm");
  assert(!strcmp(lv_label_get_text(rangeValue),"--"));assert(!strcmp(lv_label_get_text(marginValue),"--"));
  testMillis+=1600;p4endurance_tick(false);assert(!strcmp(lv_label_get_text(context),"NO DATA"));
  puts("Native LVGL state and layout checks passed");
}
