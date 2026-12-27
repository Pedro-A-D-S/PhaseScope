# PhaseScope

[![CI](https://github.com/Pedro-A-D-S/PhaseScope/actions/workflows/ci.yml/badge.svg)](https://github.com/Pedro-A-D-S/PhaseScope/actions/workflows/ci.yml)
[![CodeQL](https://github.com/Pedro-A-D-S/PhaseScope/actions/workflows/codeql.yml/badge.svg)](https://github.com/Pedro-A-D-S/PhaseScope/actions/workflows/codeql.yml)
[![Latest Release](https://img.shields.io/github/v/release/Pedro-A-D-S/PhaseScope?label=release)](https://github.com/Pedro-A-D-S/PhaseScope/releases/latest)
[![License: MIT](https://img.shields.io/badge/license-MIT-teal.svg)](LICENSE)
[![Platform: Windows x64](https://img.shields.io/badge/platform-Windows%2010%2F11%20x64-blue.svg)](#download-prebuilt-exe)

**PhaseScope** is an open-source, native DirectX 12 optical phase bench that shows—side-by-side at your OLED monitor's true refresh cadence—how your mouse or controller polling rate beats against display scanout to create micro-judder during camera pans, lets you A/B raw engine bucketing versus sub-frame QPC resampling, and finds the exact FPS caps and polling pairings that minimize ripple and beat frequency.

![PhaseScope — Phase Bench (OLED Dark)](screenshots/final/01_phase_bench_dark.png)

---

## Download (Prebuilt `.exe`)

No installer, no runtime packages, no admin rights, and no account required:

1. Open the **[Latest GitHub Release](https://github.com/Pedro-A-D-S/PhaseScope/releases/latest)**.
2. Download `PhaseScope-vX.Y.Z-win64.zip` (and `SHA256SUMS.txt` to verify integrity).
3. Extract and run `PhaseScope.exe`.

Every merge to `main` automatically builds, tests, runs the security audit, attests build provenance, packages `PhaseScope-vX.Y.Z-win64.zip`, and publishes a new versioned GitHub Release.

To verify your download locally:

```powershell
Get-FileHash .\PhaseScope-v1.0.0-win64.zip -Algorithm SHA256
Get-Content .\SHA256SUMS.txt
gh attestation verify .\PhaseScope-v1.0.0-win64.zip --repo Pedro-A-D-S/PhaseScope
```

> **Windows SmartScreen note**: Because PhaseScope is an independent open-source utility without an EV code-signing certificate, Windows may show an "Unknown publisher" notice on first launch. You can verify the SHA-256 checksum and GitHub build provenance above, or build straight from source below.

---

## Security & Privacy Disclosure

PhaseScope is built as a **zero-trust, offline-first, standard-user utility**:

- **Zero network access & zero telemetry**: No HTTP/HTTPS calls, no analytics, no accounts, no auto-updater. Verified on every CI run via `dumpbin /imports` (zero networking DLLs imported).
- **Zero elevation & zero game injection**: Runs as `asInvoker` standard user — no kernel drivers, no registry writes, no `OpenProcess` / `SetWindowsHookEx` / game hooks.
- **Foreground-only input & read-only hardware access**: `WM_INPUT` collects relative mouse motion deltas *only* while PhaseScope is focused (no `RIDEV_INPUTSINK`, no keyboards); DualSense HID (`VID_054C`) opens strictly `GENERIC_READ`; `nvml.dll` loads strictly from `System32`.
- **Hardened native binary**: Compiled with `/W4 /WX /permissive- /GS /sdl /guard:cf` and `/analyze`, linked with `/DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /CETCOMPAT /GUARD:CF`, and verified via `dumpbin /headers /loadconfig` on every build.
- **Input safety**: CLI arguments clamped, JSON reads capped at 16 MB, CSV exports neutralized against formula injection, overlapped HID cancels synchronized with `CancelIoEx`, and PNG assets verified metadata-free.

Full disclosure, exact Windows API inventory, and private vulnerability reporting instructions live in **[SECURITY.md](SECURITY.md)**. Audit findings and verification evidence live in **[docs/SECURITY_AUDIT.md](docs/SECURITY_AUDIT.md)**.

---

## Open Source & Contributing

PhaseScope is licensed under the **[MIT License](LICENSE)** — everyone is welcome to use, inspect, fork, modify, and contribute.

- Read **[CONTRIBUTING.md](CONTRIBUTING.md)** for prerequisites, local test/audit commands, and our Conventional Commits auto-release workflow.
- Explore **[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)** for the module layout, HDR/SDR pipeline, and threading model.
- Report bugs or suggest features via **[GitHub Issues](https://github.com/Pedro-A-D-S/PhaseScope/issues)** (for security issues, please use a **[Private Security Advisory](https://github.com/Pedro-A-D-S/PhaseScope/security/advisories/new)**).
- Follow our **[Code of Conduct](CODE_OF_CONDUCT.md)**.

---

## Key Capabilities (All Real Hardware Data — Zero Bloat, Zero Account, Zero Admin)

- **View 1 — Phase Bench (`1`)**: Panoramic **HLSL Split-Screen Optical Pan Stage** (`RAW · INTEGER BUCKET` amber vs `RESAMPLED · SUB-FRAME QPC` teal) with draggable optical curtain, **3 switchable scenes** (`Vernier Horizon`, `Deep Space`, `FPS Sightline`), **Scanout Phase Polar Clock** (`0°–360°` VBlank ring), **Packets/Frame Bucket Stream**, and **Angular Velocity Ripple Trace** — all driven by real `QueryDisplayConfig`, `DXGIOutput6`, `GetFrameStatistics`, uncoalesced `WM_INPUT`, and `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION` VRR pacing.
- **View 2 — Harmonic Matrix (`2`)**: Interactive `7×7` (`125–8000 Hz × Native–60 Hz`) resonance heatmap showing exact velocity ripple % and beat frequency for your display, highlighting semantic lock/smooth/judder/severe bands, listing your **Top 3 Sweet-Spot Caps**, and letting you **click any cell or sweet spot** to physically pace your VRR swapchain live.
- **View 3 — Controller Microscope (`3`)**: Direct standard-user USB HID reader for **Sony DualSense / DualSense Edge** (`VID_054C / PID_0DF2 / 0CE6 / 0E5F`) with XInput fallback: live stick circularity polar plots (`50%` & `10%` deadzone rings, `ΔX/ΔY` center drift %, `36`-sector rim error), L2/R2 trigger bars, Y-axis-calibrated HID interval stream with mean reference hairline, battery/charge status, and **Best Sync Cap** recommendation.
- **View 4 — Session Compare (`4`)**: Record 5-second panning runs (`R`) saved locally in `phasescope_sessions.json`, compare Slot A vs Slot B side-by-side with delta badges and independently normalized `24`-bin VBlank phase-angle density histograms, and export **CSV** (`phasescope_export.csv`) and tone-mapped **PNG** (`Ctrl+Shift+S`).

### Gallery

![PhaseScope — Studio Light](screenshots/final/02_phase_bench_light.png)
![PhaseScope — Harmonic Matrix](screenshots/final/03_harmonic_matrix_dark.png)
![PhaseScope — Controller Microscope](screenshots/final/04_controller_microscope.png)
![PhaseScope — Session Compare](screenshots/final/05_session_compare_dark.png)
![PhaseScope — Live Frame Recording & Lock](screenshots/final/07_rec_in_progress.png)

---

## Keyboard Shortcuts

| Key | Action |
|---|---|
| `1` – `4` | Switch view (`Phase Bench`, `Harmonic Matrix`, `Controller`, `Compare`) |
| `Space` | Toggle deterministic Calibration Sweep (`AUTO SWEEP`) |
| `A` | Cycle `Split A/B` → `Full Raw` → `Full Resampled` |
| `←` / `→` | Nudge optical curtain left / right |
| `T` | Cycle scene (`Vernier Horizon` → `Deep Space` → `FPS Sightline`) |
| `R` | Record 5-second phase benchmark run |
| `C` | Toggle optional WASAPI acoustic beat-wrap micro-click (off by default) |
| `F11` / `Esc` | Toggle / exit fullscreen |
| `Ctrl+L` | Toggle OLED Dark / Studio Light theme (syncs Windows 11 DWM titlebar) |
| `Ctrl+Z` / `Ctrl+Y` | Undo / Redo setting changes |
| `Ctrl+Shift+S` | Save HDR-tone-mapped PNG snapshot (`phasescope_snapshot.png`) |
| `Tab` / `Enter` | Keyboard navigation & invoke across all controls |

---

## Building from Scratch (Zero External Dependencies)

**Requirements**: Windows 10/11 (x64), Visual Studio 2022 or Build Tools (C++ x64 workload, CMake `3.20+`, Ninja), Windows 10/11 SDK (`fxc.exe`).

```cmd
tools\build.cmd
build\PhaseScope.exe
```

Or run the clean build + security audit manually from an x64 Native Tools prompt:

```cmd
cmake -B build_clean -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build_clean
build_clean\PhaseScopeTests.exe
powershell -NoProfile -ExecutionPolicy Bypass -File tools\security_audit.ps1 -ExePath build_clean\PhaseScope.exe
```

- Compiles cleanly with **`/W4 /WX /permissive- /GS /sdl /guard:cf`** (0 warnings, 0 errors).
- Embeds compiled SM 5.0 HLSL shaders (`pan_stage.hlsl`), version metadata, and multi-resolution icon (`resources/phasescope.ico`) into a single self-contained native executable (`PhaseScope.exe`).
- Optional CLI flags: `--view <0-3>`, `--scene <0-2>`, `--theme <dark|light>`, `--poll <hz>`, `--sweep`, `--portable <dir>`, `--capture <png>`, `--self-test`.

---

## Honest Assessment: Strengths & Weaknesses

### Strengths
- **Genuine hardware integration**: Live non-admin access to D3D12 + scRGB FP16 HDR (`ALLOW_TEARING`), `D3D11On12` + Direct2D 1.3 + DirectWrite 3 (OpenType `tnum`), `QueryDisplayConfig`, `DXGIOutput6`, `GetFrameStatistics`, foreground-only uncoalesced `WM_INPUT`, Sony DualSense Edge 1000 Hz USB HID, and System32-only `nvml.dll`.
- **Ultra-low overhead**: `0.0%`–`0.95%` idle CPU via `MsgWaitForMultipleObjects` + DualSense idle burst governor; active pacing hits **`σ 0.03 ms`** (`30 µs` stddev) frame-pacing stability on `142.86 Hz` sweet-spot lock.
- **OLED & accessibility citizenship**: True `#000000` OLED dark backdrop, SDR-white-capped scRGB luminance (never sears retinas in HDR), crisp Studio Light mode, seamless Windows 11 DWM caption matching, `SPI_GETCLIENTAREAANIMATION` Reduced Motion support, and 26 named Win32 UI Automation controls with `InvokePattern`.
- **Verified craft**: Automated unit & security regression tests, 5 full screenshot-inspected polish rounds logged in [ISSUES.md](ISSUES.md), 0 crashes in Windows Event Log.

### Weaknesses / Limitations
- **Simulated vs live-device pan**: While `LIVE INPUT` measures real mouse packets directly, forcing arbitrary simulated polling rates (`2000/4000/8000 Hz`) resamples/quantizes the stream analytically rather than changing physical USB firmware descriptors.
- **Manual FPS cap application**: Clicking a sweet spot paces PhaseScope's own VRR swapchain live; applying that cap to third-party games still requires RTSS, Special K, or GPU driver settings.
- **Physical-only checks**: See [NEEDS_HUMAN.md](NEEDS_HUMAN.md) below for subjective OLED visual perception, full 360° physical DualSense stick rotation, live multi-monitor SDR/HDR drag, USB hot-plug, sleep/wake, and audio-click comfort.

---

## Project Documents
- [SECURITY.md](SECURITY.md) — Security policy, vulnerability reporting, API inventory & artifact verification
- [docs/SECURITY_AUDIT.md](docs/SECURITY_AUDIT.md) — Security audit report, threat model & remediations
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — Module layout, rendering pipeline & threading model
- [CONTRIBUTING.md](CONTRIBUTING.md) — Contribution guidelines & automated release process
- [CHANGELOG.md](CHANGELOG.md) — Version history
- [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md) — Community standards
- [DESIGN_BRIEF.md](DESIGN_BRIEF.md) — Visual direction, typography, OLED palette, and mockup comparison
- [UNIQUENESS.md](UNIQUENESS.md) — 39 raw ideas, 64 searches, existing-product audit, and 3 prototype benchmarks
- [DECISIONS.md](DECISIONS.md) — Product, stack, HDR, and accessibility decisions
- [ISSUES.md](ISSUES.md) — 5 full rounds of Design Director + Hardware Enthusiast critiques and verified fixes
- [PROGRESS.md](PROGRESS.md) — Milestone build log
- [NEEDS_HUMAN.md](NEEDS_HUMAN.md) — Physical-world items to spot-check manually

## Items Requiring Physical Human Verification (`NEEDS_HUMAN.md`)
1. Naked-eye OLED pursuit perception at 165.06 Hz on the split optical stage.
2. Physical 360° DualSense Edge stick rotation to populate all `36/36` circularity sectors.
3. Physical multi-monitor drag to an SDR panel and live Windows HDR toggle (`Win+Alt+B`).
4. USB cable hot-plug/replug and OS sleep/wake resume cycle.
5. Audible comfort check of the optional `[C]` WASAPI beat-wrap micro-click.
