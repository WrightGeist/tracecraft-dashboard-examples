#include "../src/ui_p4dash/endurance_logic.h"
#include <cassert>
#include <cstring>
#include <limits>
using namespace endurance;
int main() {
  assert(fuelRange(8,40,2)==8);
  assert(fuelRange(NAN,40,2)==20);
  assert(fuelRange(NAN,0,2)==0);
  assert(std::isnan(fuelRange(NAN,40,0)));
  assert(std::isnan(fuelRange(NAN,-1,2)));
  assert(std::isnan(fuelRange(NAN,INFINITY,2)));
  assert(fuelMargin(10,12)==-2);
  assert(fuelMargin(10,0)==10);
  assert(std::isnan(fuelMargin(10,NAN)));
  char b[64];
  gap(b,sizeof(b),0.9f,2,true,"");assert(!strcmp(b,"2 LAPS"));
  gap(b,sizeof(b),0.936f,0,true,"");assert(!strcmp(b,"0.9 s"));
  gap(b,sizeof(b),0.9f,0,false,"");assert(!strcmp(b,"--"));
  gap(b,sizeof(b),0.9f,0,false,"+1 LAP");assert(!strcmp(b,"+1 LAP"));
  gap(b,sizeof(b),0.9f,INT32_MIN,true,"");assert(!strcmp(b,"--"));
  level(b,sizeof(b),"TC",false,0);assert(!strcmp(b,"TC --"));
  level(b,sizeof(b),"TC",true,0);assert(!strcmp(b,"TC OFF"));
  level(b,sizeof(b),"ABS",true,3);assert(!strcmp(b,"ABS 3"));
  duration(b,sizeof(b),NAN);assert(!strcmp(b,"--"));
  duration(b,sizeof(b),1320);assert(!strcmp(b,"22:00"));
  duration(b,sizeof(b),3600);assert(!strcmp(b,"1:00:00"));
  PitState s;
  assert(s.update({true,false,true,false,false},0,true)==Pit::Entry);
  assert(s.update({true,true,false,false,false},1,true)==Pit::Lane);
  assert(s.update({true,true,false,true,false},2,true)==Pit::Box);
  assert(s.update({true,true,false,true,true},3,true)==Pit::Service);
  assert(s.update({true,true,false,true,false},4,true)==Pit::Box);
  assert(s.update({false,false,false,false,false},5,true)==Pit::Track);
  assert(s.update({true,false,false,false,false},6,true)==Pit::Exit);
  assert(s.update({true,false,false,false,false},3006,true)==Pit::Track);
  s.update({true,true,false,false,false},4000,true);
  s.update({},4001,false);
  assert(s.update({true,false,false,false,false},4002,true)==Pit::Track);
  s.update({true,true,false,false,false},UINT32_MAX-100,true);
  assert(s.update({true,false,false,false,false},UINT32_MAX-10,true)==Pit::Exit);
  assert(s.update({true,false,false,false,false},50,true)==Pit::Exit);
  puts("Endurance logic checks passed");
}
