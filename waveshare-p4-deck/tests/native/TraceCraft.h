#pragma once
#include <array>
#include <cstdint>
#include <string>
namespace tracecraft {
struct TestStore {
  std::array<bool,256> present{};
  std::array<double,256> numbers{};
  std::array<std::string,256> strings{};
  uint32_t sequence=0;
  bool known=true;
  std::array<bool,256> unsupported{};
  bool presenceKnown() const { return known; }
  bool supported(uint8_t c) const { return !unsupported[c]; }
  bool has(uint8_t c) const { return present[c]; }
  float getFloat(uint8_t c) const { return (float)numbers[c]; }
  int32_t getInt(uint8_t c) const { return (int32_t)numbers[c]; }
  bool getBool(uint8_t c) const { return numbers[c]!=0; }
  const char* getStr(uint8_t c) const { return strings[c].c_str(); }
  uint32_t frames() const { return sequence; }
  void set(uint8_t c,double value) { present[c]=true;numbers[c]=value; }
  void set(uint8_t c,const char* value) { present[c]=true;strings[c]=value; }
};
extern TestStore tcStore;
}
