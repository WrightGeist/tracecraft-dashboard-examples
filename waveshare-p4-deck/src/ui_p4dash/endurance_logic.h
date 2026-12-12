#pragma once
#include <cmath>
#include <cstdio>
#include <cstdint>

namespace endurance {
inline bool valid(float v) { return std::isfinite(v) && v >= 0; }
inline float fuelRange(float native, float liters, float perLap) {
  if (valid(native)) return native;
  return valid(liters) && valid(perLap) && perLap > 0 ? liters / perLap : NAN;
}
inline float fuelMargin(float range, float lapsLeft) {
  return valid(range) && valid(lapsLeft) ? range - lapsLeft : NAN;
}
enum class Pit { Track, Entry, Lane, Box, Service, Exit };
struct PitInput { bool laneKnown=false, lane=false, entry=false, box=false, service=false; };
struct PitState {
  bool wasLane=false, exiting=false;
  uint32_t exitAt=0;
  void reset() { wasLane=exiting=false; }
  Pit update(PitInput input, uint32_t now, bool live) {
    if (!live) { reset(); return Pit::Track; }
    if (input.laneKnown) {
      if (wasLane && !input.lane) { exiting=true; exitAt=now; }
      wasLane=input.lane;
    }
    if (input.lane || input.entry || input.box || input.service) exiting=false;
    if (input.service) return Pit::Service;
    if (input.box) return Pit::Box;
    if (input.entry) return Pit::Entry;
    if (input.lane) return Pit::Lane;
    if (exiting && now-exitAt<3000) return Pit::Exit;
    exiting=false;
    return Pit::Track;
  }
};
inline void gap(char* out, size_t size, float seconds, int laps, bool lapsKnown, const char* fallback) {
  if (lapsKnown && laps<0) std::snprintf(out,size,"--");
  else if (lapsKnown && laps>0) std::snprintf(out,size,"%d LAP%s",laps,laps==1?"":"S");
  else if (lapsKnown && valid(seconds)) std::snprintf(out,size,"%.1f s",seconds);
  else std::snprintf(out,size,"%s",fallback && *fallback?fallback:"--");
}
// Driver-aid setting: missing and OFF are different things.
inline void level(char* out, size_t size, const char* name, bool known, long value) {
  if (!known) std::snprintf(out,size,"%s --",name);
  else if (value==0) std::snprintf(out,size,"%s OFF",name);
  else std::snprintf(out,size,"%s %ld",name,value);
}
inline void duration(char* out, size_t size, float seconds) {
  if (!valid(seconds)) { std::snprintf(out,size,"--"); return; }
  unsigned t=static_cast<unsigned>(std::fmin(seconds,359999));
  if (t>=3600) std::snprintf(out,size,"%u:%02u:%02u",t/3600,t/60%60,t%60);
  else std::snprintf(out,size,"%u:%02u",t/60,t%60);
}
}
