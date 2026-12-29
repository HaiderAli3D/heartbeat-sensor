"""Writes the SVG diagrams in docs/images/. No dependencies.

    python tools/make_diagrams.py

The wiring diagram reads its GPIO numbers from include/config.h and stops with an error if they
no longer match the header pins below.
"""
import base64
import math
import os
import re
from html import escape

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(REPO, "docs", "images")
BG, PANEL, LINE, TXT, DIM = "#15181d", "#1f242b", "#3a424d", "#eceff3", "#a3adba"
ACCENT = "#ff7a2f"
C = {"5v": "#ff5a52", "3v3": "#ff9f43", "gnd": "#8b95a3", "lcd": "#4cc2ff", "radar": "#5fe08f", "amp": "#c792ff",
     "btn": "#ffd84d"}


class Svg:
    def __init__(self, w, h, title, desc):
        self.w, self.h, self.b = w, h, []
        self.head = (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" role="img" '
                     f'aria-label="{escape(title, True)}" font-family="Segoe UI, Helvetica, Arial, sans-serif">'
                     f'<title>{escape(title)}</title><desc>{escape(desc)}</desc>')
        self.rect(0, 0, w, h, BG, r=14)

    def raw(self, s):
        self.b.append(s)

    def rect(self, x, y, w, h, fill=PANEL, stroke=None, r=8, sw=1.5, extra=""):
        s = f' stroke="{stroke}" stroke-width="{sw}"' if stroke else ""
        self.raw(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="{fill}"{s} {extra}/>')

    def text(self, x, y, s, size=15, fill=TXT, anchor="start", weight=400, mono=False):
        f = ' font-family="Consolas, Menlo, monospace"' if mono else ""
        self.raw(f'<text x="{x}" y="{y}" font-size="{size}" fill="{fill}" text-anchor="{anchor}" '
                 f'font-weight="{weight}"{f}>{escape(s)}</text>')

    def path(self, d, color, w=2.5, fill="none", extra=""):
        self.raw(f'<path d="{d}" fill="{fill}" stroke="{color}" stroke-width="{w}" stroke-linejoin="round" '
                 f'stroke-linecap="round" {extra}/>')

    def dot(self, x, y, r, fill, stroke=None):
        s = f' stroke="{stroke}" stroke-width="1.5"' if stroke else ""
        self.raw(f'<circle cx="{x}" cy="{y}" r="{r}" fill="{fill}"{s}/>')

    def head_at(self, x, y, ang, color, s=9):
        a = math.radians(ang)
        p = [(x, y)] + [(x - s * math.cos(a + k), y - s * math.sin(a + k)) for k in (.45, -.45)]
        self.raw(f'<polygon points="{" ".join(f"{u:.1f},{v:.1f}" for u, v in p)}" fill="{color}"/>')

    def save(self, name):
        with open(os.path.join(OUT, name), "w", encoding="utf-8", newline="\n") as f:
            f.write(self.head + "\n" + "\n".join(self.b) + "\n</svg>\n")


# ------------------------------------------------------------------ wiring
J1 = ["3V3", "RST", "2", "3", "0", "1", "6", "7", "8", "9", "10", "26", "25", "5V", "GND", "VBAT"]
J3 = ["GND", "TX", "RX", "24", "23", "15", "27", "4", "5", "NC", "28", "GND", "14", "13", "GND", "VBAT"]
# (module, its pin, net, header, header pin number, colour group, config.h name)
WIRES = [
    ("lcd", "VCC", "J1", 1, "3v3", None), ("lcd", "RST", "J1", 2, "lcd", None),
    ("lcd", "BL", "J1", 6, "lcd", "PIN_LCD_BL"), ("lcd", "DIN", "J1", 9, "lcd", "PIN_LCD_MOSI"),
    ("lcd", "CS", "J1", 10, "lcd", "PIN_LCD_CS"), ("lcd", "DC", "J1", 11, "lcd", "PIN_LCD_DC"),
    ("lcd", "CLK", "J3", 4, "lcd", "PIN_LCD_SCK"),
    ("radar", "RX", "J1", 4, "radar", "PIN_RADAR_TX"), ("radar", "TX", "J1", 5, "radar", "PIN_RADAR_RX"),
    ("amp", "DIN", "J3", 5, "amp", "PIN_I2S_DOUT"), ("amp", "BCLK", "J3", 8, "amp", "PIN_I2S_BCLK"),
    ("amp", "LRC", "J3", 9, "amp", "PIN_I2S_LRC"), ("btn", "A", "J1", 3, "btn", "PIN_BUTTON"),
]


def check_pins():
    with open(os.path.join(REPO, "include", "config.h"), encoding="utf-8") as f:
        cfg = dict(re.findall(r"#define\s+(PIN_\w+)\s+(-?\d+)", f.read()))
    seen = set()
    for _, _, hdr, n, _, name in WIRES:
        if name:
            got = (J1 if hdr == "J1" else J3)[n - 1]
            assert cfg[name] == got, f"{name} is GPIO{cfg[name]} in config.h but {hdr}-{n} is {got}"
            seen.add(name)
    missing = {k for k, v in cfg.items() if v != "-1"} - seen
    assert not missing, f"not in the diagram: {missing}"


def wiring():
    check_pins()
    s = Svg(1400, 975, "Heartbeat Sensor wiring diagram",
            "Every wire between the ESP32-C5 board, the LCD, the LD2450 radar, the MAX98357A amplifier, the speaker and "
            "the button. The same connections are listed as a table in the build guide.")
    s.text(40, 48, "Wiring", 28, weight=700)
    s.text(40, 74, "Board seen from the chip side, USB-C ports at the bottom. Same label = same wire. "
           "In the case it lies chips down, so left and right swap.", 16, DIM)
    # board
    bx, bw, top, pitch = 560, 280, 150, 40
    y = lambda n: top + 44 + (n - 1) * pitch
    s.rect(bx, top - 26, bw, 16 * pitch + 122, "#0d0f12", LINE, 14)
    s.rect(bx + 72, top - 8, bw - 144, 172, "#aab1ba", None, 6)
    s.text(bx + bw / 2, top + 72, "ESP32-C5", 20, "#15181d", "middle", 700)
    s.text(bx + bw / 2, top + 96, "module", 15, "#15181d", "middle")
    s.text(bx + bw / 2, top + 330, "Waveshare", 17, TXT, "middle", 600)
    s.text(bx + bw / 2, top + 353, "ESP32-C5-WIFI6-KIT", 15, DIM, "middle")
    uy = top + 16 * pitch + 42
    for x, n, c in ((bx + 78, "USB", "#aab1ba"), (bx + bw - 78, "UART", ACCENT)):
        s.rect(x - 36, uy, 72, 62, c, None, 10)
        s.text(x, uy + 38, n, 16, "#15181d", "middle", 700)
    s.text(bx + bw / 2, uy + 84, "Flash, serial log and power: UART port", 15, ACCENT, "middle", 600)
    used = {(h, n): g for _, _, h, n, g, _ in WIRES} | {("J1", 14): "5v", ("J1", 15): "gnd", ("J3", 1): "gnd",
                                                        ("J3", 12): "gnd", ("J3", 15): "gnd"}
    s.text(bx - 2, top - 38, "J1", 16, DIM, "start", 700)
    s.text(bx + bw + 2, top - 38, "J3", 16, DIM, "end", 700)
    for hdr, pins, side in (("J1", J1, -1), ("J3", J3, 1)):
        px = bx + 16 if side < 0 else bx + bw - 16
        for i, nm in enumerate(pins, 1):
            g = used.get((hdr, i))
            col = C[g] if g else "#4a525d"
            s.dot(px, y(i), 8, col if g else BG, col)
            lab = f"IO{nm}" if nm.isdigit() else nm
            s.text(px - side * 17, y(i) + 5, lab, 14, TXT if g else "#828c99", "start" if side < 0 else "end",
                   600 if g else 400, True)
    # warnings on the pins people get wrong
    for hdr, n, msg in (("J1", 7, "IO6: don't use (battery sense)"), ("J1", 16, "VBAT: leave empty"),
                        ("J3", 16, "VBAT: leave empty")):
        side = -1 if hdr == "J1" else 1
        px = bx + 16 if side < 0 else bx + bw - 16
        s.path(f"M{px-6} {y(n)-6}L{px+6} {y(n)+6}M{px+6} {y(n)-6}L{px-6} {y(n)+6}", "#ff5a52", 3)
        s.text(px + side * 24, y(n) + 5, msg, 14, "#ff8a84", "end" if side < 0 else "start", 600)
    # net tags on the board side
    tag = {}
    for mod, pin, hdr, n, g, _ in WIRES:
        tag[(hdr, n)] = ({"lcd": "LCD", "radar": "Radar", "amp": "Amp", "btn": "Button"}[mod] +
                         ("" if mod == "btn" else " " + pin), g)
    tag[("J1", 14)] = ("5V rail", "5v")
    for p in (("J1", 15), ("J3", 1), ("J3", 12), ("J3", 15)):
        tag[p] = ("GND rail", "gnd")

    def pill(x, yy, label, g, anchor):
        w = 18 + 8.6 * len(label)
        x0 = x if anchor == "start" else x - w
        s.rect(x0, yy - 14, w, 28, BG, C[g], 14, 2)
        s.text(x0 + w / 2, yy + 5, label, 14, C[g], "middle", 600)
        return w
    for (hdr, n), (label, g) in tag.items():
        side = -1 if hdr == "J1" else 1
        px = bx + 16 if side < 0 else bx + bw - 16
        s.path(f"M{px + side * 9} {y(n)}H{px + side * 52}", C[g], 3)
        pill(px + side * 52, y(n), label, g, "end" if side < 0 else "start")

    # module cards
    def card(x, yy, w, name, sub, rows, key):
        h = 74 + 36 * len(rows)
        s.rect(x, yy, w, h, PANEL, C[key], 12, 2)
        s.text(x + 18, yy + 30, name, 18, weight=700)
        s.text(x + 18, yy + 51, sub, 14, DIM)
        for i, (pin, dest, g) in enumerate(rows):
            ry = yy + 82 + i * 36
            s.dot(x + 26, ry, 7, C[g])
            s.text(x + 44, ry + 5, pin, 15, TXT, weight=600, mono=True)
            s.path(f"M{x + 104} {ry}H{x + 134}", C[g], 3)
            s.text(x + 144, ry + 5, dest, 15, C[g], weight=600)
        return h

    def dest(mod, pin):
        for m, p, h, n, g, _ in WIRES:
            if (m, p) == (mod, pin):
                nm = (J1 if h == "J1" else J3)[n - 1]
                return (pin if mod != "btn" else "leg 1", f"{'GPIO' + nm if nm.isdigit() else nm}  ({h}-{n})", g)
    R5, RG = ("5V rail  (J1-14)", "5v"), ("GND rail", "gnd")
    card(40, 110, 290, "2.0\" LCD (ST7789V)", "SPI. CLK may be marked SCK or SCL",
         [dest("lcd", "VCC"), ("GND", *RG)] + [dest("lcd", p) for p in ("DIN", "CLK", "CS", "RST", "DC", "BL")], "lcd")
    card(40, 510, 290, "HLK-LD2450 radar", "UART. TX and RX cross over",
         [("5V", *R5), dest("radar", "RX"), dest("radar", "TX"), ("GND", *RG)], "radar")
    card(1070, 110, 290, "MAX98357A amplifier", "I2S. Leave SD and GAIN empty",
         [("VIN", *R5), ("GND", *RG), dest("amp", "DIN"), dest("amp", "BCLK"), dest("amp", "LRC"),
          ("+ / -", "Speaker, 4 or 8 ohm", "amp")], "amp")
    card(1070, 430, 290, "Button (6 x 6 mm)", "No resistor needed", [dest("btn", "A"), ("leg 2", *RG)], "btn")
    # rails
    yy = 610
    s.rect(1070, yy, 290, 206, PANEL, LINE, 12)
    s.text(1088, yy + 30, "Power rails", 18, weight=700)
    for i, (t1, t2, g) in enumerate((("5V rail", "J1-14 to radar and amp", "5v"),
                                     ("GND rail", "Any GND pin, to every module", "gnd"),
                                     ("3V3", "J1-1 to the LCD only", "3v3"))):
        s.dot(1096, yy + 60 + i * 50, 7, C[g])
        s.text(1114, yy + 65 + i * 50, t1, 15, C[g], weight=600)
        s.text(1114, yy + 85 + i * 50, t2, 14, DIM)
    s.rect(40, 760, 290, 170, PANEL, ACCENT, 12)
    s.text(58, 790, "Check before power-up", 17, ACCENT, weight=700)
    for i, t in enumerate(("5V never goes to a GPIO or 3V3.", "Radar TX goes to GPIO0, RX to GPIO3.",
                           "LCD clock is on GPIO24, not GPIO6.", "Trust the labels on your modules:",
                           "pin order can differ by maker.")):
        s.text(58, 816 + i * 23, t, 14.5, TXT)
    s.save("wiring.svg")


# ------------------------------------------------------------------ system
def system():
    s = Svg(1200, 430, "How the parts connect",
            "Radar to ESP32-C5 over UART, ESP32-C5 to LCD over SPI and to the amplifier over I2S; one button.")

    def node(x, y, w, h, t, sub, col):
        s.rect(x, y, w, h, PANEL, col, 12, 2)
        s.text(x + w / 2, y + 36, t, 20, TXT, "middle", 700)
        for i, l in enumerate(sub):
            s.text(x + w / 2, y + 62 + i * 21, l, 15, DIM, "middle")
    node(40, 60, 230, 130, "LD2450 radar", ["24 GHz, up to 3 people", "about 11 reports a second"], C["radar"])
    node(40, 280, 230, 100, "Button", ["sensitivity, brightness, range"], C["btn"])
    s.rect(440, 40, 320, 350, PANEL, ACCENT, 14, 2.5)
    s.text(600, 78, "ESP32-C5", 22, TXT, "middle", 700)
    for i, (t, d) in enumerate((("Track", "match reports to people"), ("Filter", "drop ghosts and duplicates"),
                                ("Pulse", "one scan wave per second"), ("Draw + play", "about 30 fps, live sound"))):
        y = 98 + i * 71
        s.rect(464, y, 272, 54, BG, LINE, 8)
        s.text(600, y + 23, t, 16, ACCENT, "middle", 700)
        s.text(600, y + 43, d, 14, DIM, "middle")
        if i < 3:
            s.path(f"M600 {y+54}V{y+64}", ACCENT, 2)
            s.head_at(600, y + 70, 90, ACCENT, 8)
    node(930, 60, 230, 130, "2.0\" LCD", ["ST7789, 320 x 240", "the sonar screen"], C["lcd"])
    node(930, 250, 230, 130, "MAX98357A amp", ["and speaker", "ping and contact blips"], C["amp"])

    def link(x0, x1, y, col, t, sub="", back=False):
        s.path(f"M{x0 + (8 if back else 0)} {y}H{x1 - 8}", col, 3)
        s.head_at(x1, y, 0, col, 12)
        if back:
            s.head_at(x0, y, 180, col, 12)
        s.text((x0 + x1) / 2, y - 12, t, 15, col, "middle", 700)
        s.text((x0 + x1) / 2, y + 24, sub, 14, DIM, "middle")
    link(272, 438, 125, C["radar"], "UART", "256000 baud", True)
    link(272, 438, 330, C["btn"], "GPIO2")
    link(762, 928, 125, C["lcd"], "SPI + DMA", "40 MHz")
    link(762, 928, 315, C["amp"], "I2S", "16 kHz, 16-bit")
    s.save("system.svg")


# ------------------------------------------------------------------ screen guide
def screen_guide():
    s = Svg(1200, 640, "What the screen shows", "The sonar screen with labels for each element.")
    with open(os.path.join(OUT, "screen-contact.png"), "rb") as f:
        b = base64.b64encode(f.read()).decode()
    ox, oy = 280, 80
    s.rect(ox - 10, oy - 10, 660, 500, "#000", LINE, 10)
    s.raw(f'<image x="{ox}" y="{oy}" width="640" height="480" href="data:image/png;base64,{b}" '
          f'style="image-rendering:pixelated"/>')

    def call(px, py, side, ly, t, lines):
        """px, py in screenshot pixels (640 x 480)."""
        x, yy = ox + px, oy + py
        ex = 250 if side == "L" else 950
        s.path(f"M{x} {yy}L{ex} {ly}", ACCENT, 1.8)
        s.dot(x, yy, 5, ACCENT, BG)
        tx, an = (240, "end") if side == "L" else (960, "start")
        s.text(tx, ly + 2, t, 17, TXT, an, 700)
        for i, l in enumerate(lines):
            s.text(tx, ly + 24 + i * 20, l, 14.5, DIM, an)
    s.text(600, 46, "What the screen shows", 24, TXT, "middle", 700)
    call(18, 58, "L", 120, "Range", ["Distance at the outer edge", "Hold the button to change it"])
    call(96, 322, "L", 425, "Field of view", ["60 degrees either side"])
    call(218, 250, "L", 300, "Scan wave", ["Sweeps out once a second"])
    call(306, 446, "L", 500, "You", ["Always at the bottom"])
    call(350, 62, "R", 200, "Contacts", ["People tracked right now", "Red when above zero"])
    call(622, 50, "R", 110, "Sound", ["OFF, LOW or HIGH"])
    call(356, 262, "R", 400, "Contact", ["A person. Bright when the", "wave hits, then fades"])
    call(374, 210, "R", 300, "Range rings", ["Labelled in metres"])
    s.text(600, 612, "Screenshot from the real drawing code, with simulated people.", 14.5, DIM, "middle")
    s.save("screen-guide.svg")


# ------------------------------------------------------------------ coverage
def coverage():
    s = Svg(1140, 640, "Radar coverage from above", "A 120 degree fan with 2, 4 and 6 metre ranges and the ignored zone.")
    ax, ay, k = 440, 575, 72.0

    def pt(r, deg):
        a = math.radians(deg)
        return ax + r * k * math.sin(a), ay - r * k * math.cos(a)

    def fan(r, fill, op):
        (x0, y0), (x1, y1) = pt(r, -60), pt(r, 60)
        s.raw(f'<path d="M{ax} {ay}L{x0:.1f} {y0:.1f}A{r*k} {r*k} 0 0 1 {x1:.1f} {y1:.1f}Z" fill="{fill}" '
              f'fill-opacity="{op}" stroke="{fill}" stroke-width="2"/>')
    for r, op in ((6, .10), (4, .12), (2, .16)):
        fan(r, "#5fe08f", op)
    fan(1.2, "#ffd84d", .28)
    fan(.5, "#ff5a52", .75)
    for r in (2, 4, 6):
        x, yy = pt(r, 0)
        s.text(x, yy + 24, f"{r} m", 17, TXT, "middle", 700)
    for d in (-60, 60):
        x, yy = pt(6.3, d)
        s.text(x, yy, f"{abs(d)}°", 17, DIM, "middle", 600)
    for r, d in ((3.1, -24), (4.8, 26)):
        x, yy = pt(r, d)
        s.dot(x, yy, 15, "#ff5a52")
        s.dot(x, yy, 25, "none", "#ff5a52")
    s.rect(ax - 13, ay - 4, 26, 40, "#0d0f12", TXT, 5)
    s.text(ax + 26, ay + 26, "Sensor", 15, TXT, weight=600)
    s.text(40, 48, "What the radar covers, from above", 24, weight=700)
    s.text(40, 74, "To scale. Defaults: 6 m range, MED sensitivity.", 15, DIM)
    s.rect(850, 310, 260, 300, PANEL, LINE, 12)
    for i, (c, t, a, b2) in enumerate((("#5fe08f", "Normal zone", "Shown after 5 radar", "frames, about 0.45 s"),
                                       ("#ffd84d", "Near zone, under 1.2 m", "Needs 10 frames,", "about 0.9 s"),
                                       ("#ff5a52", "Ignored, under 0.5 m", "Your own hands", "and body"))):
        yy = 346 + i * 90
        s.rect(868, yy - 13, 18, 18, c, None, 4)
        s.text(896, yy + 2, t, 16, TXT, weight=600)
        s.text(896, yy + 24, a, 14.5, DIM)
        s.text(896, yy + 44, b2, 14.5, DIM)
    s.save("radar-coverage.svg")


# ------------------------------------------------------------------ flows
def flow(name, title, desc, start, checks, end):
    """A row of checks. Each check is (lines, answer to go on, answer to stop, (result lines), colour)."""
    n = len(checks)
    bw, gap, x0, y0, bh = 190, 62, 36, 40, 92
    w = x0 * 2 + 130 + (gap + bw) * (n + 1)
    s = Svg(w, 300, title, desc)

    def box(x, y, bwid, h, lines, col, fill=PANEL, size=16):
        s.rect(x, y, bwid, h, fill, col, 10, 2)
        for i, l in enumerate(lines):
            s.text(x + bwid / 2, y + h / 2 + 6 + (i - (len(lines) - 1) / 2) * 22, l, size, TXT, "middle", 600)
    box(x0, y0, 130, bh, start, "#8b95a3")
    x = x0 + 130
    label = ""
    for lines, go, stop, res, col in checks:
        s.path(f"M{x} {y0+bh/2}H{x+gap-9}", ACCENT, 2.5)
        s.head_at(x + gap, y0 + bh / 2, 0, ACCENT, 11)
        s.text(x + gap / 2 - 2, y0 + bh / 2 - 10, label, 14.5, ACCENT, "middle", 600)
        x += gap
        box(x, y0, bw, bh, lines, ACCENT)
        s.path(f"M{x+bw/2} {y0+bh}V{y0+bh+45}", col, 2.5)
        s.head_at(x + bw / 2, y0 + bh + 54, 90, col, 11)
        s.text(x + bw / 2 + 12, y0 + bh + 30, stop, 14.5, col, weight=600)
        box(x, y0 + bh + 56, bw, 72, res, col, BG, 15)
        x, label = x + bw, go
    s.path(f"M{x} {y0+bh/2}H{x+gap-9}", ACCENT, 2.5)
    s.head_at(x + gap, y0 + bh / 2, 0, ACCENT, 11)
    s.text(x + gap / 2 - 2, y0 + bh / 2 - 10, label, 14.5, ACCENT, "middle", 600)
    box(x + gap, y0, bw, bh, end, "#5fe08f")
    s.save(name)


def flows():
    grey, blue = "#8b95a3", "#4cc2ff"
    flow("button-logic.svg", "How button presses are told apart",
         "Held for 0.7 seconds changes the range. Pressed again within 0.3 seconds changes brightness. Otherwise sensitivity.",
         ["Press"], [(["Held for 0.7 s?"], "no", "yes", ["Range"], blue),
                     (["Pressed again", "within 0.3 s?"], "no", "yes", ["Brightness"], blue)], ["Sensitivity"])
    flow("filters.svg", "How a radar report becomes a contact",
         "Reports that are too close are dropped, ghosts start again, new tracks wait, duplicates are hidden, the rest are shown.",
         ["Radar", "report"],
         [(["Closer than the", "minimum range?"], "no", "yes", ["Dropped: your", "hands or body"], grey),
          (["Range changes but", "almost no Doppler?"], "no", "yes", ["Ghost: hidden,", "starts again"], grey),
          (["Seen in enough", "frames in a row?"], "yes", "no", ["Wait"], grey),
          (["Duplicate of a", "better track?"], "no", "yes", ["Hidden"], grey)], ["Shown on the", "next scan wave"])


if __name__ == "__main__":
    wiring(), system(), screen_guide(), coverage(), flows()
    print("wrote 6 diagrams")
