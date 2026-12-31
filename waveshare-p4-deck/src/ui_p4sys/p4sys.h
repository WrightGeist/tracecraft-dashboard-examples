#pragma once
// SYSTEM shows rolling race-server ping and host vitals. SYSTEM / LOAD shows
// the current ping and utilization bars. Both pages use live telemetry.
struct _lv_obj_t;
_lv_obj_t* p4sys_setup();
_lv_obj_t* p4sys_bars_setup();
void p4sys_tick(bool waitingForData);
