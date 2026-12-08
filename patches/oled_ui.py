#!/usr/bin/env python3
"""
Small-screen UI patch for Bruce (128x64 OLED).

Makes a few hard-coded status-bar values configurable with build flags, so the
c5-oled-joystick board can use a thinner status bar and no outer border:
  STATUS_BAR_HEIGHT  height of the top status bar   (Bruce default: LH*FM+14)
  STATUS_TEXT_Y      Y of the clock text            (Bruce default: BORDER_PAD_X)
  UI_BORDER          1 = draw outer rounded border  (Bruce default: 1)
  STATUS_ICONS       1 = draw 16px status icons     (Bruce default: 1)

Boards that don't set these flags behave exactly like stock Bruce.
Every replacement must match exactly once, otherwise the build stops
(so a Bruce update can never be half-patched silently).

Usage: python3 oled_ui.py <path-to-bruce-firmware>
"""
import sys
from pathlib import Path

root = Path(sys.argv[1] if len(sys.argv) > 1 else ".")

PATCHES = [
    (
        "src/core/display.h",
        "#define STATUS_BAR_HEIGHT (LH * FM + 14)\n",
        "#ifndef STATUS_BAR_HEIGHT\n"
        "#define STATUS_BAR_HEIGHT (LH * FM + 14)\n"
        "#endif\n"
        "#ifndef STATUS_TEXT_Y\n"
        "#define STATUS_TEXT_Y BORDER_PAD_X\n"
        "#endif\n"
        "#ifndef UI_BORDER\n"
        "#define UI_BORDER 1\n"
        "#endif\n"
        "#ifndef STATUS_ICONS\n"
        "#define STATUS_ICONS 1\n"
        "#endif\n",
    ),
    (
        "src/core/display.cpp",
        "    if (bruceConfig.theme.border) {\n        tft.drawRoundRect(",
        "    if (UI_BORDER && bruceConfig.theme.border) {\n        tft.drawRoundRect(",
    ),
    (
        "src/core/display.cpp",
        "        setTftDisplay(BORDER_PAD_X, BORDER_PAD_X, bruceConfig.priColor, FP, bruceConfig.bgColor);\n"
        "        tft.fillRect(BORDER_PAD_X, BORDER_PAD_X, LW * FP * 10, LH * FP, bruceConfig.bgColor);",
        "        setTftDisplay(BORDER_PAD_X, STATUS_TEXT_Y, bruceConfig.priColor, FP, bruceConfig.bgColor);\n"
        "        tft.fillRect(BORDER_PAD_X, STATUS_TEXT_Y, LW * FP * 10, LH * FP, bruceConfig.bgColor);",
    ),
    (
        "src/core/display.cpp",
        "    } else {\n"
        "        setTftDisplay(BORDER_PAD_X, BORDER_PAD_X, bruceConfig.priColor, FP, bruceConfig.bgColor);\n"
        '        tft.print("BRUCE " + String(BRUCE_VERSION));',
        "    } else {\n"
        "        setTftDisplay(BORDER_PAD_X, STATUS_TEXT_Y, bruceConfig.priColor, FP, bruceConfig.bgColor);\n"
        '        tft.print("BRUCE " + String(BRUCE_VERSION));',
    ),
    (
        "src/core/display.cpp",
        "    if (iconCount > 0) {\n        // Icon glyphs",
        "    if (STATUS_ICONS && iconCount > 0) {\n        // Icon glyphs",
    ),
    (
        "include/MenuItemInterface.h",
        "tft.fillRect(0, 27, tftWidth, tftHeight - 27, bruceConfig.bgColor);",
        "tft.fillRect(0, STATUS_BAR_HEIGHT, tftWidth, tftHeight - STATUS_BAR_HEIGHT, bruceConfig.bgColor);",
    ),
    (
        # Menu items compute their icon/title position when they are created, before the
        # real screen size is known (Bruce starts with tftWidth=TFT_HEIGHT, tftHeight=TFT_WIDTH).
        # They only recalculate when rotation changes, and with ROTATION=0 it never does,
        # so the icon ended up at the bottom-left. 0xFF forces a recalculation on first draw.
        "include/MenuItemInterface.h",
        "    uint8_t rotation = ROTATION;",
        "    uint8_t rotation = 0xFF; // force resetCoordinates() on first draw",
    ),
]

ok = True
for rel, old, new in PATCHES:
    f = root / rel
    text = f.read_text()
    n = text.count(old)
    if n != 1:
        print(f"[oled_ui] FAIL {rel}: expected 1 match, found {n}:\n{old}\n")
        ok = False
        continue
    f.write_text(text.replace(old, new))
    print(f"[oled_ui] OK   {rel}")

if not ok:
    sys.exit(1)
print("[oled_ui] all patches applied")
