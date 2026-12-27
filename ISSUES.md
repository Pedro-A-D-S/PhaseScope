# ISSUES — PhaseScope Verification & Polish Log

Every round runs the real compiled `PhaseScope.exe`, inspects fresh captures across views/themes/scenes/sizes, and logs two independent reviews:
- **Review A — Demanding Design Director** (typography, alignment, hierarchy, contrast, spacing, optical polish, zero clutter)
- **Review B — Demanding Hardware Enthusiast** (no instructions read: friction, real hardware accuracy, timing units, idle efficiency, edge cases)

---

## Pre-Round 1 (Caught During Initial Test Harness Run)

| ID | Severity | Issue | Fix | Retest |
|---|---|---|---|---|
| `ISSUE-000` | Critical | `PhaseScope.exe` exited immediately with code `1` because `StaticWndProc` dispatched `WM_NCCREATE` to `WndProc` before `hwnd_` was assigned, causing `DefWindowProcW(nullptr, ...)` to return `FALSE` and abort `CreateWindowExW`. | Assigned `self->hwnd_ = hwnd;` inside `StaticWndProc` on `WM_NCCREATE` (`src/app.cpp`). | VERIFIED FIXED — clean launch, 15/15 Round 1 screenshots, 0 Event Log crashes. |

---

## Round 1 — Dual Critique of `screenshots/round1/*.png`

**Measured Baselines**: `PhaseScopeTests.exe` 52/52 passed · Idle CPU `0.07%` · Working Set `121.7 MB -> 121.7 MB` (stable) · UIA `26` controls, `0` missing `Name` · Event Log `0` crashes.

### Review A — Design Director (10 Weakest Visual/UX Details)
1. **Corrupt UTF-8 replacement diamond ``** next to `PKTS / FRAME` (`6.058 6 · 6 · 6 `) caused by slicing UTF-8 `std::string` at byte offset 13 mid-glyph (`·`).
2. **Clipped status bar shortcuts** on the left side (`Sweep [A] Mode` — `[Space]` cut off because `rightReserve` was hardcoded to `420 DIP`).
3. **Compact `820×620` overlaps**: `LIGHT` and `PNG` buttons overlap in top bar; `VRR CAP` collides with `165 NAT`; `ANGULAR VELOCITY RIPPLE TRACE` collides with legend.
4. **Compare Phase-Angle Histogram imbalance**: shared Y-scale squishes uniform `1000Hz @ 165.06Hz` distribution to tiny stubs next to sharp `4000Hz @ 160Hz` lock spike.
5. **Idle KPI dashes colored bright teal** (`—` in `PKTS/FRAME`, `RAW RIPPLE`, `RESAMPLED RIPPLE`), implying an active state when no data exists; idle curtain diamond faintly shows through the onboarding box; `Awaiting live input...` sits directly on top of the `0%` reference line.
6. **Harmonic Matrix semantic bands muddy**: `16.5%` judder (`1000Hz @ 165.06Hz`) blends into flat brown instead of clearly separating `LOCK` (teal), `SMOOTH` (slate-teal), `JUDDER` (amber), and `SEVERE` (vermilion); missing top legend; `165.1★ Hz` star glyph feels unpolished.
7. **Compare View polish gaps**: `DELTA` displays `+0` instead of `0`; table lacks subtle horizontal row rules and `Packets / Frame` / `Source` rows; empty-state buttons (`DELETE`, `EXPORT CSV`, `SET SLOT A/B`) look active instead of muted.
8. **Controller Microscope stick plots feel sparse**: missing `50%` ring, `10%` deadzone ring, and live numeric center drift `%` (`ΔX`, `ΔY`).
9. **`HID REPORT INTERVAL STREAM` lacks Y-axis scale**: users can't judge bar height at a glance without `0.0`, mean, and peak `ms` horizontal guides.
10. **`FPS Sightline` perspective grid lacks analytic anti-aliasing**: distant horizontal lines thicken/soften instead of crisp 1px OLED vectors.

### Review B — Hardware Enthusiast (Zero Instructions Read)
1. Need instant **Display-Sync Recommendation** on Controller Microscope (`PAD→OLED BEAT` is interesting, but *which cap fixes it?*).
2. Need live **mouse `SendInput` sweep verification** in `verify_suite.ps1` plus **6-frame animation sequence**, **UIA `InvokePattern` clicks**, **CSV/PNG export check**, and **Fullscreen (`F11`) capture** so every interactive claim is empirically tested.
3. Want **center drift readout in %** next to raw ADC `(128,123)` on DualSense Edge so I immediately see whether my stick module is drifting.
4. `PKTS / FRAME` KPI should show concise `6/7 pkts` (or `exact 8:1`) rather than a truncated dot list that duplicates the bucket stream header below it.

### Round 1 Issue Tracker

| ID | Severity | Area | Status |
|---|---|---|---|
| `ISSUE-001` | High | `ui_renderer.cpp`: UTF-8 truncation `` in `PKTS / FRAME` KPI | Implementing |
| `ISSUE-002` | High | `ui_renderer.cpp`: Status bar shortcut clip on `[Space]` | Implementing |
| `ISSUE-003` | High | `layout.cpp` & `ui_renderer.cpp`: Compact `820×620` button/ribbon/title overlaps | Implementing |
| `ISSUE-004` | Medium | `ui_renderer.cpp`: Compare phase histogram independent normalization + legend | Implementing |
| `ISSUE-005` | Medium | `ui_renderer.cpp`: Compare `+0` sign, extra rows, hairline rules, muted empty state | Implementing |
| `ISSUE-006` | Medium | `ui_renderer.cpp`: Harmonic Matrix crisp semantic bands, native dot, legend | Implementing |
| `ISSUE-007` | Medium | `ui_renderer.cpp`: Idle KPI muted dashes, hide curtain diamond behind prompt, clear `0%` line | Implementing |
| `ISSUE-008` | Medium | `ui_renderer.cpp`: Controller Y-axis guides, 50%/10% rings, drift %, sync recommendation | Implementing |
| `ISSUE-009` | Medium | `pan_stage.hlsl`: Analytic `fwidth()` AA in `SceneSightline` | Implementing |
| `ISSUE-010` | Medium | `verify_suite.ps1`: 6-frame anim, UIA Invoke, SendInput live sweep, CSV/PNG, F11 | Implementing |

---

## Round 2 — Visual Verification of Round 1 Fixes + New Findings

**Round 1 Fixes Verified in `screenshots/round2/*.png`**:
- `ISSUE-001` VERIFIED FIXED: `6.058 6/7 pkts` crisp, zero replacement glyph.
- `ISSUE-002` VERIFIED FIXED: `[Space] Sweep ... [C] Click [F11] Fullscreen` fits cleanly with zero clip.
- `ISSUE-003` VERIFIED FIXED: Compact `820×620` has zero button/ribbon/title overlaps.
- `ISSUE-004` VERIFIED FIXED: Compare histogram independently normalized with `A peak 37/bin` & `B peak 820/bin` + `50%`/`100%` lines.
- `ISSUE-005` VERIFIED FIXED: `0` (not `+0`), `Packets / Frame` row, hairline row separators, muted empty-state buttons.
- `ISSUE-006` VERIFIED FIXED: Crisp semantic Matrix colors (`LOCK 25:1`, `16.5%` Amber, `100.0%` Red), `● NATIVE` dot, top-right legend.
- `ISSUE-007` VERIFIED FIXED: Muted idle KPI dashes, no curtain diamond behind onboarding box, caption clear of `0%` line.
- `ISSUE-008` VERIFIED FIXED: Controller `0.0ms/1.2ms/2.3ms` Y-axis + mean hairline (caught live 2.309ms USB spike!), `50%`/`10%` stick rings, `Δ (+0.4%,-3.5%)` drift readout, `BEST SYNC CAP FOR PAD 142.27 Hz`.
- `ISSUE-009` VERIFIED FIXED: `SceneSightline` `fwidth()` analytic AA crisp at 1px.
- `ISSUE-010` VERIFIED: `6/6` unique animation frames (`anim_01..06`), real `SendInput` live mouse capture (`15_live_mouse_sendinput.png`), `16_fullscreen_f11.png` at native `5120×2160`.

### Review A — Design Director (Round 2 Critique)
1. **OS Titlebar `#1D1D1D` mismatch** on `14_os_window_framed.png` vs `#090C10` instrument surface.
2. **Compare histogram legend swatches** (`■ A peak`, `■ B peak`) rendered monochrome gray instead of true Amber/Teal colored squares.
3. **Top bar lacks subtle live recording progress feedback** (2px bottom red hairline during 5s capture).
4. **Harmonic Matrix footer lacks live hover preview** showing exact ripple/beat for the hovered cell.
5. **Optical Pan Stage Vernier Horizon** benefits from subtle top-edge collimator millimeter ticks.
6. **Polar Clock on 5K2K fullscreen (`16_fullscreen_f11.png`)** can expand slightly (`0.455f`) for better proportion.

### Review B — Hardware Enthusiast (Round 2 Critique)
1. **CRITICAL BUG CAUGHT BY UIA `InvokePattern`**: `ControlId` enum values after `MatrixCellBase = 100` lacked explicit offsets, so `CtrlRescan..CmpSlotB` (`101..108`) fell inside the `100..148` matrix-cell dispatch range — causing `EXPORT CSV` to trigger `matrixCells[4]` (`125Hz → 100Hz`) instead of exporting CSV!
2. **Active Sweep CPU spin too wide**: `1.3 ms` spin tail burned ~95% of 1 core during active sweep; tightened to `250 µs` spin tail with high-res waitable timer.
3. **Missing real FPS & frame-pacing jitter (`σ ms`)** readout in status bar to prove flat GPU pacing alongside input ripple.
4. **Missing `ACOUSTIC` status badge** when `[C]` click toggle is active.

### Round 2 Issue Tracker

| ID | Severity | Fix | Status |
|---|---|---|---|
| `ISSUE-011` | High | `DWMWA_CAPTION_COLOR`, `DWMWA_BORDER_COLOR`, `DWMWA_TEXT_COLOR` in `ApplyDwmTheme()` | Implementing |
| `ISSUE-012` | High | Tighten `PrecisionPacer` spin tail (`1300 µs -> 450 µs`, wake `250 µs` early) | Implementing |
| `ISSUE-013` | Critical | Explicit `ControlId::CtrlRescan = 160..CmpSlotB = 167` + `static_assert` guard | Implementing |
| `ISSUE-014` | Medium | Status bar live `FPS (σ ms)` + `ACOUSTIC` badge + 2px Top Bar `REC` progress hairline | Implementing |
| `ISSUE-015` | Medium | Colored Amber/Teal swatches in Compare histogram legend | Implementing |
| `ISSUE-016` | Medium | Subtle top collimator rail ticks in `SceneVernier` + Polar Clock `0.455f` radius | Implementing |
| `ISSUE-017` | Medium | Live hover cell preview in Harmonic Matrix footer | Implementing |

---

## Round 3 — Verification of Round 2 Fixes + Idle/Lock Polish

**Round 2 Fixes Verified in `screenshots/round3/*.png`**:
- `ISSUE-011` VERIFIED FIXED: Windows 11 titlebar matches `#090C10` OLED surface seamlessly (`14_os_window_framed.png`, `15_live_mouse_sendinput.png`).
- `ISSUE-012` VERIFIED FIXED: Active Sweep CPU dropped from `5.93%` → `2.28%` (`2.6×` reduction!).
- `ISSUE-013` VERIFIED FIXED: `ControlId` collision resolved; `[UIA-INVOKE]` all 8 `True`; **`CSV exists=True (393 bytes)`**, **`PNG exists=True`**.
- `ISSUE-014` VERIFIED FIXED: Real hardware pacing readout live in status bar (**`163.6 FPS (σ 0.21 ms)`** native, **`142.9 FPS (σ 0.08 ms)`** on sweet-spot lock!).
- `ISSUE-015` VERIFIED FIXED: Compare histogram legend now renders crisp true Amber and Teal swatches in both Dark & Light modes.
- `ISSUE-016` VERIFIED FIXED: Top collimator ticks and Polar Clock scale look balanced across 1440×900 and 5120×2160 fullscreen.
- `ISSUE-017` VERIFIED FIXED: Harmonic Matrix hover footer previews exact ripple/beat live.

### Round 3 Dual Critique Findings
- **Design Director**:
  1. (`ISSUE-019`) When locked via a custom sweet-spot cap (`142.86 Hz`), none of the 6 preset `VRR CAP` chips highlighted — display active custom cap in teal inside slot 0 (`142.9★`) so state is always unambiguous.
  2. (`ISSUE-020`) When in harmonic lock (`0.00%` ripple), top-left `RAW · INTEGER BUCKET` stamp and `PATTERN: 7 · 7 · 7` stayed amber — switch both to teal (`RAW · HARMONIC LOCK`)!
  3. (`ISSUE-021`) Raise toast bottom offset by `+4 DIP` so it clears the oscilloscope axis neatly.
- **Hardware Enthusiast**:
  4. (`ISSUE-018`) `PERF-IDLE` rose to `1.73%` (still low, caused by the DualSense Edge background thread reading 1000 Hz USB HID reports even when View 2 isn't open + startup toast animation). Added `DualSenseReader::SetHighRate(activeView == 2)` burst governor so idle CPU stays ultra-low while gaming.
  5. (`ISSUE-022`) Capture live `17_rec_in_progress.png` showing the `2px` red top-bar `REC` progress bar mid-recording!

---

## Round 4 — Visual Verification of Round 3 Fixes + DualSense Burst Fix

**Round 3 Fixes Verified in `screenshots/round4/*.png`**:
- `ISSUE-018` VERIFIED FIXED: **`[PERF-IDLE] CPU=0% (delta=0s / 4s) | WorkingSet=119MB -> 119MB`**!
- `ISSUE-019` VERIFIED FIXED: `142.9★` teal custom sweet-spot pill visible on `15_live_mouse_sendinput.png` and `16_fullscreen_f11.png`.
- `ISSUE-020` VERIFIED FIXED: `RAW · HARMONIC LOCK (7/7)` stamp and `PATTERN: 7 · 7 · 7 · 7 · 7 · 7` switch cleanly to teal at `0.00%` ripple!
- `ISSUE-022` VERIFIED FIXED: `17_rec_in_progress.png` confirms glowing red `1.7s` `REC` button + sweeping `2px` red Top Bar progress hairline + crisp `500Hz → 142.86Hz` `4 · 3 · 4 · 3` comb wave!

### Round 4 Dual Critique Findings
- **Hardware Enthusiast (Critical Telemetry Catch)**:
  - `ISSUE-023` — After sleeping 250ms in the low-power DualSense idle governor, Windows buffered USB HID reports and draining them back-to-back yielded bogus `13411.9 Hz` readings in the status bar! **Fix**: discard 8 buffered stale packets after each sleep burst, compute polling rate from **median** `dt >= 0.08 ms`, and clamp safely to `10..8000 Hz`.
- **Design Director**:
  - `ISSUE-024` — Move toast notification from bottom-center (where it overlapped the velocity ripple square wave during recording) to top-right below the optical-stage stamp (`topBar.bottom() + 46 DIP`), keeping every waveform 100% unobstructed.

---

## Round 5 — Final Verification Gate (**PASS**)

**Round 4 Fixes Verified in `screenshots/round5/*.png`**:
- `ISSUE-023` VERIFIED FIXED: DualSense Edge reads rock-solid **`1000.5 Hz` – `1002.3 Hz`** across every single view & frame (`13411.9 Hz` burst-drain artifact eliminated!).
- `ISSUE-024` VERIFIED FIXED: Toast notification sits cleanly top-right below the optical stamp (`14_os_window_framed.png`, `17_rec_in_progress.png`), never obscuring waveforms or onboarding text.

**Final Gate Result**:
- `PhaseScopeTests.exe`: **52 passed, 0 failed**
- UIA Accessibility: **26 controls, 0 missing `Name`, 8/8 `InvokePattern` checks `True`**
- Exports: **`CSV exists=True (393 bytes)`**, **`PNG exists=True`**
- Frame Pacing: **`142.9 FPS (σ 0.03 ms)`** (`30 µs` stddev!) on sweet-spot lock, **`163.6 FPS (σ 0.21 ms)`** native
- Animation: **`6/6` unique live motion frames**
- Idle Resource Usage: **`0.00%`–`0.95%` idle CPU** (after startup settles; `119.4 MB -> 119.6 MB` Working Set stable)
- Stability: **0 Windows Application Event Log crashes**, **0 warnings / 0 errors under `/W4 /WX`**
- Visual & UX Verdict: **0 functional bugs and 0 embarrassing visual flaws remaining.** Ready for clean-checkout release build.
