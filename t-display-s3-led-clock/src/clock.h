#pragma once

#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdint>

struct Flag {
  const char* name;
  char letter;
  uint32_t color;
};
constexpr uint32_t green = 0x27e05a, white = 0xf2f4ff, blue = 0x2f7bff;
constexpr Flag flags[] = {
  {"yellow", 'Y', 0xffd21a}, {"blue", 'B', blue}, {"white", 'W', white},
  {"red", 'R', 0xff2b1c}, {"orange", 'M', 0xff7a1a}, {"black", 'B', white}
};

struct Tick {
  double seconds = NAN;
  const char* flag = "";
  bool limiter = false;
  int lap = -1;
  int position = 0;
};

struct Frame {
  char text[16] = {};
  uint32_t color = green;
  bool invert = false;
  bool checker = false;
};

inline void formatTime(double seconds, char (&text)[16]) {
  if (!std::isfinite(seconds) || seconds > 86400) {
    strcpy(text, "--:--");
    return;
  }
  int s = seconds > 0 ? static_cast<int>(seconds) : 0;
  if (s >= 36000) snprintf(text, sizeof(text), "%dh", s / 3600);
  else if (s >= 3600) snprintf(text, sizeof(text), "%dh%02d", s / 3600, s / 60 % 60);
  else snprintf(text, sizeof(text), "%02d:%02d", s / 60, s % 60);
}

class Clock {
  int lastLap = -1;
  bool recentCross = false, checkeredOut = false, finished = false;
  uint32_t crossedAt = 0, finishedAt = 0, flagSince = 0;
  const Flag* lastFlag = nullptr;

public:
  Frame live(const Tick& tick, uint32_t now, bool keepTime, bool magenta) {
    bool crossed = lastLap >= 0 && tick.lap > lastLap;
    if (tick.lap >= 0) lastLap = tick.lap;
    if (crossed) {
      recentCross = true;
      crossedAt = now;
    }
    if (now - crossedAt >= 3000) recentCross = false;
    bool out = strcmp(tick.flag, "checkered") == 0;
    if (!out) finished = false;
    else if (!finished && ((!checkeredOut && recentCross) || crossed)) {
      finished = true;
      finishedAt = now;
    }
    checkeredOut = out;
    return present(tick, now, keepTime, magenta, finished, finishedAt);
  }

  Frame demo(uint32_t elapsed, uint32_t now, bool magenta) {
    Tick tick;
    tick.seconds = 754 - elapsed / 1000.0;
    tick.position = 3;
    if (elapsed >= 3000 && elapsed < 45000) {
      const uint32_t flagElapsed = elapsed - 3000;
      tick.flag = flags[flagElapsed / 7000].name;
      const bool showTime = flagElapsed % 7000 >= 3000;
      Frame frame = present(tick, now, showTime, magenta, false, 0);
      // Hold the letter bright on black before demonstrating the colored clock.
      if (!showTime) frame.invert = false;
      return frame;
    }
    tick.limiter = elapsed >= 45000 && elapsed < 49000;
    if (elapsed >= 49000 && elapsed < 52000) tick.seconds = 0;
    return present(tick, now, false, magenta, elapsed >= 52000, now - elapsed + 52000);
  }

private:
  Frame present(const Tick& tick, uint32_t now, bool keepTime, bool magenta,
                bool showFinish, uint32_t finishStart) {
    Frame f;
    formatTime(tick.seconds, f.text);
    if (tick.seconds <= 0 && now / 500 % 2) f.text[0] = 0;
    if (tick.limiter) {
      if (magenta && now / 250 % 2) return Frame{};
      f.color = magenta ? 0xff2bd6 : (now / 250 % 2 ? white : blue);
      return f;
    }
    if (showFinish) {
      f.color = white;
      if ((now - finishStart) / 1000 % 2 && tick.position > 0)
        snprintf(f.text, sizeof(f.text), "P%d", tick.position);
      else {
        f.checker = true;
        f.text[0] = 0;
      }
      return f;
    }
    for (const auto& flag : flags) {
      if (strcmp(tick.flag, flag.name) != 0) continue;
      if (lastFlag != &flag) flagSince = now;
      lastFlag = &flag;
      uint32_t phase = (now - flagSince) / 250;
      f.invert = phase >= 20 || phase % 2 == 0;
      f.color = flag.color;
      if (!keepTime) {
        f.text[0] = flag.letter;
        f.text[1] = 0;
      }
      return f;
    }
    lastFlag = nullptr;
    return f;
  }
};
