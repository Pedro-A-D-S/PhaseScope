"""Generate 3 genuinely distinct visual direction mockups (1920x1080) + Light theme companion for PhaseScope."""
import math
import os
from PIL import Image, ImageDraw, ImageFont

OUT_DIR = "design_mockups"
os.makedirs(OUT_DIR, exist_ok=True)

def load_font(candidates, size):
    for name in candidates:
        path = os.path.join("C:/Windows/Fonts", name)
        if os.path.exists(path):
            return ImageFont.truetype(path, size)
    return ImageFont.load_default()

UI_REG = ["seguisb.ttf", "segoeui.ttf", "arial.ttf"]
UI_SEMI = ["seguisb.ttf", "segoeuib.ttf", "arialbd.ttf"]
MONO_REG = ["CascadiaMono.ttf", "consola.ttf", "cour.ttf"]
MONO_BOLD = ["CascadiaMono.ttf", "consolab.ttf", "courbd.ttf"]

F_HERO = load_font(MONO_BOLD, 34)
F_KPI = load_font(MONO_BOLD, 28)
F_TITLE = load_font(UI_SEMI, 14)
F_UI = load_font(UI_REG, 13)
F_UI_SM = load_font(UI_REG, 11)
F_MONO = load_font(MONO_REG, 13)
F_MONO_SM = load_font(MONO_REG, 11)
F_WORDMARK = load_font(UI_SEMI, 15)

DARK = {
    "canvas": (0, 0, 0),
    "surface": (9, 12, 16),
    "well": (13, 17, 23),
    "stage_bg": (4, 6, 9),
    "rule": (32, 39, 49),
    "rule_soft": (22, 27, 35),
    "ink": (230, 234, 240),
    "ink2": (145, 156, 172),
    "muted": (91, 102, 120),
    "amber": (229, 169, 59),
    "amber_dim": (105, 76, 28),
    "teal": (50, 197, 173),
    "teal_dim": (20, 82, 74),
    "red": (229, 83, 75),
    "steel": (110, 132, 162),
}

LIGHT = {
    "canvas": (243, 245, 248),
    "surface": (255, 255, 255),
    "well": (232, 237, 243),
    "stage_bg": (20, 25, 33),
    "rule": (203, 211, 222),
    "rule_soft": (218, 224, 233),
    "ink": (17, 22, 29),
    "ink2": (74, 86, 104),
    "muted": (111, 124, 143),
    "amber": (166, 106, 0),
    "amber_dim": (226, 200, 145),
    "teal": (13, 122, 104),
    "teal_dim": (168, 218, 210),
    "red": (196, 50, 43),
    "steel": (90, 111, 140),
}

def draw_brand_glyph(d, cx, cy, r, pal):
    d.ellipse([cx-r, cy-r, cx+r, cy+r], fill=(12, 15, 20), outline=pal["steel"], width=1)
    d.arc([cx-r+3, cy-r+3, cx+r-3, cy+r-3], start=180, end=90, fill=pal["teal"], width=2)
    d.line([cx, cy-r+1, cx, cy-r+5], fill=(230, 234, 240), width=2)
    for deg in (-60, -35, -10):
        a = math.radians(deg)
        d.line([cx+math.cos(a)*(r-6), cy+math.sin(a)*(r-6), cx+math.cos(a)*(r-2), cy+math.sin(a)*(r-2)], fill=pal["amber"], width=2)

def draw_pan_stage(d, x0, y0, x1, y1, pal, curtain_frac=0.5, label_style="minimal"):
    d.rectangle([x0, y0, x1, y1], fill=pal["stage_bg"])
    w = x1 - x0
    h = y1 - y0
    cx = x0 + int(w * curtain_frac)
    cy = (y0 + y1) // 2

    # Horizon subtle lines
    d.line([x0, cy, x1, cy], fill=(32, 42, 54), width=1)
    d.line([x0, cy - h//4, x1, cy - h//4], fill=(18, 24, 32), width=1)
    d.line([x0, cy + h//4, x1, cy + h//4], fill=(18, 24, 32), width=1)

    # Left side: RAW engine bucketing (shows visible judder double-ghosting + uneven spacing!)
    spacing = 86
    for i in range(-1, w // spacing + 2):
        # Simulate slight bucket jitter on left side
        bx = x0 + i * spacing + 18
        if bx >= cx:
            continue
        jitter = 9 if (i % 6 == 2) else 0
        # Subtle motion ghost showing integer-bucket micro-stutter
        d.rectangle([bx - 12, y0 + 58, bx - 4, y1 - 58], fill=(82, 58, 24))
        d.rectangle([bx + jitter - 4, y0 + 48, bx + jitter + 4, y1 - 48], fill=(229, 169, 59))
        # Fine vernier cross-tick
        d.line([bx + jitter - 10, cy, bx + jitter + 10, cy], fill=(245, 224, 180), width=1)
        if i % 2 == 0 and bx + 16 < cx:
            d.text((bx + jitter + 8, y1 - 40), f"{i*10:02d}°", fill=(120, 96, 56), font=F_MONO_SM)

    # Right side: SUB-FRAME RESAMPLED (razor crisp uniform teal columns!)
    for i in range(-1, w // spacing + 2):
        bx = x0 + i * spacing + 18
        if bx <= cx:
            continue
        d.rectangle([bx - 4, y0 + 48, bx + 4, y1 - 48], fill=(50, 197, 173))
        d.line([bx - 10, cy, bx + 10, cy], fill=(215, 248, 242), width=1)
        if i % 2 == 0 and bx + 28 < x1:
            d.text((bx + 8, y1 - 40), f"{i*10:02d}°", fill=(58, 125, 114), font=F_MONO_SM)

    # Optical curtain line + delicate diamond handle
    d.line([cx, y0, cx, y1], fill=(230, 234, 240), width=1)
    d.polygon([(cx, cy-9), (cx+7, cy), (cx, cy+9), (cx-7, cy)], fill=(12, 16, 22), outline=(230, 234, 240))

    # Stamps
    d.rectangle([x0+18, y0+14, x0+248, y0+40], fill=(10, 12, 16), outline=(72, 55, 24))
    d.rectangle([x0+24, y0+22, x0+30, y0+32], fill=(229, 169, 59))
    d.text((x0+38, y0+19), "RAW · INTEGER BUCKET (6/6/7)", fill=(235, 210, 165), font=F_MONO_SM)

    d.rectangle([x1-270, y0+14, x1-18, y0+40], fill=(10, 12, 16), outline=(24, 78, 70))
    d.rectangle([x1-264, y0+22, x1-258, y0+32], fill=(50, 197, 173))
    d.text((x1-250, y0+19), "RESAMPLED · SUB-FRAME QPC", fill=(185, 240, 230), font=F_MONO_SM)

    # Subtle bottom-center live source pill
    pw = 250
    d.rectangle([cx - pw//2, y1 - 36, cx + pw//2, y1 - 12], fill=(10, 13, 18), outline=(42, 52, 66))
    d.ellipse([cx - pw//2 + 12, y1 - 28, cx - pw//2 + 20, y1 - 20], fill=(50, 197, 173))
    d.text((cx - pw//2 + 28, y1 - 31), "AUTO SWEEP · 1000Hz → 165.06Hz", fill=(215, 224, 235), font=F_MONO_SM)

def draw_polar_clock(d, cx, cy, r, pal):
    # Subtle outer concentric measurement rings
    d.ellipse([cx-r, cy-r, cx+r, cy+r], fill=pal["well"], outline=pal["rule"], width=1)
    d.ellipse([cx-int(r*0.72), cy-int(r*0.72), cx+int(r*0.72), cy+int(r*0.72)], outline=pal["rule_soft"], width=1)
    d.ellipse([cx-int(r*0.42), cy-int(r*0.42), cx+int(r*0.42), cy+int(r*0.42)], outline=pal["rule_soft"], width=1)

    # Degree tick marks
    for deg in range(0, 360, 15):
        a = math.radians(deg - 90)
        inner = r - (12 if deg % 90 == 0 else (7 if deg % 30 == 0 else 4))
        col = pal["ink2"] if deg % 90 == 0 else pal["muted"]
        d.line([cx+math.cos(a)*inner, cy+math.sin(a)*inner, cx+math.cos(a)*(r-1), cy+math.sin(a)*(r-1)], fill=col, width=1)

    # VBlank Meridian highlight at 0 deg (12 o'clock)
    d.line([cx, cy-r-6, cx, cy-int(r*0.35)], fill=pal["teal"], width=2)
    d.text((cx-36, cy-r-24), "0° VBLANK", fill=pal["teal"], font=F_MONO_SM)
    d.text((cx-14, cy+r+8), "180°", fill=pal["muted"], font=F_MONO_SM)
    d.text((cx+r+8, cy-7), "90°", fill=pal["muted"], font=F_MONO_SM)
    d.text((cx-r-34, cy-7), "270°", fill=pal["muted"], font=F_MONO_SM)

    # Precessing USB packet arrival radial ticks (simulating real 1000Hz vs 165.06Hz drift)
    for k in range(42):
        # Phase precession ~20.9 deg per frame wrapping around
        deg = (k * 59.3 + 12) % 360
        a = math.radians(deg - 90)
        fade = 0.25 + 0.75 * (k / 42.0)
        base = pal["amber"] if k % 6 == 0 else pal["teal"]
        col = tuple(int(c * fade + pal["well"][i] * (1 - fade)) for i, c in enumerate(base))
        r0 = int(r * (0.58 if k % 6 == 0 else 0.74))
        r1 = r - 14
        d.line([cx+math.cos(a)*r0, cy+math.sin(a)*r0, cx+math.cos(a)*r1, cy+math.sin(a)*r1], fill=col, width=2 if k > 35 else 1)

    # Current precession needle
    cur_a = math.radians(228 - 90)
    d.line([cx, cy, cx+math.cos(cur_a)*(r-18), cy+math.sin(cur_a)*(r-18)], fill=pal["ink"], width=2)
    d.ellipse([cx-4, cy-4, cx+4, cy+4], fill=pal["amber"])

    # Center readout
    d.text((cx-38, cy+16), "BEAT FREQ", fill=pal["muted"], font=F_MONO_SM)
    d.text((cx-40, cy+30), "9.64 Hz", fill=pal["ink"], font=F_TITLE)

def draw_bucket_strip(d, x0, y0, x1, y1, pal):
    d.rectangle([x0, y0, x1, y1], fill=pal["well"], outline=pal["rule"], width=1)
    d.text((x0+14, y0+10), "PACKETS / FRAME BUCKET STREAM (LAST 48 VBLANKS)", fill=pal["ink2"], font=F_MONO_SM)
    d.text((x1-200, y0+10), "PATTERN: 6 · 6 · 7 · 6 · 6 · 7", fill=pal["amber"], font=F_MONO_SM)

    inner_x0, inner_x1 = x0 + 18, x1 - 18
    inner_y0, inner_y1 = y0 + 36, y1 - 24
    n = 48
    gap = 4
    bw = (inner_x1 - inner_x0 - gap * (n - 1)) / n
    max_h = inner_y1 - inner_y0
    for i in range(n):
        count = 7 if (i % 17 in (0, 6, 12)) else 6
        bh = int(max_h * (count / 8.0))
        bx = inner_x0 + i * (bw + gap)
        col = pal["amber"] if count == 7 else pal["teal_dim"]
        if count == 6:
            # subtle top cap in teal
            d.rectangle([bx, inner_y1 - bh, bx + bw, inner_y1], fill=pal["teal_dim"])
            d.rectangle([bx, inner_y1 - bh, bx + bw, inner_y1 - bh + 2], fill=pal["teal"])
        else:
            d.rectangle([bx, inner_y1 - bh, bx + bw, inner_y1], fill=col)
            d.rectangle([bx, inner_y1 - bh, bx + bw, inner_y1 - bh + 2], fill=pal["amber"])
        if i % 6 == 0:
            d.text((bx, inner_y1 + 4), str(count), fill=pal["amber"] if count == 7 else pal["muted"], font=F_MONO_SM)

def draw_velocity_trace(d, x0, y0, x1, y1, pal):
    d.rectangle([x0, y0, x1, y1], fill=pal["well"], outline=pal["rule"], width=1)
    d.text((x0+14, y0+10), "ANGULAR VELOCITY RIPPLE TRACE (RAW vs SUB-FRAME RESAMPLED)", fill=pal["ink2"], font=F_MONO_SM)
    d.text((x1-250, y0+10), "— RAW 16.5%   — RESAMPLED 0.4%", fill=pal["ink2"], font=F_MONO_SM)

    gx0, gx1 = x0 + 48, x1 - 18
    gy0, gy1 = y0 + 38, y1 - 22
    mid_y = (gy0 + gy1) // 2
    for frac, lbl in ((0.0, "+20%"), (0.5, "  0%"), (1.0, "-20%")):
        yy = int(gy0 + (gy1 - gy0) * frac)
        d.line([gx0, yy, gx1, yy], fill=pal["rule"] if frac == 0.5 else pal["rule_soft"], width=1)
        d.text((x0 + 10, yy - 7), lbl, fill=pal["muted"], font=F_MONO_SM)

    # Raw sawtooth/step wave (Amber)
    pts_raw = []
    pts_res = []
    n = 64
    for i in range(n):
        xx = gx0 + (gx1 - gx0) * i / (n - 1)
        spike = (i % 17 in (0, 6, 12))
        val_raw = 0.62 if spike else -0.14
        val_res = 0.02 * math.sin(i * 0.45)
        pts_raw.append((xx, mid_y - val_raw * (gy1 - gy0) * 0.45))
        pts_res.append((xx, mid_y - val_res * (gy1 - gy0) * 0.45))
    # Step-plot for raw
    step_pts = []
    for i in range(len(pts_raw) - 1):
        step_pts.append(pts_raw[i])
        step_pts.append((pts_raw[i+1][0], pts_raw[i][1]))
    step_pts.append(pts_raw[-1])
    d.line(step_pts, fill=pal["amber"], width=2)
    d.line(pts_res, fill=pal["teal"], width=2)

def draw_topbar(d, W, pal, active_tab=0):
    d.rectangle([0, 0, W, 48], fill=pal["surface"])
    d.line([0, 48, W, 48], fill=pal["rule"], width=1)
    draw_brand_glyph(d, 28, 24, 12, pal)
    d.text((48, 15), "PHASESCOPE", fill=pal["ink"], font=F_WORDMARK)

    tabs = ["1  Phase Bench", "2  Harmonic Matrix", "3  Controller", "4  Compare"]
    tx = 210
    for i, t in enumerate(tabs):
        col = pal["ink"] if i == active_tab else pal["ink2"]
        d.text((tx, 16), t, fill=col, font=F_TITLE if i == active_tab else F_UI)
        if i == active_tab:
            d.rectangle([tx, 45, tx + 115, 48], fill=pal["teal"])
        tx += 155

    # Hardware pill
    hw_txt = "LG 5K2K · 165.06Hz HDR · RTX 5080"
    hx0 = W - 490
    d.rectangle([hx0, 11, hx0 + 286, 37], fill=pal["well"], outline=pal["rule"])
    d.ellipse([hx0 + 10, 20, hx0 + 18, 28], fill=pal["teal"])
    d.text((hx0 + 25, 16), hw_txt, fill=pal["ink2"], font=F_MONO_SM)

    # Utility controls
    btns = ["REC", "THEME", "PNG", "FS"]
    bx = W - 188
    for b in btns:
        d.rectangle([bx, 11, bx + 40, 37], fill=pal["surface"], outline=pal["rule"])
        d.text((bx + 6, 17), b, fill=pal["ink2"], font=F_MONO_SM)
        bx += 45

def draw_statusbar(d, W, H, pal):
    y0 = H - 30
    d.rectangle([0, y0, W, H], fill=pal["surface"])
    d.line([0, y0, W, y0], fill=pal["rule"], width=1)
    d.text((18, y0 + 8), "● AUTO SWEEP  |  RTX 5080 · 2025 MHz · 60.3 W · 56°C  |  DUALSENSE EDGE 1000.1 Hz  |  REDUCED MOTION", fill=pal["ink2"], font=F_MONO_SM)
    d.text((W - 420, y0 + 8), "[Space] Sweep  [A] Mode  [←/→] Curtain  [T] Scene  [R] Record", fill=pal["muted"], font=F_MONO_SM)

def render_direction_a(pal, filename):
    W, H = 1920, 1080
    img = Image.new("RGB", (W, H), pal["canvas"])
    d = ImageDraw.Draw(img)
    draw_topbar(d, W, pal, 0)

    # Top Pan Stage (44% height, edge-to-edge precision optical viewport)
    stage_y0, stage_y1 = 49, 515
    draw_pan_stage(d, 0, stage_y0, W, stage_y1, pal, 0.50)
    d.line([0, stage_y1, W, stage_y1], fill=pal["rule"], width=1)

    # Thin control ribbon right below optical stage
    rb0, rb1 = stage_y1 + 1, stage_y1 + 42
    d.rectangle([0, rb0, W, rb1], fill=pal["surface"])
    d.line([0, rb1, W, rb1], fill=pal["rule"], width=1)
    d.text((24, rb0 + 13), "POLLING", fill=pal["muted"], font=F_MONO_SM)
    px = 90
    for lbl, active in (("LIVE", False), ("125", False), ("500", False), ("1000", True), ("2000", False), ("4000", False), ("8000", False)):
        d.rectangle([px, rb0 + 8, px + 56, rb1 - 8], fill=pal["teal_dim"] if active else pal["well"], outline=pal["teal"] if active else pal["rule"])
        d.text((px + (12 if len(lbl)==4 else 16), rb0 + 13), lbl, fill=pal["ink"] if active else pal["ink2"], font=F_MONO_SM)
        px += 62
    d.text((px + 34, rb0 + 13), "VRR CAP", fill=pal["muted"], font=F_MONO_SM)
    cx = px + 98
    for lbl, active in (("165 NATIVE", True), ("160", False), ("144", False), ("120", False), ("90", False), ("60", False)):
        cw = 90 if len(lbl) > 4 else 50
        d.rectangle([cx, rb0 + 8, cx + cw, rb1 - 8], fill=pal["amber_dim"] if active else pal["well"], outline=pal["amber"] if active else pal["rule"])
        d.text((cx + 10, rb0 + 13), lbl, fill=pal["ink"] if active else pal["ink2"], font=F_MONO_SM)
        cx += cw + 6
    d.text((W - 350, rb0 + 13), "SCENE: [VERNIER HORIZON]   SPLIT: 50%", fill=pal["ink2"], font=F_MONO_SM)

    # Bottom Asymmetric Instrument Bench
    by0, by1 = rb1 + 1, H - 31
    # Left 31%: Polar Phase Clock
    div_x = 590
    d.rectangle([0, by0, div_x, by1], fill=pal["canvas"])
    d.line([div_x, by0, div_x, by1], fill=pal["rule"], width=1)
    d.text((24, by0 + 18), "SCANOUT PHASE CLOCK", fill=pal["ink2"], font=F_MONO_SM)
    d.text((div_x - 160, by0 + 18), "VBLANK = 6.058 ms", fill=pal["muted"], font=F_MONO_SM)
    draw_polar_clock(d, div_x // 2, (by0 + by1) // 2 + 12, 168, pal)

    # Right 69%: Open hairline-divided KPIs + Bucket Strip + Velocity Trace (NO card boxes!)
    rx0 = div_x + 28
    rx1 = W - 28
    # KPI strip
    kpis = [
        ("MEASURED POLLING", "1000.1", "Hz", pal["ink"]),
        ("PKTS / FRAME", "6.058", "6·6·7", pal["amber"]),
        ("RAW RIPPLE", "16.51", "%", pal["amber"]),
        ("RESAMPLED RIPPLE", "0.38", "%", pal["teal"]),
    ]
    kw = (rx1 - rx0) // 4
    ky0 = by0 + 18
    for i, (lbl, val, unit, col) in enumerate(kpis):
        kx = rx0 + i * kw
        if i > 0:
            d.line([kx - 14, ky0 + 4, kx - 14, ky0 + 68], fill=pal["rule"], width=1)
        d.text((kx, ky0), lbl, fill=pal["muted"], font=F_MONO_SM)
        d.text((kx, ky0 + 20), val, fill=col, font=F_HERO)
        d.text((kx + 146, ky0 + 38), unit, fill=pal["ink2"], font=F_MONO_SM)
    d.line([rx0, ky0 + 78, rx1, ky0 + 78], fill=pal["rule"], width=1)

    draw_bucket_strip(d, rx0, ky0 + 96, rx1, ky0 + 228, pal)
    draw_velocity_trace(d, rx0, ky0 + 244, rx1, by1 - 22, pal)

    draw_statusbar(d, W, H, pal)
    img.save(os.path.join(OUT_DIR, filename))
    print(f"Saved {filename}")

def render_direction_b(pal, filename):
    """Broadcast Strip Rack: fixed left rail + 3 stacked horizontal instrument strips."""
    W, H = 1920, 1080
    img = Image.new("RGB", (W, H), pal["canvas"])
    d = ImageDraw.Draw(img)
    draw_topbar(d, W, pal, 0)

    rail = 270
    d.rectangle([0, 49, rail, H - 31], fill=pal["surface"])
    d.line([rail, 49, rail, H - 31], fill=pal["rule"], width=1)
    y = 70
    for lbl, val, col in [("POLLING", "1000.1 Hz", pal["ink"]), ("SCANOUT", "165.06 Hz", pal["teal"]), ("PKTS/FRAME", "6.058", pal["amber"]), ("BEAT FREQ", "9.64 Hz", pal["amber"]), ("RAW RIPPLE", "16.51 %", pal["amber"]), ("RESAMPLED", "0.38 %", pal["teal"])]:
        d.text((22, y), lbl, fill=pal["muted"], font=F_MONO_SM)
        d.text((22, y + 16), val, fill=col, font=F_KPI)
        y += 74
        d.line([20, y - 14, rail - 20, y - 14], fill=pal["rule_soft"], width=1)

    rx0 = rail + 16
    draw_pan_stage(d, rx0, 62, W - 16, 400, pal, 0.50)
    draw_bucket_strip(d, rx0, 418, W - 16, 610, pal)
    draw_velocity_trace(d, rx0, 628, W - 16, H - 46, pal)
    draw_statusbar(d, W, H, pal)
    img.save(os.path.join(OUT_DIR, filename))
    print(f"Saved {filename}")

def render_direction_c(pal, filename):
    """Full-Bleed Optical Stage: 76% dramatic pursuit stage + floating readout + right polar drawer."""
    W, H = 1920, 1080
    img = Image.new("RGB", (W, H), pal["canvas"])
    d = ImageDraw.Draw(img)
    draw_topbar(d, W, pal, 0)

    drawer_x = W - 400
    draw_pan_stage(d, 0, 49, drawer_x, H - 140, pal, 0.50)

    # Bottom floating readout bar
    d.rectangle([0, H - 139, drawer_x, H - 31], fill=pal["surface"])
    d.line([0, H - 139, drawer_x, H - 139], fill=pal["rule"], width=1)
    for i, (lbl, val, col) in enumerate([("POLLING", "1000.1 Hz", pal["ink"]), ("PKTS/FRAME", "6.058", pal["amber"]), ("RAW RIPPLE", "16.51%", pal["amber"]), ("RESAMPLED", "0.38%", pal["teal"]), ("BEAT", "9.64 Hz", pal["ink"])]):
        kx = 32 + i * 290
        d.text((kx, H - 118), lbl, fill=pal["muted"], font=F_MONO_SM)
        d.text((kx, H - 96), val, fill=col, font=F_KPI)

    # Right drawer
    d.rectangle([drawer_x, 49, W, H - 31], fill=pal["surface"])
    d.line([drawer_x, 49, drawer_x, H - 31], fill=pal["rule"], width=1)
    draw_polar_clock(d, drawer_x + 200, 275, 138, pal)
    draw_bucket_strip(d, drawer_x + 20, 485, W - 20, 690, pal)
    draw_velocity_trace(d, drawer_x + 20, 710, W - 20, H - 52, pal)
    draw_statusbar(d, W, H, pal)
    img.save(os.path.join(OUT_DIR, filename))
    print(f"Saved {filename}")

if __name__ == "__main__":
    render_direction_a(DARK, "direction_a_horological_bench.png")
    render_direction_a(LIGHT, "direction_a_light.png")
    render_direction_b(DARK, "direction_b_broadcast_rack.png")
    render_direction_c(DARK, "direction_c_fullbleed_stage.png")
