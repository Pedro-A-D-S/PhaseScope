# DECISIONS — PhaseScope Architecture & Product Log

## Decision #1 — Product Selection: `PhaseScope`
- **Choice**: Build **PhaseScope**, an optical raw-input-to-scanout polling beat-frequency, camera-pan micro-judder, and sub-frame resampling bench.
- **Alternatives Considered**: `LumenScope` (dropped — `HDRScopes` exists), `LumaDose` (dropped — `OLED Guard` exists), `TriggerForge` (dropped — `DualSense-Haptic-Designer` exists), `VoltPulse` (dropped — `gpu-psu-stress` / `rtx-auto-curve-optimizer` exist), `VrrLab` (prototyped, runner-up — physical flicker/overshoot invisible to captures), `WhineMap` (prototyped, dropped — mic positioning/DSP suppressed 2–12 kHz band).
- **Why**: Zero equivalent found across 64 targeted searches; strongest 10-second visual hook; live non-admin access to all 5 hardware subsystems on this rig (RTX 5080 NVML, LG 5K2K 165.06 Hz HDR OLED, DXGI scRGB, DualSense Edge 1000 Hz USB HID, uncoalesced `WM_INPUT`).

## Decision #2 — Native Stack: C++20 + DirectX 12 + D3D11On12 + Direct2D 1.3 + DirectWrite 3 + DXGI 1.6
- **Choice**: Single self-contained native Windows binary built with MSVC 14.44+ + CMake + Ninja + Windows 10/11 SDK (zero external packages, zero web wrappers, zero runtime installers).
- **Alternatives Considered**: Rust (not installed), C# WinUI 3 / WPF (no `.NET SDK` installed), Electron (explicitly prohibited).
- **Why**: Lowest possible overhead (near-zero idle CPU/GPU), exact scRGB FP16 HDR & SDR automatic swapchain switching, true `DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING` VRR pacing, embedded build-time compiled HLSL shaders (`fxc.exe`), crisp vector & OpenType `tnum` rendering via Direct2D/DirectWrite, and native Win32 UI Automation provider support.

## Decision #3 — Portable Local Data Storage
- **Choice**: Save user preferences (`phasescope_config.json`), recorded benchmark sessions (`phasescope_sessions.json`), and CSV/PNG exports relative to the executable folder (or `--portable <dir>`), with zero cloud calls, zero registry pollution, and zero API keys required.
- **Why**: Respects enthusiast expectations for clean, portable hardware utilities and handles corrupt/missing JSON gracefully by resetting to safe defaults.

## Decision #4 — OLED-Safe HDR Luminance & Reduced Motion Respect
- **Choice**: In HDR (`scRGB FP16`) mode, scale linear SDR UI white by `clamp(sdrWhiteNits, 80, 160) / 80` so whites stay crisp without searing retinas or accelerating OLED wear. Read `SPI_GETCLIENTAREAANIMATION` at startup and on `WM_SETTINGCHANGE`; when Reduced Motion is active (as it currently is on this machine), disable decorative chrome transitions (instant view switches and flat highlight snaps) and show a quiet `REDUCED MOTION` badge in the status bar while keeping explicit scientific measurement motion controllable via `Space`.
- **Why**: True OLED & Windows accessibility citizenship rather than ignoring system preferences.

## Decision #5 — High-Precision VRR Frame Pacing Timer
- **Choice**: Use `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION` combined with a short QPC spin-wait tail (`<= 1.2 ms`) to pace target VRR caps (`160`, `144`, `120`, `90`, `60 Hz`) instead of coarse `Sleep(1)`.
- **Why**: Prototype 2 showed coarse `Sleep` yields `7.4 ms` pacing error on Windows 11 when default timer resolution is `15.6 ms`. High-res waitable timer + QPC tail hits sub-`100 µs` accuracy without elevated privileges or affecting global system timers unnecessarily.

## Decision #6 — Honest Idle State vs Explicit `AUTO SWEEP` Mode
- **Choice**: Never fabricate fake hardware polling numbers while idle. At first launch, display a clear optical-stage prompt (`Move mouse or DualSense stick — or press Space for Calibration Sweep`). When `Space` activates the deterministic constant-velocity pan, label the source explicitly as `AUTO SWEEP` (separate from `LIVE INPUT`).
- **Why**: Hardware enthusiasts immediately lose trust in tools that simulate telemetry without labeling it.

## Decision #7 — DualSense Edge Recognition (`VID_054C / PID_0DF2`)
- **Choice**: Recognize Sony DualSense (`0x0CE6`), DualSense Edge (`0x0DF2`), and Access/variants (`0x0E5F`) directly over standard-user USB HID with XInput fallback for Xbox/SCUF pads.
- **Why**: Prototype 1 directly opened the connected DualSense Edge at `1000.1 Hz` (`1.000 ms` report interval) with zero admin privileges.

## Decision #8 — Visual Direction Selection: Direction A (Horological Phase Instrument)
- **Choice**: Advance **Direction A (`design_mockups/direction_a_horological_bench.png` & `direction_a_light.png`)** into native DirectX 12 + Direct2D implementation.
- **Comparison After Visual Inspection**:
  - *Direction A (Horological Phase Instrument)*: Strongest 10-second hierarchy, keeps the iconic circular Scanout Phase Polar Clock large and uncramped, pairs a full-width unobstructed optical stage with hairline-divided KPIs (no rounded-card grid bloat), and scales gracefully from compact `820×620` to `5120×2160` 21:9 ultrawide.
  - *Direction B (Broadcast Strip Rack)*: Clean horizontal readability, but loses the circular horological phase signature and crowds the left rail.
  - *Direction C (Full-Bleed Optical Stage)*: Dramatic stage height, but squeezes the right drawer to 400px where chart headers collide and the Bucket Stream / Velocity Trace become cramped.
- **Refinements Carried Forward from Mockup Review**:
  1. Render the Polar Clock sweep indicator on the outer track (never slicing across center `BEAT FREQ` readout text).
  2. Keep the bottom-center source badge clear of the pan-stage degree ticks (`00°..200°`).
  3. Measure KPI numeric width dynamically via DirectWrite so unit suffixes (`Hz`, `%`, `6·6·7`) sit tightly aligned next to values.
  4. Label bucket counts directly inside/below bars cleanly without crowding.
  5. Polish the 12 o'clock VBlank meridian inside `phasescope.ico` so it sits flush with the machined dial ring.
