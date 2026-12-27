"""Generate custom multi-resolution PhaseScope icon (.ico) + preview sheet using 4x supersampling."""
import math
import os
from PIL import Image, ImageDraw

os.makedirs("resources", exist_ok=True)
os.makedirs("design_mockups", exist_ok=True)

def render_icon(size):
    S = 1024  # 4x supersample master
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    cx, cy = S // 2, S // 2

    # Outer bezel circle (subtle obsidian disc with machined steel rim)
    r_outer = 472
    d.ellipse([cx-r_outer, cy-r_outer, cx+r_outer, cy+r_outer], fill=(10, 13, 18, 255))
    d.ellipse([cx-r_outer, cy-r_outer, cx+r_outer, cy+r_outer], outline=(68, 82, 102, 255), width=28)

    # Inner recessed dial ring
    r_inner = 398
    d.ellipse([cx-r_inner, cy-r_inner, cx+r_inner, cy+r_inner], fill=(4, 6, 9, 255), outline=(30, 38, 48, 255), width=12)

    # Bold optical teal scanout arc (260 degrees, crisp even at 16x16!)
    r_arc = 300
    arc_w = 68 if size <= 24 else 58
    d.arc([cx-r_arc, cy-r_arc, cx+r_arc, cy+r_arc], start=105, end=355, fill=(50, 197, 173, 255), width=arc_w)

    # Horological amber phase-beat ticks in the upper-right / bottom-right gap
    for deg, length, w in ((20, 128, 42), (52, 98, 36), (82, 74, 30)):
        a = math.radians(deg)
        r0 = r_arc - length * 0.45
        r1 = r_arc + length * 0.55
        d.line([cx + math.cos(a)*r0, cy + math.sin(a)*r0, cx + math.cos(a)*r1, cy + math.sin(a)*r1],
               fill=(229, 169, 59, 255), width=w)

    # VBlank meridian razor tick at 12 o'clock (machined flush inside dial ring)
    d.rounded_rectangle([cx - 20, cy - 384, cx + 20, cy - 200], radius=10, fill=(235, 240, 246, 255))

    # Central pivot crosshair dot
    r_dot = 74 if size <= 24 else 62
    d.ellipse([cx-r_dot, cy-r_dot, cx+r_dot, cy+r_dot], fill=(229, 169, 59, 255))
    d.ellipse([cx-24, cy-24, cx+24, cy+24], fill=(10, 13, 18, 255))

    return img.resize((size, size), Image.Resampling.LANCZOS)

sizes = [16, 24, 32, 48, 64, 128, 256]
frames = [render_icon(s) for s in sizes]
ico_path = os.path.join("resources", "phasescope.ico")
frames[-1].save(ico_path, format="ICO", sizes=[(s, s) for s in sizes], append_images=frames[:-1])
print(f"Saved {ico_path} ({os.path.getsize(ico_path)} bytes)")

# Render icon preview sheet on both Dark & Light Windows taskbar simulations
sheet = Image.new("RGBA", (920, 420), (14, 17, 22, 255))
sd = ImageDraw.Draw(sheet)
sd.rectangle([0, 0, 460, 420], fill=(16, 19, 24, 255))
sd.rectangle([460, 0, 920, 420], fill=(240, 243, 247, 255))

for ox in (40, 500):
    ic256 = render_icon(192)
    sheet.alpha_composite(ic256, (ox, 40))
    x = ox + 216
    y = 70
    for sz in (64, 48, 32, 24, 16):
        ic = render_icon(sz)
        sheet.alpha_composite(ic, (x, y))
        y += sz + 18

# Simulated taskbar strips
sd.rectangle([20, 320, 440, 384], fill=(24, 27, 34, 255), outline=(45, 52, 64, 255))
sd.rectangle([480, 320, 900, 384], fill=(224, 229, 236, 255), outline=(196, 204, 214, 255))
for base_x in (140, 600):
    sheet.alpha_composite(render_icon(32), (base_x, 336))
    sheet.alpha_composite(render_icon(24), (base_x + 56, 340))
    sheet.alpha_composite(render_icon(16), (base_x + 104, 344))

sheet.convert("RGB").save(os.path.join("design_mockups", "icon_preview.png"))
print("Saved design_mockups/icon_preview.png")
