#!/usr/bin/env python3
"""Generate the code-drawn launcher icon and convert actual LVGL captures to PNG."""
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
image = Image.new("RGB", (768, 768), "black")
draw = ImageDraw.Draw(image)
red = "#ff2347"
draw.rounded_rectangle((42, 42, 726, 726), radius=120, fill="#10050a", outline="#531021", width=8)
draw.rounded_rectangle((90, 150, 678, 594), radius=32, fill="black", outline=red, width=12)
draw.line((90, 228, 678, 228), fill="#531021", width=6)
for x in (126, 156, 186):
    draw.ellipse((x, 180, x+12, 192), fill=red)
draw.line((165, 312, 255, 390, 165, 468), fill="white", width=24, joint="curve")
draw.line((309, 468, 447, 468), fill=red, width=24)
draw.line((534, 300, 534, 504), fill=red, width=12)
for y in (330, 390, 450):
    draw.line((510, y, 558, y), fill=red, width=12)
for size, name in ((256, "uart.png"), (100, "uart_100.png"), (80, "uart_80.png")):
    image.resize((size, size), Image.Resampling.LANCZOS).save(ROOT / "assets" / name)
for path in (ROOT / "screenshots").glob("*.ppm"):
    screenshot = Image.open(path)
    assert screenshot.size == (320, 170), path
    screenshot.save(path.with_suffix(".png"))
