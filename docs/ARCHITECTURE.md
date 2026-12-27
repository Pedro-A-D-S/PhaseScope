# PhaseScope Architecture

PhaseScope is a single-binary, zero-dependency **native Windows C++20** application built directly on the Windows SDK and DirectX 12.

---

## Directory Layout

```text
PhaseScope/
├── CMakeLists.txt                  # Build, HLSL fxc compile, version & security flags
├── shaders/
│   └── pan_stage.hlsl              # SM 5.0 split-screen optical pan shader (Raw vs Resampled)
├── resources/
│   ├── app.rc                      # Version resource (synced from CMake) & multi-res icon
│   ├── app.manifest                # Per-Monitor V2 DPI + asInvoker manifest
│   └── phasescope.ico              # Multi-resolution Windows icon
├── src/
│   ├── main.cpp                    # DLL hardening, CLI parsing/clamping, wWinMain
│   ├── app.h / app.cpp             # Window lifecycle, message loop, high-res VRR pacer, state
│   ├── core/                       # Pure platform-independent logic (unit-tested)
│   │   ├── timing.h / .cpp         # QPC high-resolution clock & rolling frame stats
│   │   ├── phase_math.h / .cpp     # Harmonic beat math, sweet-spot solver, stick circularity
│   │   └── session_store.h / .cpp  # Bounded JSON config/sessions, UndoStack, safe CSV export
│   ├── hardware/                   # Read-only, standard-user hardware probes
│   │   ├── display_probe.h / .cpp  # QueryDisplayConfig, DXGIOutput6 HDR/WCG, theme/motion flags
│   │   ├── raw_input.h / .cpp      # Foreground-only uncoalesced WM_INPUT mouse deltas
│   │   ├── dualsense_hid.h / .cpp  # Overlapped USB/BT HID reader (VID_054C) + XInput fallback
│   │   ├── nvml_probe.h / .cpp     # Optional System32-only nvml.dll telemetry probe
│   │   └── audio_click.h / .cpp    # Optional off-by-default WASAPI shared-mode beat click
│   ├── render/
│   │   ├── d3d12_engine.h / .cpp   # DX12 swapchain (scRGB FP16 HDR / SDR), D3D11On12, WIC PNG
│   │   └── ui_renderer.h / .cpp    # Direct2D 1.3 + DirectWrite 3 (`tnum`) views & themes
│   └── ui/
│       ├── layout.h / .cpp         # Responsive DPI-aware layout (820x620 to 5K2K ultrawide)
│       ├── controls.h / .cpp       # Interactive hit-testing & control IDs
│       └── uia_provider.h / .cpp   # Native Win32 UI Automation tree + InvokePattern
├── tests/
│   └── test_core.cpp               # Automated unit & security regression tests
├── tools/
│   ├── build.cmd                   # Portable Release build + unit tests (uses vswhere.exe)
│   ├── clean_build.cmd             # Clean rebuild into build_clean/ + dist/PhaseScope.exe
│   ├── security_audit.ps1          # PII, PNG metadata, unsafe API, dumpbin mitigation audit
│   ├── verify_suite.ps1            # End-to-end screenshot, UIA, SendInput, and leak suite
│   └── win_capture.cpp             # DPI-aware PrintWindow capture utility
└── .github/workflows/
    ├── ci.yml                      # Release build, tests, security audit, MSVC /analyze
    ├── codeql.yml                  # CodeQL C++ and Actions scanning
    └── release.yml                 # SemVer auto-tag, build, attest, zip & GitHub Release on main
```

---

## Rendering & Timing Pipeline

1. **Swapchain & HDR**: `d3d12_engine.cpp` initializes a flip-discard swapchain supporting `DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING`. When the active monitor reports Windows HDR enabled, it targets `R16G16B16A16_FLOAT` (`DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709` scRGB) and caps UI paper white by `clamp(sdrWhiteNits, 80, 160) / 80` to stay OLED-safe. Otherwise it uses `R8G8B8A8_UNORM` sRGB.
2. **HLSL Split-Screen Optical Pan Stage**: `shaders/pan_stage.hlsl` renders the left side using integer-bucketed frame deltas (`RAW`) and the right side using sub-frame QPC-interpolated displacement (`RESAMPLED`), divided by an interactive curtain.
3. **2D Vector UI**: `D3D11On12` bridges the D3D12 backbuffer to Direct2D 1.3 and DirectWrite 3 with OpenType tabular numerals (`tnum`) so every measured number stays aligned without horizontal jitter.
4. **High-Precision VRR Pacing**: Active sweet-spot caps use `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION` with a short QPC spin-wait tail (`<= 1.2 ms`) for sub-`100 µs` accuracy without touching global system timer resolution.

---

## Threading Model

- **UI / Render Thread**: Owns Win32 window, `WM_INPUT`, D3D12/D2D rendering, VRR pacing, and `MsgWaitForMultipleObjects` idle wait (0%–1% idle CPU).
- **DualSense HID Thread**: Reads overlapped `GENERIC_READ` USB/BT HID reports independently. When View 3 (`Controller Microscope`) is inactive, an idle burst governor sleeps 250 ms between short sampling bursts while discarding stale buffered packets to keep CPU near zero and measured polling Hz accurate.
- **WASAPI Audio Thread**: Spawned only when the user explicitly toggles `[C]` acoustic click on.

---

## Adding a Feature Safely

- Put pure math, parsing, or data-structure logic in `src/core/` and add tests in `tests/test_core.cpp`.
- Expose interactive UI regions through `src/ui/controls.h` and `src/ui/layout.cpp` so keyboard focus and UI Automation (`uia_provider.cpp`) pick them up automatically.
- Keep all hardware probes read-only and non-blocking; never assume a specific GPU vendor, HDR state, or controller is connected.
