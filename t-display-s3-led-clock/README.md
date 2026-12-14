# LED Session Clock

![LED Session Clock showing a green 42:17 countdown](screenshot.png)

*Rendered on a PC by the firmware's drawing code, at three times the panel's 320 × 170 pixels.*

The Recorder's LED Session Clock on the LilyGO T-Display S3 V1.2 with its parallel ST7789 LCD. The 32 × 17 LED matrix uses square 10 × 10 pixel cells. It fills the 320 × 170 panel and shows the session countdown, flashes flags in their colors and gives the pit limiter priority. Once the driver crosses the line with the checkered flag out, it alternates the checkerboard and finishing position. The USB version uses the sim's flag channel for the finish signal. The desktop version can also receive a separate race-control finish signal.

The panel briefly lights `88:88` at startup. It shows `--:--` while waiting for telemetry and when the countdown is unavailable or unlimited.

Press BOOT during normal operation to play or cancel the 58-second demonstration. Each flag shows its large letter for three seconds, followed by four seconds of flag-colored time. From the PC, run `python scripts/demo.py` with the TraceCraft USB SDK installed. Both controls run the animation locally, so incoming sim or idle frames cannot interrupt it. Tap the other button (GPIO14) to cycle unlit LEDs through normal, dim, extra dim (the default), and black. The lit LEDs keep their brightness. Hold GPIO14 for 0.75 to under 2 seconds and release to switch the limiter flash between blue/white and magenta. Hold for 2 seconds or longer and release to switch between flag letters and remaining time during live flags. The board remembers these settings.

## Flash

Connect the board using a USB data cable. Run from this directory in PowerShell.

```powershell
$env:PYTHONUTF8 = '1'
$env:PYTHONIOENCODING = 'utf-8'
pio run -e t_display_s3_lcd_clock -t upload
```

For a first flash, hold BOOT, tap RESET, then release BOOT. After upload, tap RESET if the board stays in download mode. TraceCraft Recorder discovers the clock over USB HID.
