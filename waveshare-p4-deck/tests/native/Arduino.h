#pragma once
#include <cstdint>
#include <initializer_list>
extern uint32_t testMillis;
inline uint32_t millis() { return testMillis; }
