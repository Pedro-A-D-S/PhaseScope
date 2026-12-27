# DESIGN BRIEF — PhaseScope

## 1. Concept & Emotional Tone
**Precision optical metrology meets Swiss horological phase instrumentation.**  
PhaseScope should feel like a Leica/Tektronix/chronograph bench instrument built specifically for a pitch-black 5K2K OLED desk—never a dashboard full of rounded boxes, never a "gamer RGB" utility, and never a generic dark SaaS template. Every pixel earns its luminance.

**Explicitly Avoided Clichés**: No purple-blue gradients, no glowing neon orbs, no fake carbon fiber textures, no glassmorphism cards everywhere, no identical rounded-card grids, no decorative fake waveforms.

---

## 2. Signature 10-Second Moment
Within 10 seconds of launching and moving a mouse (or DualSense stick, or tapping `Space`), three synchronized elements lock into focus:
1. **Top Split-Screen Optical Pan Stage**: High-contrast calibrated vernier columns glide left/right behind a razor-thin draggable **optical curtain**. Left side (**RAW**, Horological Amber `#E5A93B`) uses standard engine integer-frame packet bucketing and visibly micro-stutters; right side (**RESAMPLED**, Optical Teal `#32C5AD`) uses sub-frame QPC timestamp resampling and glides like glass on a 165 Hz OLED.
2. **Scanout Phase Polar Clock**: A `0°–360°` horological VBlank ring shows every real USB input packet arrival as a radial tick orbiting the scanout meridian—exposing phase drift and beat precession in real time.
3. **Packets/Frame Bucket Strip + Velocity Ripple Trace**: Live bar strip shows the exact frame-by-frame count (`6 · 6 · 7 · 6 · 6 · 7`) alongside the raw-amber vs resampled-teal angular velocity waveform.

---

## 3. Typography System
- **Display & UI Labels**: `Segoe UI Variable Display` / `Segoe UI` (clean neutral humanist geometry, semibold for titles, regular for labels, uppercase tracked `+0.08em` for micro-headers).
- **Measured Readouts & Code**: `Cascadia Mono` / `Consolas` with **OpenType `tnum` (tabular lining numerals)** enforced on every live number so digits never jitter horizontally at 165 Hz.
- **Strict 4-Level Type Ramp**:
  1. Hero KPI / Primary Metric: `28 DIP` (`SemiBold` mono tabular)
  2. View & Section Titles: `13–14 DIP` (`SemiBold` UI / tracked uppercase)
  3. Telemetry & Controls: `12 DIP` (tabular mono / clean UI)
  4. Micro-Captions & Scale Ticks: `10.5–11 DIP` (axis labels, units, shortcut hints)

---

## 4. OLED-Aware Color & Luminance Palette

| Token | OLED Dark (Default) | Studio Light | Role |
|---|---|---|---|
| `Canvas` | `#000000` (0 nits) | `#F3F5F8` | Primary OLED backdrop / optical stage well |
| `Surface` | `#090C10` | `#FFFFFF` | Instrument deck & top bar plate |
| `Well` | `#0E1218` | `#E8EDF3` | Recessed scope plots & matrix headers |
| `Rule` | `#202731` | `#CBD3DE` | `1px` crisp structural hairlines (no heavy borders) |
| `InkPrimary` | `#E6EAF0` (~150 nits max) | `#11161D` | Primary metrics & active tab text (≥ 14:1 contrast) |
| `InkSecondary` | `#919CAC` | `#4A5668` | Labels, units, inactive tabs (≥ 6.5:1 contrast) |
| `InkMuted` | `#5B6678` | `#6F7C8F` | Scale ticks, disabled markers, shortcut caps |
| `RawAmber` | `#E5A93B` | `#A66A00` | Raw engine bucketing / phase beat / aliased state |
| `SmoothTeal` | `#32C5AD` | `#0D7A68` | Sub-frame resampled / harmonic lock / sweet spot |
| `AlertRed` | `#E5534B` | `#C4322B` | Dropped packet / severe ripple (>12%) / error |
| `RefSteel` | `#6E84A2` | `#5A6F8C` | Reference meridians, inactive ticks, X-axis grids |

In Windows HDR (`scRGB FP16`) mode, all colors are converted to linear scRGB and scaled conservatively by `clamp(sdrWhiteNits, 80, 160) / 80` to protect eyes and prevent uneven OLED wear.

---

## 5. Layout, Spacing & Responsive Strategy
- **Razor-thin 44 DIP Top Instrument Bar**: Brand mark + `PHASESCOPE` wordmark, 4 flat underline tabs (`1 Phase Bench`, `2 Harmonic Matrix`, `3 Controller`, `4 Compare`), compact hardware readout pill (`LG 5K2K · 165.06Hz HDR`), right utility icons (`Record`, `Theme`, `Export`, `Fullscreen`).
- **Bottom 28 DIP Status & Shortcut Strip**: Source indicator (`IDLE` / `LIVE INPUT` / `AUTO SWEEP`), GPU telemetry (`RTX 5080 · 2025MHz · 60W · 56°C`), `REDUCED MOTION` indicator (when OS flag active), and concise keyboard keycaps.
- **No boxed cards**: Regions are separated by generous negative space and crisp `1px` architectural hairlines.
- **Responsive range**: Cleanly scales from `820×620` compact desktop window to `1440×900` standard to `3200×1280` / `5120×2160` 21:9 ultrawide (on 21:9, the Polar Clock sits tightly calibrated while the optical pan stage and velocity trace enjoy lush panoramic width!).

---

## 6. Motion, Sound & Accessibility
- **Motion**: Locked to real VRR swapchain cadence (native `165.06 Hz` or selected cap). Optical curtain drag is 1:1 immediate and interruptible. Honors `SPI_GETCLIENTAREAANIMATION` (Reduced Motion): decorative transitions snap instantaneously while scientific pan motion remains user-controlled via `Space` or live input.
- **Sound**: Optional, **off-by-default** WASAPI micro-click synthesized at each phase-beat wrap (`>360° → 0°`) for eyes-closed listening. Gracefully silent if no audio endpoint or permission denied.
- **Accessibility**: Full Win32 UI Automation tree (`FragmentRoot`, `Fragment`, `SelectionItem`, `Invoke`, `Toggle`, `RangeValue`), keyboard-only navigation (`1–4`, `Tab`/`Shift+Tab`, `Space`, `A`, `←/→`, `R`, `T`, `C`, `F11`, `Ctrl+L`, `Ctrl+Z`/`Ctrl+Y`, `Ctrl+Shift+S`), visible focus rings (`2px` teal outline), high contrast in both themes.

---

## 7. Visual Direction Exploration & Comparison
*(Three distinct `1920×1080` directions rendered to `design_mockups/` via `tools/render_mockups.py` and visually inspected.)*
- **Direction A — Horological Phase Instrument** (`direction_a_horological_bench.png` & `direction_a_light.png`): **SELECTED.** Top panoramic split optical stage (44%), bottom asymmetric bench (Polar Phase Clock left 31% + open hairline-divided KPIs, Bucket Strip, and Velocity Ripple Trace right 69%). Uncluttered, zero card-box clutter, balanced in both OLED Dark and Studio Light.
- **Direction B — Broadcast Strip Rack** (`direction_b_broadcast_rack.png`): Rejected — loses the signature circular Polar Phase Clock and compresses KPIs into a narrow left column.
- **Direction C — Full-Bleed Optical Stage** (`direction_c_fullbleed_stage.png`): Rejected — 400px right drawer causes chart headers to collide and cramps both the Bucket Stream and Velocity Trace.

**Refinements Applied for Native Build**: Outer-track precession pointer (never overlapping center readout text), measured tight unit spacing on KPIs, non-overlapping source badge & pan degree ticks, and crisp flush VBlank meridian in `phasescope.ico`.
