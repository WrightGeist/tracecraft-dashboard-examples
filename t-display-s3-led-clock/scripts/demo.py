"""Play the 58-second on-device sequence on a connected TraceCraft LED Clock."""
from pathlib import Path
import argparse
import sys
import time

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--tools", type=Path, default=Path.home() / "Documents/TraceCraft/SDK/usb-dashboards/tools",
                    help="TraceCraft USB SDK tools directory containing tc_protocol.py")
args = parser.parse_args()
sys.path.insert(0, str(args.tools))
from tc_protocol import TraceCraftHid

link = TraceCraftHid([], 0)
link.open()
try:
    descriptor = link.discover()
    if not descriptor or descriptor["board_id"] != "t_display_s3_lcd_clock":
        raise SystemExit("Connect the T-Display S3 LED Clock.")
    link.adopt(descriptor)
    # Brief repeats allow for an idle Recorder sharing the link. Playback and
    # flash timing are local after the first command reaches the dashboard.
    for _ in range(10):
        link.send({"flag": "@clock-demo"})
        time.sleep(0.025)
finally:
    link.close()
