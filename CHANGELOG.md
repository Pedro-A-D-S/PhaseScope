# Changelog

All notable changes to **PhaseScope** will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [1.0.0] — 2026-12-27

### Added
- **Phase Bench (`1`)**: Native DirectX 12 + HLSL panoramic split-screen optical pan stage comparing `RAW · INTEGER BUCKET` vs `RESAMPLED · SUB-FRAME QPC`, with draggable curtain, 3 scenes (`Vernier Horizon`, `Deep Space`, `FPS Sightline`), Scanout Phase Polar Clock, Packets/Frame Bucket Stream, and Angular Velocity Ripple Trace.
- **Harmonic Matrix (`2`)**: Interactive `7×7` (`125–8000 Hz × Native–60 Hz`) resonance heatmap with Top 3 Sweet-Spot Caps that pace the live VRR swapchain using `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION`.
- **Controller Microscope (`3`)**: Standard-user USB HID reader for Sony DualSense / DualSense Edge / Access (`VID_054C`) with XInput fallback, stick circularity polar plots (`36`-sector rim error, deadzone rings, center drift %), trigger bars, HID interval stream, and Best Sync Cap recommendation.
- **Session Compare (`4`)**: Local 5-second benchmark recording (`phasescope_sessions.json`), side-by-side Slot A vs B comparison with 24-bin VBlank phase density histograms, CSV export (`phasescope_export.csv`), and tone-mapped HDR/SDR PNG snapshot export (`Ctrl+Shift+S`).
- **HDR & Accessibility**: Automatic scRGB FP16 HDR / SDR swapchain switching with OLED-safe luminance capping, Studio Light & OLED Dark themes synced to Windows 11 DWM titlebars, Reduced Motion (`SPI_GETCLIENTAREAANIMATION`) support, and 26 named UI Automation controls.
- **Security & Open-Source Infrastructure**:
  - Full MIT license, `SECURITY.md` disclosure policy, `docs/SECURITY_AUDIT.md`, `CONTRIBUTING.md`, `CODE_OF_CONDUCT.md`, and `docs/ARCHITECTURE.md`.
  - Compiler & linker hardening: `/W4 /WX /permissive- /GS /sdl /guard:cf`, `/DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /CETCOMPAT /GUARD:CF`.
  - Runtime hardening: `SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32)`, `LoadLibraryExW(..., LOAD_LIBRARY_SEARCH_SYSTEM32)` for `nvml.dll`, foreground-only `WM_INPUT` (no `RIDEV_INPUTSINK`), overlapped HID `CancelIoEx` synchronization, CLI bounds clamping, 16 MB JSON cap, and OWASP CSV formula-injection neutralization.
  - Automated CI, CodeQL (`cpp` & `actions`), Dependabot, and SemVer auto-release GitHub Actions pipeline packaging `PhaseScope-vX.Y.Z-win64.zip` + `SHA256SUMS.txt` + build provenance attestations on merge to `main`.
