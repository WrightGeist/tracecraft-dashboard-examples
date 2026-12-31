# Waveshare P4 deck

Nine pages in one firmware, swiped between: endurance, timing, weather, opponents, system history, system load, frame rate, g-force and fuel/session/pit. Taps dim or brighten the backlight. The deck asks the recorder for one page's channels at a time.

The SYSTEM / LOAD page sits beside SYSTEM and shows CPU, RAM, GPU and VRAM as horizontal 0–100% bars, with the same live values and secondary details. Both pages share the system channel view. A reported 0% remains valid; missing values show `--`.

**SYSTEM** plots the last minute of **SERVER PING** in milliseconds, sampled
twice a second even while other pages are visible. Its axis starts at 0–100 ms
and expands to fit spikes. Missing samples leave gaps. **SYSTEM / LOAD** shows
the current ping in the header. Both use the sim's live `net_ping_ms` channel.
Online sessions in iRacing and AC EVO can report it.
The readout shows `-- ms` when unavailable, including offline and during
replay. A reported `0 ms` is valid.

In a sim that never reports ping, such as ACC or Le Mans Ultimate, both pages say
"Not available in this sim" for a moment and the readout fades out. On **SYSTEM**
the other four graphs then grow into its space, and it all comes back with a sim
that does report ping. The deck asks `tcStore.supported(TC_CH_NET_PING_MS)`, which
needs TraceCraftCore 0.1.17 and recorder 0.4.138. With an older recorder ping stays
on screen as `-- ms`. `layOutPing()` in `src/ui_p4sys/p4sys.cpp` is the code to copy
for a readout of your own.

## Endurance page

The first page keeps gear, speed, session-best delta, class position and race
resources visible together. Named opponents are neighbours on the timing sheet;
the separate on-track readings are distances to the nearest cars. Lap gaps take
precedence over seconds. Unsupported readings show `--`.

Fuel range uses the sim's estimate where available, otherwise fuel divided by
reported consumption per lap. Fuel margin subtracts reported session laps left;
it is an estimate in laps, not an energy prediction or a promise that no stop is
needed. Positive margins stay neutral. Low fuel and energy get explicit alerts.

Pit entry and lane states prioritise speed and limiter status. In-box and service
states show a repair hold only when that countdown is supplied. A completed
repair hold never implies all service has finished. Pit exit briefly remains
visible after a confirmed departure. Flags have a separate persistent display.
TC/ABS backgrounds highlight actual intervention for at least 180 ms.

The page clears live values when telemetry is unavailable or no new frame has
arrived for 1.5 seconds. It waits for a fresh frame when returning from another
page. All data and pit states remain dependent on each sim's channel coverage.

### Desktop checks

After `pio run` has installed LVGL, a CMake/GCC native harness renders the actual
page with sample telemetry and checks fuel logic, pit transitions and label fit:

```
g++ -std=c++17 tests/endurance_logic_test.cpp -o endurance_logic_test
./endurance_logic_test
cmake -S tests/native -B .pio/endurance-native -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build .pio/endurance-native
```

Run `endurance_preview` from its build directory to write PPM snapshots covering
driving, low fuel, pit entry, service, penalties and missing data. This verifies
software layout; seated viewing distance and physical panel brightness still
need checking on the device.

**Hardware:** Waveshare ESP32-P4-WIFI6-Touch-LCD-5, 720x1280 MIPI-DSI. Telemetry runs over the board's USB-OTG Type-C port; the other Type-C is UART only.

## Build and flash

Install [PlatformIO](https://platformio.org), open this folder, then:

```
pio run -t upload
```

PlatformIO downloads the TraceCraft libraries and everything else named in
`platformio.ini`. With the [TraceCraft Recorder](https://tracecraft.app/recorder)
running, plug the board in: it finds the device, asks which channels it wants, and
streams them.

This folder is a complete project. Copy it anywhere and make it yours.

## Typography

All nine pages use Barlow Semi Condensed: Bold for instrument readouts and
SemiBold for captions and supporting text. Tabular digits keep changing readings
steady. The timing trend arrows retain their existing Geist symbol glyphs.
Both fonts are free and open source under the SIL Open Font License 1.1; notices
are included with the source fonts and generated assets.

The generated LVGL fonts are checked in; normal builds require no font tools.
To regenerate, install Python `fonttools` and npm `lv_font_conv@1.5.3`, then run:

```
python scripts/generate_fonts.py --converter /path/to/lv_font_conv/lv_font_conv.js
```

`fonts/manifest.json` defines sizes and character subsets. Original TTF sources
and their license are in `fonts/`. The generator selects the fonts' tabular
digit alternates before rasterizing at 4 bits per pixel.

## SDK 0.1.13 channel updates

The FUEL / SESSION / PIT page shows fuel estimates, virtual energy, session time/laps remaining, pit state, penalties and mandatory repairs. Missing values show `--`. TC/ABS tiles distinguish missing from OFF and their lamps consume latched intervention pulses. Pit request currently comes from LMU, penalties from ACC/LMU, and mandatory-repair countdown from iRacing; fuel/tires and stop-go holds are not timed.
