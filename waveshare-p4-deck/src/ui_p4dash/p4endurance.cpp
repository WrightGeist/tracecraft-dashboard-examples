// 1280x720 endurance instruments. Regions stay fixed as pit context changes.
#include <Arduino.h>
#include <TraceCraft.h>
#include <lvgl.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "p4endurance.h"
#include "endurance_logic.h"
#include "tc_generated.h"

using namespace tracecraft;
LV_FONT_DECLARE(barlow_semibold_28);
LV_FONT_DECLARE(barlow_semibold_32);
LV_FONT_DECLARE(barlow_semibold_40);
LV_FONT_DECLARE(barlow_bold_text_56);
LV_FONT_DECLARE(barlow_bold_text_80);
LV_FONT_DECLARE(barlow_bold_time_120);
LV_FONT_DECLARE(barlow_bold_240);

namespace {
constexpr uint32_t BG=0x0c0e11, PANEL=0x14181e, INK=0xeff2f6, DIM=0xa8b2bf;
constexpr uint32_t LINE=0x303844, GREEN=0x72dfa0, AMBER=0xffc36e, RED=0xff6262, BLUE=0x77c8f5;
lv_obj_t *screen, *position, *lap, *flagText, *flagCloth, *flagPole, *checks[8];
lv_obj_t *gear, *speed, *rpm, *tc, *absLabel, *rpmLights[28];
lv_obj_t *paceCaption, *pace, *paceUnit, *context, *secondary, *notice;
lv_obj_t *aheadGap, *behindGap, *aheadName, *behindName, *aheadClass, *behindClass, *nearAhead, *nearBehind;
lv_obj_t *rangeValue, *fuelDetail, *energyValue, *energyFill, *timeValue, *lapsValue, *marginValue;
bool live=false, active=false;
uint32_t lastFrame=0, frameAt=0, tickAt=0, tcAt=0, absAt=0;
bool tcHeld=false, absHeld=false;
endurance::PitState pitState;

void color(lv_obj_t* obj, uint32_t value) {
  const lv_color_t c=lv_color_hex(value);
  if (!lv_color_eq(lv_obj_get_style_text_color(obj,0),c)) lv_obj_set_style_text_color(obj,c,0);
}
void fill(lv_obj_t* obj,uint32_t value) {
  const lv_color_t c=lv_color_hex(value);
  if (!lv_color_eq(lv_obj_get_style_bg_color(obj,0),c)) lv_obj_set_style_bg_color(obj,c,0);
}
void hide(lv_obj_t* obj,bool value) {
  if (lv_obj_has_flag(obj,LV_OBJ_FLAG_HIDDEN)!=value) {
    if(value) lv_obj_add_flag(obj,LV_OBJ_FLAG_HIDDEN); else lv_obj_remove_flag(obj,LV_OBJ_FLAG_HIDDEN);
  }
}
void text(lv_obj_t* obj,const char* value,uint32_t tint=INK) {
  if (strcmp(lv_label_get_text(obj),value)) lv_label_set_text(obj,value);
  color(obj,tint);
}
lv_obj_t* box(lv_obj_t* parent,int x,int y,int w,int h,uint32_t tint) {
  auto* obj=lv_obj_create(parent); lv_obj_remove_style_all(obj);
  lv_obj_set_pos(obj,x,y); lv_obj_set_size(obj,w,h);
  lv_obj_set_style_bg_opa(obj,LV_OPA_COVER,0); fill(obj,tint);
  lv_obj_remove_flag(obj,LV_OBJ_FLAG_CLICKABLE); lv_obj_remove_flag(obj,LV_OBJ_FLAG_SCROLLABLE);
  return obj;
}
lv_obj_t* label(int x,int y,int w,const lv_font_t* font,const char* value="--",uint32_t tint=INK,lv_text_align_t align=LV_TEXT_ALIGN_LEFT) {
  auto* obj=lv_label_create(screen); lv_obj_set_pos(obj,x,y); lv_obj_set_width(obj,w);
  lv_obj_set_style_text_font(obj,font,0); lv_obj_set_style_text_align(obj,align,0);
  lv_label_set_long_mode(obj,LV_LABEL_LONG_DOT); text(obj,value,tint); return obj;
}
void caption(int x,int y,int w,const char* value) { label(x,y,w,&barlow_semibold_28,value,DIM); }
bool has(uint8_t channel) { return live && tcStore.has(channel); }
bool yes(uint8_t channel) { return has(channel) && tcStore.getBool(channel); }
float number(uint8_t channel) { return has(channel) ? tcStore.getFloat(channel) : NAN; }
float integer(uint8_t channel) { return has(channel) ? static_cast<float>(tcStore.getInt(channel)) : NAN; }
const char* string(uint8_t channel) { return has(channel) ? tcStore.getStr(channel) : ""; }
void numeric(lv_obj_t* obj,float value,const char* format,uint32_t tint=INK,bool signedValue=false) {
  char b[48];
  if (std::isfinite(value) && (signedValue || value>=0)) snprintf(b,sizeof(b),format,value);
  else snprintf(b,sizeof(b),"--");
  text(obj,b,std::isfinite(value) ? tint : DIM);
}
void distance(lv_obj_t* obj,float meters,const char* direction) {
  char b[40];
  if(!endurance::valid(meters)) snprintf(b,sizeof(b),"-- %s",direction);
  else if(meters>=1000) snprintf(b,sizeof(b),">1 km %s",direction);
  else snprintf(b,sizeof(b),"%.0f m %s",meters,direction);
  text(obj,b);
}
void setting(lv_obj_t* obj,const char* name,uint8_t channel) {
  char b[32];
  if (!has(channel)) snprintf(b,sizeof(b),"%s --",name);
  else if(tcStore.getInt(channel)==0) snprintf(b,sizeof(b),"%s OFF",name);
  else snprintf(b,sizeof(b),"%s %ld",name,(long)tcStore.getInt(channel));
  text(obj,b);
}
void intervention(lv_obj_t* obj,bool pulse,uint32_t now,uint32_t& at,bool& held) {
  if(pulse) {at=now;held=true;}
  if(!live || (held && now-at>=180)) held=false;
  lv_opa_t opacity=held ? LV_OPA_COVER : LV_OPA_TRANSP;
  if(lv_obj_get_style_bg_opa(obj,0)!=opacity) lv_obj_set_style_bg_opa(obj,opacity,0);
  fill(obj,BLUE); color(obj,held?BG:INK);
}
void flags() {
  const char* flag=string(TC_CH_FLAG);
  uint32_t tint=DIM; const char* name=""; bool shown=*flag, check=false;
  if(!has(TC_CH_FLAG)) { name="FLAG --";shown=false; }
  else if(!strcmp(flag,"green")) tint=GREEN;
  else if(!strcmp(flag,"yellow")) {tint=AMBER;name="YELLOW";}
  else if(!strcmp(flag,"blue")) {tint=BLUE;name="BLUE";}
  else if(!strcmp(flag,"red")) {tint=RED;name="RED";}
  else if(!strcmp(flag,"white")) tint=INK;
  else if(!strcmp(flag,"black")) {tint=0x080808;name="BLACK";}
  else if(!strcmp(flag,"checkered")) {tint=INK;check=true;}
  else if(!strcmp(flag,"penalty") || !strcmp(flag,"orange")) {tint=AMBER;name="WARNING";}
  else if(*flag) {tint=0xc799ff;name="FLAG ?";}
  text(flagText,name,tint==0x080808?INK:tint);
  hide(flagCloth,!shown);hide(flagPole,!shown);fill(flagCloth,tint);fill(flagPole,DIM);
  for(auto* cell:checks) hide(cell,!check || !shown);
}
void rival(int row) {
  uint8_t nameCh=row?TC_CH_BEHIND_NAME:TC_CH_AHEAD_NAME;
  uint8_t classCh=row?TC_CH_BEHIND_CLS:TC_CH_AHEAD_CLS;
  uint8_t gapCh=row?TC_CH_BEHIND_GAP:TC_CH_AHEAD_GAP;
  uint8_t lapsCh=row?TC_CH_BEHIND_LAPS_DOWN:TC_CH_AHEAD_LAPS_DOWN;
  uint8_t fallbackCh=row?TC_CH_BEHIND_GAP_STR:TC_CH_AHEAD_GAP_STR;
  char b[40]; const char* name=string(nameCh);
  if(*name) endurance::gap(b,sizeof(b),number(gapCh),has(lapsCh)?tcStore.getInt(lapsCh):0,has(lapsCh),string(fallbackCh));
  else snprintf(b,sizeof(b),"--");
  text(row?behindGap:aheadGap,b);
  text(row?behindName:aheadName,*name?name:"--");
  text(row?behindClass:aheadClass,*name?string(classCh):"",DIM);
}
}

lv_obj_t* p4endurance_setup() {
  screen=lv_obj_create(nullptr);lv_obj_remove_style_all(screen);
  lv_obj_set_size(screen,1280,720);lv_obj_set_style_bg_opa(screen,LV_OPA_COVER,0);fill(screen,BG);
  lv_obj_remove_flag(screen,LV_OBJ_FLAG_SCROLLABLE);
  position=label(28,12,385,&barlow_bold_text_56);
  lap=label(446,12,270,&barlow_bold_text_56);
  flagText=label(894,18,284,&barlow_semibold_40,"",DIM,LV_TEXT_ALIGN_RIGHT);
  flagPole=box(screen,1200,16,4,43,DIM);flagCloth=box(screen,1204,16,44,30,GREEN);
  for(int i=0;i<8;i++) checks[i]=box(flagCloth,(i%4)*11,(i/4)*15,11,15,(i+(i/4))%2?BG:INK);
  box(screen,28,72,1220,1,LINE);
  for(int i=0;i<28;i++) rpmLights[i]=box(screen,28+i*44,90,35,10,LINE);
  box(screen,310,120,1,360,LINE);box(screen,906,120,1,360,LINE);
  gear=label(28,142,145,&barlow_bold_240);
  caption(180,247,100,"RPM");rpm=label(169,284,111,&barlow_semibold_40,"--",INK,LV_TEXT_ALIGN_RIGHT);
  box(screen,28,350,252,1,LINE);
  speed=label(28,367,195,&barlow_bold_text_80);
  label(223,409,72,&barlow_semibold_28,"km/h",DIM);
  tc=label(28,449,128,&barlow_semibold_32);absLabel=label(165,449,132,&barlow_semibold_32);
  paceCaption=label(346,120,528,&barlow_semibold_32,"VS BEST",DIM);
  pace=label(346,173,528,&barlow_bold_time_120);
  paceUnit=label(780,249,94,&barlow_semibold_32,"",DIM,LV_TEXT_ALIGN_RIGHT);
  secondary=label(346,290,528,&barlow_semibold_40,"",DIM);
  context=label(346,352,528,&barlow_bold_text_56,"");
  notice=label(346,414,528,&barlow_semibold_32,"");
  caption(938,120,310,"ORDER");caption(938,169,100,"AHEAD");
  aheadGap=label(1040,159,208,&barlow_bold_text_56,"--",INK,LV_TEXT_ALIGN_RIGHT);
  aheadName=label(938,218,218,&barlow_semibold_32);aheadClass=label(1162,223,86,&barlow_semibold_28,"",DIM,LV_TEXT_ALIGN_RIGHT);
  box(screen,938,270,310,1,LINE);caption(938,304,100,"BEHIND");
  behindGap=label(1040,294,208,&barlow_bold_text_56,"--",INK,LV_TEXT_ALIGN_RIGHT);
  behindName=label(938,353,218,&barlow_semibold_32);behindClass=label(1162,358,86,&barlow_semibold_28,"",DIM,LV_TEXT_ALIGN_RIGHT);
  box(screen,938,405,310,1,LINE);caption(938,418,310,"ON TRACK");
  nearAhead=label(938,451,155,&barlow_semibold_28);nearBehind=label(1100,451,148,&barlow_semibold_28,"--",INK,LV_TEXT_ALIGN_RIGHT);
  box(screen,0,508,1280,212,PANEL);box(screen,0,508,1280,1,LINE);
  for(int x:{336,640,968}) box(screen,x,536,1,160,LINE);
  caption(28,536,300,"FUEL / LAPS");rangeValue=label(28,575,300,&barlow_bold_text_80);
  fuelDetail=label(28,666,300,&barlow_semibold_28);
  caption(368,536,264,"ENERGY / %");energyValue=label(368,575,250,&barlow_bold_text_80);
  box(screen,368,679,238,10,LINE);energyFill=box(screen,368,679,1,10,INK);
  caption(672,536,280,"RACE LEFT");timeValue=label(672,575,280,&barlow_bold_text_80);
  lapsValue=label(672,666,280,&barlow_semibold_28);
  caption(1000,536,252,"FUEL MARGIN");marginValue=label(1000,575,248,&barlow_bold_text_80);
  label(1000,666,248,&barlow_semibold_28,"EST. LAPS",DIM);
  return screen;
}

void p4endurance_tick(bool waiting) {
  uint32_t now=millis();
  if(lv_screen_active()!=screen) {active=false;pitState.reset();return;}
  if(!active) {active=true;lastFrame=tcStore.frames();frameAt=now;live=false;tcHeld=absHeld=false;}
  if(tcStore.frames()!=lastFrame) {lastFrame=tcStore.frames();frameAt=now;live=!waiting;}
  if(waiting || now-frameAt>1500) live=false;
  if(now-tickAt<50) return; tickAt=now;
  char b[96],a[40],c[40];
  const bool classKnown=has(TC_CH_CLASS_POSITION) && tcStore.getInt(TC_CH_CLASS_POSITION)>0;
  float pos=integer(classKnown?TC_CH_CLASS_POSITION:TC_CH_POSITION);
  float total=integer(classKnown?TC_CH_CLASS_POSITIONS_TOTAL:TC_CH_POSITIONS_TOTAL);
  if(endurance::valid(pos) && pos>0) {
    if(endurance::valid(total) && total>0) snprintf(b,sizeof(b),"P%.0f / %.0f %s",pos,total,classKnown?"CLS":"OVR");
    else snprintf(b,sizeof(b),"P%.0f %s",pos,classKnown?"CLS":"OVR");
  } else snprintf(b,sizeof(b),"P--");
  text(position,b);numeric(lap,integer(TC_CH_LAP_NUM),"LAP %.0f");flags();
  const char* g=string(TC_CH_GEAR);
  bool gearValid=strlen(g)==1 && ((*g>='0' && *g<='9') || *g=='N' || *g=='R' || *g=='-');
  text(gear,gearValid?g:"-");numeric(speed,integer(TC_CH_SPEED_KMH),"%.0f");numeric(rpm,integer(TC_CH_RPM),"%.0f");
  float rpmNow=integer(TC_CH_RPM), shift=integer(TC_CH_RPM_SHIFT);
  if(!endurance::valid(shift) || shift<=0) shift=integer(TC_CH_RPM_MAX)*0.93f;
  int lit=0; bool atShift=false;
  if(endurance::valid(rpmNow) && endurance::valid(shift) && shift>0) {
    lit=(int)fmaxf(0,fminf(28,(rpmNow/shift-0.65f)/0.35f*28));atShift=rpmNow>=shift;
  }
  for(int i=0;i<28;i++) fill(rpmLights[i],atShift?BLUE:(i<lit?(i<18?GREEN:(i<24?AMBER:RED)):LINE));
  setting(tc,"TC",TC_CH_TC_LEVEL);setting(absLabel,"ABS",TC_CH_ABS_LEVEL);
  intervention(tc,yes(TC_CH_TC_ACTIVE)||yes(TC_CH_TC_PULSED),now,tcAt,tcHeld);
  intervention(absLabel,yes(TC_CH_ABS_ACTIVE)||yes(TC_CH_ABS_PULSED),now,absAt,absHeld);
  rival(0);rival(1);
  distance(nearAhead,number(TC_CH_CAR_AHEAD_M),"ahead");distance(nearBehind,number(TC_CH_CAR_BEHIND_M),"back");
  float fuel=number(TC_CH_FUEL_LITERS),burn=number(TC_CH_FUEL_PER_LAP);
  float range=endurance::fuelRange(number(TC_CH_FUEL_LAPS_LEFT),fuel,burn);
  numeric(rangeValue,range,"~%.1f",endurance::valid(range)&&range<=1?RED:INK);
  if(endurance::valid(fuel)) snprintf(a,sizeof(a),"%.1f L",fuel);else snprintf(a,sizeof(a),"-- L");
  if(endurance::valid(burn)) snprintf(c,sizeof(c),"%.2f L/LAP",burn);else snprintf(c,sizeof(c),"-- L/LAP");
  snprintf(b,sizeof(b),"%s / %s",a,c);text(fuelDetail,b,DIM);
  float energy=number(TC_CH_VIRTUAL_ENERGY_PCT);if(energy>100) energy=NAN;
  numeric(energyValue,energy,"%.0f",endurance::valid(energy)&&energy<=5?AMBER:INK);
  hide(energyFill,!endurance::valid(energy) || energy==0);
  if(endurance::valid(energy)) {int width=(int)(238*energy/100);lv_obj_set_width(energyFill,width>0?width:1);fill(energyFill,energy<=5?AMBER:INK);}
  endurance::duration(b,sizeof(b),number(TC_CH_SESSION_TIME_LEFT));
  const lv_font_t* clockFont=strlen(b)>7?&barlow_bold_text_56:&barlow_bold_text_80;
  if(lv_obj_get_style_text_font(timeValue,0)!=clockFont) lv_obj_set_style_text_font(timeValue,clockFont,0);
  text(timeValue,b);
  float lapsLeft=integer(TC_CH_SESSION_LAPS_LEFT);numeric(lapsValue,lapsLeft,"~%.0f LAPS",DIM);
  float margin=endurance::fuelMargin(range,lapsLeft);
  numeric(marginValue,margin,"%+.1f",std::isfinite(margin)&&margin<0?AMBER:INK,true);
  endurance::PitInput input{has(TC_CH_IN_PIT),yes(TC_CH_IN_PIT),yes(TC_CH_PIT_ENTRY),yes(TC_CH_IN_PIT_BOX),yes(TC_CH_PIT_SERVICE_ACTIVE)};
  auto pit=pitState.update(input,now,live);
  bool inPit=pit!=endurance::Pit::Track;
  float repair=number(TC_CH_PIT_WAIT_S);
  bool repairHold=(pit==endurance::Pit::Box || pit==endurance::Pit::Service) && endurance::valid(repair) && repair>0;
  bool boxStatus=live && !repairHold && (pit==endurance::Pit::Box || pit==endurance::Pit::Service);
  const lv_font_t* paceFont=boxStatus?&barlow_bold_text_56:&barlow_bold_time_120;
  if(lv_obj_get_style_text_font(pace,0)!=paceFont) lv_obj_set_style_text_font(pace,paceFont,0);
  if(!live) {
    text(paceCaption,"VS BEST",DIM);text(pace,"--",DIM);text(context,"NO DATA",DIM);
    text(paceUnit,"");text(notice,"");text(secondary,"");return;
  }
  if(!inPit) {
    text(paceUnit,"");
    text(paceCaption,"VS BEST",DIM);
    float delta=number(TC_CH_LAP_DELTA);
    numeric(pace,delta,"%+.3f",delta<0?GREEN:(delta>0?AMBER:INK),true);
    const char* last=string(TC_CH_LAST_LAP_STR);
    snprintf(b,sizeof(b),"LAST  %s",*last?last:"--");text(secondary,b,DIM);
    float bias=number(TC_CH_BRAKE_BIAS_PCT);
    if(endurance::valid(bias) && bias<=100) {snprintf(b,sizeof(b),"BB  %.1f%%",bias);text(context,b);}
    else text(context,"");
  } else {
    const char* state=pit==endurance::Pit::Entry?"PIT ENTRY":pit==endurance::Pit::Lane?"PIT LANE":pit==endurance::Pit::Exit?"PIT EXIT":pit==endurance::Pit::Service?"SERVICE":"IN BOX";
    text(paceCaption,repairHold?"REPAIR HOLD":boxStatus?"PIT STOP":state,AMBER);
    if(repairHold) {numeric(pace,repair,"%.0f",AMBER);text(paceUnit,"s",AMBER);}
    else if(boxStatus) {text(pace,input.service?"SERVICE ACTIVE":"IN BOX");text(paceUnit,"");}
    else {numeric(pace,integer(TC_CH_SPEED_KMH),"%.0f");text(paceUnit,"km/h",DIM);}
    if(boxStatus) text(context,"");
    else if(input.box || input.service) text(context,input.service?"SERVICE ACTIVE":"IN BOX");
    else text(context,has(TC_CH_PIT_LIMITER)?(yes(TC_CH_PIT_LIMITER)?"LIMITER ON":"LIMITER OFF"):"LIMITER --",yes(TC_CH_PIT_LIMITER)?BLUE:AMBER);
    if(repairHold) text(secondary,has(TC_CH_PIT_LIMITER)?(yes(TC_CH_PIT_LIMITER)?"LIMITER ON":"LIMITER OFF"):"LIMITER --",DIM);
    else if((input.box || input.service) && endurance::valid(repair) && repair==0) text(secondary,"REPAIR HOLD ENDED",DIM);
    else if(boxStatus) text(secondary,has(TC_CH_PIT_LIMITER)?(yes(TC_CH_PIT_LIMITER)?"LIMITER ON":"LIMITER OFF"):"LIMITER --",DIM);
    else text(secondary,"");
    if(*lv_label_get_text(paceUnit)) {
      lv_point_t extent;
      lv_text_get_size(&extent,lv_label_get_text(pace),paceFont,0,0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);
      lv_obj_set_style_text_align(paceUnit,LV_TEXT_ALIGN_LEFT,0);
      lv_obj_set_pos(paceUnit,346+(extent.x<422?extent.x+12:434),232);
    }
  }
  // Alerts have their own row; flags remain visible independently in the header.
  const char* penalty=string(TC_CH_PENALTY_DUE);
  if(*penalty && strcmp(penalty,"None") && strcmp(penalty,"none")) {
    snprintf(b,sizeof(b),"PENALTY: %s",penalty);text(notice,b,AMBER);
  } else if(endurance::valid(range) && range<=1) text(notice,"LOW FUEL",RED);
  else if(endurance::valid(energy) && energy<=5) text(notice,"LOW ENERGY",AMBER);
  else if(!inPit && yes(TC_CH_PIT_REQUESTED)) text(notice,"PIT REQUESTED",AMBER);
  else text(notice,"");
}
