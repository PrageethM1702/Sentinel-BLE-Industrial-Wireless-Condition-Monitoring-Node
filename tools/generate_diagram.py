#!/usr/bin/env python3
"""Generate the editable system diagram SVG and its real PNG rendering."""

from html import escape
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "diagrams"
OUT.mkdir(exist_ok=True)
WIDTH, HEIGHT = 1600, 980
BG, INK, MUTED = "#F3F6F4", "#152327", "#536764"
LINE, CENTRAL, PERIPHERAL = "#B6C4C0", "#36714A", "#286775"
TELEMETRY, ALARM, CONFIG = "#347C56", "#A84A46", "#A16A23"

CENTRAL_ITEMS = [
    "BLE scanner + connection manager",
    "GATT client · discovery / read / write",
    "Telemetry decoder · fixed-width LE",
    "Alarm monitoring · state updates",
    "Configuration manager · thresholds",
    "UART diagnostic output",
]
PERIPHERAL_ITEMS = [
    "BLE GATT server · telemetry / alarms",
    "Sensor abstraction layer",
    "Simulated sensor provider · default",
    "Sensirion SHT45 · I2C0 P0.26 / P0.27",
    "Analog Devices ADXL1002 · AIN0 P0.02",
    "Alarm state machine · 100 mg hysteresis",
    "Configuration manager · validation",
    "Persistent storage · Zephyr Settings / NVS",
    "Device diagnostics · firmware / uptime / UART",
]


def get_font(paths, size):
    for path in paths:
        candidate = Path(path)
        if candidate.exists():
            return ImageFont.truetype(str(candidate), size)
    return ImageFont.load_default()


FONT_NORMAL = ["C:/Windows/Fonts/segoeui.ttf", "C:/Windows/Fonts/arial.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"]
FONT_BOLD = ["C:/Windows/Fonts/segoeuib.ttf", "C:/Windows/Fonts/arialbd.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"]
font_title = get_font(FONT_BOLD, 28)
font_subtitle = get_font(FONT_NORMAL, 15)
font_header = get_font(FONT_BOLD, 17)
font_header_sub = get_font(FONT_NORMAL, 12)
font_card = get_font(FONT_BOLD, 14)
font_arrow = get_font(FONT_BOLD, 12)
font_note = get_font(FONT_NORMAL, 12)
font_small = get_font(FONT_NORMAL, 11)


def svg_text(x, y, text, size, fill=INK, weight="400", anchor="start", extra=""):
    return (f'<text x="{x}" y="{y}" fill="{fill}" font-family="Segoe UI, Arial, sans-serif" '
            f'font-size="{size}" font-weight="{weight}" text-anchor="{anchor}" {extra}>{escape(text)}</text>')


svg = [
    f'<svg xmlns="http://www.w3.org/2000/svg" width="{WIDTH}" height="{HEIGHT}" viewBox="0 0 {WIDTH} {HEIGHT}" role="img" aria-labelledby="title desc">',
    '<title id="title">SENTINEL-BLE product architecture</title>',
    '<desc id="desc">BLE central and nRF52840 peripheral architecture, industrial sensor options and documented pin mappings, telemetry and alarm notifications to the central, and configuration writes back to the peripheral.</desc>',
    '<defs>'
    '<marker id="telemetryArrow" markerWidth="9" markerHeight="9" refX="7" refY="4.5" orient="auto"><path d="M0,0 L9,4.5 L0,9 Z" fill="#347C56"/></marker>'
    '<marker id="alarmArrow" markerWidth="9" markerHeight="9" refX="7" refY="4.5" orient="auto"><path d="M0,0 L9,4.5 L0,9 Z" fill="#A84A46"/></marker>'
    '<marker id="configArrow" markerWidth="9" markerHeight="9" refX="7" refY="4.5" orient="auto"><path d="M0,0 L9,4.5 L0,9 Z" fill="#A16A23"/></marker>'
    '</defs>',
    f'<rect width="{WIDTH}" height="{HEIGHT}" fill="{BG}"/>',
    svg_text(60, 57, "SENTINEL-BLE  /  PRODUCT ARCHITECTURE", 22, INK, "700"),
    svg_text(60, 84, "nRF52840 · Zephyr RTOS · custom BLE telemetry and alarm service", 14, MUTED),
    '<rect x="60" y="132" width="550" height="780" rx="12" fill="#FFFFFF" stroke="#B6C4C0" stroke-width="1.5"/>',
    f'<path d="M72 132 H598 Q610 132 610 144 V218 H60 V144 Q60 132 72 132" fill="{CENTRAL}"/>',
    svg_text(90, 170, "CENTRAL DEVICE", 12, "#DDF0DF", "700", extra='letter-spacing="1.4"'),
    svg_text(90, 197, "nRF52840 · Zephyr BLE central", 18, "#FFFFFF", "700"),
    '<rect x="990" y="132" width="550" height="780" rx="12" fill="#FFFFFF" stroke="#B6C4C0" stroke-width="1.5"/>',
    f'<path d="M1002 132 H1528 Q1540 132 1540 144 V218 H990 V144 Q990 132 1002 132" fill="{PERIPHERAL}"/>',
    svg_text(1020, 170, "PERIPHERAL DEVICE", 12, "#DCECEF", "700", extra='letter-spacing="1.4"'),
    svg_text(1020, 197, "nRF52840 · Zephyr BLE peripheral", 18, "#FFFFFF", "700"),
]


def add_svg_cards(x, start_y, labels, height, gap, accent, font_size):
    for index, label in enumerate(labels):
        y = start_y + index * (height + gap)
        svg.append(f'<rect x="{x}" y="{y}" width="474" height="{height}" rx="7" fill="#F5F8F6" stroke="#D6E0DC"/>')
        svg.append(f'<rect x="{x}" y="{y}" width="5" height="{height}" rx="2" fill="{accent}"/>')
        svg.append(svg_text(x + 21, y + height / 2 + 5, label, font_size, INK, "600"))


add_svg_cards(98, 250, CENTRAL_ITEMS, 72, 23, CENTRAL, 14)
add_svg_cards(1028, 238, PERIPHERAL_ITEMS, 58, 10, PERIPHERAL, 13)

svg.extend([
    '<rect x="685" y="142" width="230" height="82" rx="9" fill="#E7EEF0" stroke="#6F8C91" stroke-width="1.5"/>',
    svg_text(800, 174, "BLE WIRELESS MEDIUM", 12, "#31515A", "700", "middle", 'letter-spacing=".8"'),
    svg_text(800, 198, "standard BLE controller", 12, MUTED, "400", "middle"),
    '<path d="M610 176 H685 M915 176 H990" stroke="#6F8C91" stroke-width="1.7" stroke-dasharray="5 5"/>',
    '<circle cx="650" cy="176" r="3" fill="#6F8C91"/><circle cx="950" cy="176" r="3" fill="#6F8C91"/>',
    f'<line x1="990" y1="405" x2="620" y2="405" stroke="{TELEMETRY}" stroke-width="3" marker-end="url(#telemetryArrow)"/>',
    svg_text(800, 386, "TELEMETRY  ·  peripheral → central", 12, TELEMETRY, "700", "middle"),
    f'<line x1="990" y1="520" x2="620" y2="520" stroke="{ALARM}" stroke-width="3" marker-end="url(#alarmArrow)"/>',
    svg_text(800, 501, "ALARM NOTIFICATIONS  ·  peripheral → central", 11, ALARM, "700", "middle"),
    f'<line x1="620" y1="635" x2="990" y2="635" stroke="{CONFIG}" stroke-width="3" marker-end="url(#configArrow)"/>',
    svg_text(800, 616, "CONFIGURATION WRITES  ·  central → peripheral", 11, CONFIG, "700", "middle"),
    '<rect x="600" y="833" width="400" height="45" rx="6" fill="#EDF2EF" stroke="#C6D2CD"/>',
    svg_text(800, 853, "Simulated provider is default · hardware provider is optional", 11, MUTED, "600", "middle"),
    svg_text(800, 869, "Battery estimate remains simulated", 10, MUTED, "400", "middle"),
    svg_text(800, 948, "SHT45: I2C0 P0.26/P0.27 · ADXL1002: SAADC AIN0/P0.02 · physical validation not performed", 11, MUTED, "400", "middle"),
    '</svg>',
])

(OUT / "sentinel_ble_block_diagram.svg").write_text("\n".join(svg), encoding="utf-8")

image = Image.new("RGB", (WIDTH, HEIGHT), BG)
draw = ImageDraw.Draw(image)
draw.text((60, 35), "SENTINEL-BLE  /  PRODUCT ARCHITECTURE", font=font_title, fill=INK)
draw.text((60, 67), "nRF52840 · Zephyr RTOS · custom BLE telemetry and alarm service", font=font_subtitle, fill=MUTED)


def draw_panel(x0, x1, accent, eyebrow, title):
    draw.rounded_rectangle((x0, 132, x1, 912), radius=12, fill="#FFFFFF", outline=LINE, width=2)
    draw.rounded_rectangle((x0 + 1, 133, x1 - 1, 217), radius=11, fill=accent)
    draw.rectangle((x0 + 1, 204, x1 - 1, 217), fill=accent)
    draw.text((x0 + 29, 150), eyebrow, font=font_header_sub, fill="#E0EEE4")
    draw.text((x0 + 29, 174), title, font=font_header, fill="#FFFFFF")


draw_panel(60, 610, CENTRAL, "CENTRAL DEVICE", "nRF52840 · Zephyr BLE central")
draw_panel(990, 1540, PERIPHERAL, "PERIPHERAL DEVICE", "nRF52840 · Zephyr BLE peripheral")


def draw_cards(x, start_y, labels, height, gap, accent):
    for index, label in enumerate(labels):
        y = start_y + index * (height + gap)
        draw.rounded_rectangle((x, y, x + 474, y + height), radius=7, fill="#F5F8F6", outline="#D6E0DC", width=1)
        draw.rounded_rectangle((x, y, x + 6, y + height), radius=2, fill=accent)
        bbox = draw.textbbox((0, 0), label, font=font_card)
        text_height = bbox[3] - bbox[1]
        draw.text((x + 21, y + (height - text_height) / 2 - bbox[1]), label, font=font_card, fill=INK)


draw_cards(98, 250, CENTRAL_ITEMS, 72, 23, CENTRAL)
draw_cards(1028, 238, PERIPHERAL_ITEMS, 58, 10, PERIPHERAL)

draw.rounded_rectangle((685, 142, 915, 224), radius=9, fill="#E7EEF0", outline="#6F8C91", width=2)
draw.text((800, 160), "BLE WIRELESS MEDIUM", font=font_header_sub, fill="#31515A", anchor="ma")
draw.text((800, 183), "standard BLE controller", font=font_note, fill=MUTED, anchor="ma")
draw.line((610, 183, 685, 183), fill="#6F8C91", width=2)
draw.line((915, 183, 990, 183), fill="#6F8C91", width=2)
for cx in (650, 950):
    draw.ellipse((cx - 4, 179, cx + 4, 187), fill="#6F8C91")


def draw_arrow(start, end, y, color, label, direction):
    draw.line((start, y, end, y), fill=color, width=4)
    head = 12
    if direction == "left":
        draw.polygon([(end, y), (end + head, y - 7), (end + head, y + 7)], fill=color)
    else:
        draw.polygon([(end, y), (end - head, y - 7), (end - head, y + 7)], fill=color)
    draw.text(((start + end) / 2, y - 15), label, font=font_arrow, fill=color, anchor="mm", stroke_width=4, stroke_fill=BG)


draw_arrow(990, 620, 405, TELEMETRY, "TELEMETRY  ·  peripheral → central", "left")
draw_arrow(990, 620, 520, ALARM, "ALARM NOTIFICATIONS  ·  peripheral → central", "left")
draw_arrow(620, 990, 635, CONFIG, "CONFIGURATION WRITES  ·  central → peripheral", "right")
draw.rounded_rectangle((600, 833, 1000, 878), radius=6, fill="#EDF2EF", outline="#C6D2CD")
draw.text((800, 845), "Simulated provider is default · hardware provider is optional", font=font_note, fill=MUTED, anchor="ma")
draw.text((800, 864), "Battery estimate remains simulated", font=font_small, fill=MUTED, anchor="ma")
draw.text((800, 948), "SHT45: I2C0 P0.26/P0.27 · ADXL1002: SAADC AIN0/P0.02 · physical validation not performed", font=font_small, fill=MUTED, anchor="mm")

png_path = OUT / "sentinel_ble_block_diagram.png"
image.save(png_path, format="PNG", optimize=True)
print(f"Generated {OUT / 'sentinel_ble_block_diagram.svg'}")
print(f"Generated {png_path} ({image.width}x{image.height}, PNG)")
