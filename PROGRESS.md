# PROGRESS — PhaseScope Native Windows App

Last updated: 2026-12-27 (Hardened for public open-source release v1.0.0)

## Preflight & Reference Environment
- **Workspace**: Repository root (portable relative paths only)
- **OS**: Windows 11 (64-bit)
- **Reference Hardware**:
  - Primary GPU: NVIDIA GeForce RTX-class GPU (NVML read-only telemetry)
  - Display: 5K2K 21:9 OLED (`5120×2160 @ 165.06 Hz`, HDR10 / WCG / 10 bpc, 150% DPI scaling)
  - Theme & Accessibility: Dark Mode + Windows Reduced Motion (`SPI_GETCLIENTAREAANIMATION`) tested
  - Controller: Sony DualSense Edge USB HID (`VID_054C / PID_0DF2`) + XInput fallback
  - Audio: Optional WASAPI shared-mode render endpoint (off by default)
- **Toolchain**:
  - MSVC `14.44+` (Visual Studio 2022 / Build Tools with C++ x64 workload, discovered dynamically via `vswhere.exe`)
  - CMake 3.20+ & Ninja
  - Windows 10/11 SDK (`fxc.exe`, `rc.exe`, `d3d12.h`, `d3d11.h`, `dxgi1_6.h`, `d2d1_3.h`, `dwrite_3.h`, `UIAutomation.h`, `mmdeviceapi.h`, `Audioclient.h`, `hidsdi.h`)
  - System32 DLLs: `nvml.dll`, `d3d12.dll`, `d3d11.dll`, `dxgi.dll`, `d2d1.dll`, `dwrite.dll`, `hid.dll`, `xinput1_4.dll`, `dwmapi.dll`, `uiautomationcore.dll`
- **HDR & DPI Screenshot Strategy**:
  - Built-in D3D12 backbuffer tone-mapped WIC PNG export (`--capture <path.png>` / `Ctrl+Shift+S`) for 1:1 physical pixels without HDR washout.
  - Standalone DPI-aware V2 `tools/win_capture.exe` (`PrintWindow(PW_RENDERFULLCONTENT)` + `DWMWA_EXTENDED_FRAME_BOUNDS`) to capture the real framed OS window.

## Status
- [x] Preflight environment verification
- [x] Phase 1 Steps 1–3: 39 raw ideas → top 6 shortlisted → 64 web searches (4 eliminated, 3 survivors)
- [x] Phase 1 Step 4: Build & run 3 hardware prototypes (`proto_phasescope` WINNER, `proto_vrrlab` runner-up, `proto_whinemap` dropped)
- [x] Phase 1 Step 5: Write `UNIQUENESS.md` & `DECISIONS.md`
- [x] Phase 2: Design brief, 3 rendered visual mockups + Light mode (inspected; Direction A selected), custom `.ico`
- [x] Phase 3: Build native `PhaseScope` (all 4 views, DX12 scRGB/SDR + HLSL shaders + DualSense Edge HID + NVML + Audio Click + UIA + 0 warnings under `/W4 /WX`)
- [x] Phase 4: 5 full launch/UIA/screenshot/stress/polish rounds (Rounds 1–5 complete, 0 functional bugs, 0 visual flaws, σ 0.03 ms pacing, 0 crashes)
- [x] Phase 5: Security hardening (`/GS /sdl /guard:cf /CETCOMPAT`, System32 DLL loading, foreground-only Raw Input, CSV injection & JSON bounds guards, `/analyze` clean, PII scrub, CI/CodeQL/Auto-Release GitHub pipelines)
