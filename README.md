# TraceCraft dashboard examples

Example USB dashboards and peripherals for [TraceCraft](https://tracecraft.app): small
screens, shift lights and button boxes that show live sim-racing telemetry. Plug one in
and the [TraceCraft Recorder](https://tracecraft.app/recorder) finds it, asks which
channels it wants, and streams them, with no setup on the PC.

Each folder is a complete, standalone [PlatformIO](https://platformio.org) project. Copy
one, change it, and it is yours.

## Which ones are for you

- **You want a dashboard to use:** start with [Dashboards to flash and drive](#dashboards-to-flash-and-drive). Each is a finished dash for one board. Flash it, plug it in and drive.
- **You want to build your own:** start with [Developer examples](#developer-examples). These are small templates and tools that show one technique each.

Every project is open source either way, so a finished dashboard is also a larger worked example.

## Dashboards to flash and drive

| Project | What it shows | Board |
|---|---|---|
| [waveshare-p4-deck](waveshare-p4-deck/) | Nine swipeable pages: endurance, timing, weather, opponents, system, frame rate, g-force and fuel/session/pit | Waveshare ESP32-P4-WIFI6-Touch-LCD-5, 720x1280 MIPI-DSI |
| [t4-s3-deck](t4-s3-deck/) | Four swipeable pages: dashboard, tires and brakes, performance and a sector badge | Lilygo T4-S3 AMOLED, 450x600, with the CST226 touch panel |
| [t-display-s3-amoled-dash](t-display-s3-amoled-dash/) | Tire temperature, pit limiter, fuel and performance screens | Lilygo T-Display S3 AMOLED, 536x240 RM67162 |
| [t-display-s3-led-clock](t-display-s3-led-clock/) | LED Session Clock: session countdown, flags and pit limiter | LilyGO T-Display S3 V1.2, 320x170 ST7789 |
| [t-display-s3-gmeter](t-display-s3-gmeter/) | G-meter with a friction circle, trail and session peaks | Lilygo T-Display S3, 320x170 ST7789 |
| [crowpanel-round-dash](crowpanel-round-dash/) | Brake bias and engine map arcs, with the encoder as a gamepad | Elecrow CrowPanel 1.28" round, 240x240 GC9A01, with the rotary encoder |
| [macropad-dash](macropad-dash/) | Cockpit dials on the OLED, with the keys and encoder as a gamepad | Adafruit MacroPad RP2040 |

### LED Session Clock

[![LED Session Clock showing a green 42:17 countdown](t-display-s3-led-clock/screenshot.png)](t-display-s3-led-clock/)

The [LED Session Clock](t-display-s3-led-clock/) turns a LilyGO T-Display S3 into a 32 x 17 LED matrix. It counts down the session, flashes flags in their colors and gives the pit limiter priority. The image is rendered on a PC by the firmware's own drawing code, at three times the panel's 320x170 pixels.

## Developer examples

| Project | What it teaches | Board |
|---|---|---|
| [channel-monitor](channel-monitor/) | Every channel the host streams, as a scrolling list. The first thing to flash when bringing up a new board | Lilygo T4-S3, Lilygo T-Display S3, Elecrow CrowPanel 1.28" round, or Waveshare ESP32-P4-WIFI6-Touch-LCD-5 |
| [headless-serial-console](headless-serial-console/) | The telemetry client with no display, printing to serial. The template for a logger, servo or CAN bridge | Any ESP32-S3 board |
| [t4-s3-eez-dash](t4-s3-eez-dash/) | A dashboard designed visually in EEZ-Studio, with widgets bound to channels | Lilygo T4-S3 AMOLED, 450x600 |
| [pico-shift-light](pico-shift-light/) | One LED driven by RPM. The template for any single-channel actuator | Raspberry Pi Pico |
| [trinket-shift-light](trinket-shift-light/) | A shift light in 32 KB, the smallest part the libraries run on | Adafruit Trinket M0 |

## Build one

```
cd t-display-s3-gmeter
pio run -t upload
```

PlatformIO downloads everything a project names in its `platformio.ini`, including the two
TraceCraft libraries.

## Support

These are starting points, offered as they are. They are not products, and we do not support
specific boards. They build on every push here, but a board's screen and pins may need
adjusting for your revision. How to build on the libraries:
https://tracecraft.app/developers

## License

The examples are MIT: see [LICENSE](LICENSE). Some parts keep their own licenses, listed in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

The TraceCraft libraries are not in this repository and are not MIT. `TraceCraftCore` and
`TraceCraftDisplay` are downloaded when you build, under the TraceCraft SDK License that comes
with them. What you build with them is yours to sell or share. The TraceCraft name and logo
are not licensed by this repository: you may say your device works with TraceCraft, but not
that TraceCraft made or endorses it.

## Channel compatibility

The examples pin the downloadable **TraceCraftCore / TraceCraftDisplay 0.1.13**
packages, except CrowPanel, which requires **0.1.14** for its gamepad, and the
Waveshare P4 deck, which requires **0.1.17** to tell which channels a sim reports.
The pit request, penalty and repair channels also require a Recorder
version that publishes them; unsupported sim/car values display as unavailable.
After building an example, run `python scripts/check_channels.py` to validate all
example registries, the P4 per-page subscriptions and both monitor catalog groups
against the downloaded SDK. `python scripts/test_dashboard_logic.py` runs the actual
firmware formatting logic against simulated telemetry (requires `g++`). CI runs
both checks and builds both monitor groups.

Hardware verification after updating: switch cars (RPM and dial ranges), check
absent versus zero/off values, exercise all four MacroPad pages, and compare the
new session/pit pages with the sim. Repairs are the sim's mandatory-repair timer,
not an estimated total stop or stop-go timer. No firmware is flashed by the checks.
