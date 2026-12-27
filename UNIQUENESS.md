# UNIQUENESS — PhaseScope

Date: 2026-12-26  
**Verdict for `PhaseScope`:** **No equivalent found** across the web, GitHub, Reddit (`r/OLED_Gaming`, `r/pcgaming`, `r/HDR_Den`, `r/OptimizedGaming`, `r/MouseReview`, `r/overclocking`, `r/Dualsense`), Steam, Microsoft Store, Product Hunt, and Hacker News (see complete search list below; this is not an absolute proof of non-existence).

---

## 1. One-Sentence Idea

**PhaseScope** is a live DirectX 12 optical phase bench that shows—side-by-side at your OLED monitor's true refresh cadence—how your mouse or controller polling rate beats against display scanout to create micro-judder during camera pans, lets you A/B raw engine bucketing versus sub-frame QPC resampling, and finds the exact FPS caps and polling pairings that minimize ripple and beat frequency.

---

## 2. Raw Idea Exploration (39 Ideas Across 6 Starting Points)

### Obvious First 10 (Assumed Anyone Would Generate — Immediately Discarded)
1. Generic FPS / GPU / CPU frametime overlay HUD clone.
2. Windows HDR calibration wizard clone.
3. OLED black-screensaver / taskbar auto-hider.
4. RGB strip / ambient screen-sync lighting controller.
5. GPU fan curve & acoustic preset utility.
6. Game launcher with local shader cache browser.
7. Window tiling / ultrawide snap zone manager.
8. Clipboard / screenshot organizer for game captures.
9. Prompt library / AI game-guide chat overlay.
10. Simple mouse polling rate Hz number readout.

### Starting Point A — Hidden Signals the GPU / Display / OS Know
11. **Zero-Injection System HDR Scope (`LumenScope`)** — DXGI `DuplicateOutput1` FP16 desktop capture plotting live PQ/scRGB waveform, CIE chromaticity, and nit histogram without ReShade. *(Shortlisted #1)*
12. **DWM Composition Flip-Mode Inspector** — Visualizer showing which active windows qualify for DirectFlip / Hardware Independent Flip / MPO planes vs falling back to composed copy.
13. **EDID / DisplayConfig Rational Refresh Drift Probe** — Tracks actual fractional refresh rate (`165.06 Hz` vs nominal `165 Hz`) against QPC and warns on VBlank clock drift.
14. **DXGI Frame-Latency Waitable-Object Queue Visualizer** — Live cutaway showing swapchain buffer residency (CPU queue, GPU queue, scanout) across sync intervals.
15. **NVML P-State Transition Hitch Detector** — Correlates clock-state/VRAM-clock steps directly against frame-time spikes during desktop and idle-game transitions.
16. **Shader Pipeline Compilation Burst Timeline** — Captures ETW D3D12 PSO creation bursts alongside frame-time spikes.

### Starting Point B — Perceptual Flaws on OLED & HDR Panels
17. **OLED Burn-In Cumulative Luminance Dosimeter (`LumaDose`)** — Tracks per-region luminance × dwell-time exposure heatmap over weeks of gaming/desktop use. *(Shortlisted #2)*
18. **Programmable VRR Frametime-CSV Replay & Dark-Edge Overshoot Bench (`VrrLab`)** — Replays real CapFrameX/PresentMon frametime CSVs on a native 10-bit PQ HDR DirectX 12 canvas with moving near-black edges to expose LFC & chrominance overshoot. *(Shortlisted #3)*
19. **Subpixel Fringing Angle & Text-Contrast Micro-Bench** — Tests RWBG / QD-OLED triangular subpixel fringing across ClearType/DirectWrite rendering modes at 100%–200% DPI.
20. **Peak-Luminance ABL Roll-Off Interactive Curve Studio** — Plots perceived highlight roll-off vs window size (%) across HGIG / DTM modes using manual visual matching.
21. **Pursuit Camera Motion-Clarity Vernier Gauge** — High-refresh scrolling optical slit chart calibrated to physical monitor PPI and refresh Hz.
22. **HDR Highlight Desaturation / Hue-Shift Comparator** — Side-by-side PQ clip vs filmic/BT.2390 tone-mapping curves with live chroma-shift vectors.
23. **Near-Black Dither Noise Floor Pattern Generator** — Live 10-bit vs 8-bit+FRC temporal dithering microscope near 0.01–2.0 nits.

### Starting Point C — Tactile & Timing Gaps in PC Controllers / Input
24. **Raw-Input-to-Scanout Polling Beat-Frequency & Sub-Frame Resampling Bench (`PhaseScope`)** — Simultaneously measures uncoalesced USB mouse/DualSense HID arrivals and real D3D12 `GetFrameStatistics` scanout phase, visualizing the exact packets-per-frame bucket beat, angular velocity ripple %, and a split-screen optical A/B comparing raw bucketing vs sub-frame QPC resampling. *(Shortlisted #4 — WINNER)*
25. **DualSense Adaptive Trigger Curve & Voice-Coil Haptics Studio (`TriggerForge`)** — Visual curve editor for 10-byte L2/R2 trigger reports + WASAPI channels 3/4 LRA waveform synthesizer. *(Shortlisted #6)*
26. **Hall-Effect / TMR Stick Circularity & ADC Micro-Step Microscope** — Dedicated polar residual plot quantifying sensor quantization steps and outer-rim radial error. *(Integrated as View 3 of PhaseScope!)*
27. **Controller Deadzone Feel Simulator** — Interactive ballistic crosshair testing axial vs radial vs scaled deadzones against stick drift.
28. **Audio-vs-Visual Beat Timing Calibration Pad** — Measures human reaction offset to simultaneous WASAPI audio clicks and VBlank optical flashes.
29. **USB Interrupt Hub Contention Live Meter** — Compares raw mouse jitter while moving a second high-polling HID device on the same USB host controller.

### Starting Point D — Physical Objects & Acoustic/Electrical Realities
30. **GPU Coil-Whine Acoustic FPS-Sweep Spectrogram Mapper (`WhineMap`)** — Sweeps D3D12 workload FPS caps while capturing microphone FFT (2–12 kHz) and NVML wattage to identify quiet FPS sweet spots. *(Shortlisted #5)*
31. **Fan Resonance RPM Acoustic Fingerprinter** — Sweeps manual/auto fan bands and records narrowband chassis hum frequencies.
32. **CRT-Beam Electron-Phosphor Persistence Simulator** — Shader-based BFI/rolling-scan simulator tuned to 165–480 Hz OLED panels.
33. **Vernier Caliper / Optical Chronograph Desk Instrument** — General physical metrology aesthetic applied to PC timing signals.

### Starting Point E — Overlooked Capture, Modding & Local-AI Workflows
34. **GPU Transient Load-Step & GDDR7 Silent-Slowdown Undervolt Bench (`VoltPulse`)** — Fires square-wave DX12 compute load steps while tracking NVML clocks and checksum integrity to catch silent ECC/EDC slowdown and transient droop. *(Evaluated alongside shortlist #5/#6)*
35. **Offline Frame-Gen Optical-Flow Artifact Comparator** — Runs local frame comparison on two captured framebuffers to flag HUD ghosting and occlusion halos.
36. **RenoDX / ReShade LUT A/B Split-Screen Grading Loupe** — Standalone `.cube` / HDR screenshot inspector with real-time split loupe and gamut warnings.
37. **DLSS / Native Motion-Vector Disocclusion Heatmap Viewer** — Diagnostic viewer for captured motion-vector/depth buffers.
38. **NVENC VMAF-Style Perceptual Bitrate-Step Sweeper** — Encodes a short local HDR reference clip at varying CRF/bitrates and plots banding in dark gradients.
39. **Local Capture Frame-Drop Forensic Timeline** — Correlates dropped frames in screen recordings with DWM vs CPU vs disk-flush stalls.

---

## 3. Shortlist of 6 & Existing-Product Audit

Each shortlisted idea was checked with **8+ differently worded searches** across the web, GitHub, Microsoft Store, Steam, Product Hunt, Hacker News, and Reddit (`r/OLED_Gaming`, `r/pcgaming`, `r/HDR_Den`, `r/OptimizedGaming`, `r/MouseReview`, `r/overclocking`, `r/Dualsense`).

| # | Shortlisted Idea | Closest Existing Products Found (with Links) | Decision |
|---|---|---|---|
| 1 | **LumenScope** (Zero-injection HDR Scope) | [`Shadetail/HDRScopes`](https://github.com/Shadetail/HDRScopes), [`HDRSnip`](https://www.microsoft.com/store/apps/), [`zmz125000/JXRConverter`](https://github.com/zmz125000/JXRConverter), [`ledoge/jxr_to_png`](https://github.com/ledoge/jxr_to_png), [`snaketech-tu/hdrshot`](https://github.com/snaketech-tu/hdrshot), [`VictorNicolasLO/abl-not`](https://github.com/VictorNicolasLO/abl-not) | **DROPPED** — `HDRScopes` already provides standalone scRGB FP16 desktop-capture CIE, waveform, vectorscope, and nit readouts without injection. |
| 2 | **LumaDose** (OLED Burn-In Dosimeter) | [`OLED Guard`](https://oledguard.com/), `OLED Burn-In Protection` (Microsoft Store), [`dxrksin/OLED-Engine`](https://github.com/dxrksin/OLED-Engine), [`georgeAbouKhalil/OLED-Guardian`](https://github.com/georgeAbouKhalil/OLED-Guardian) | **DROPPED** — `OLED Guard` already implements GPU-accelerated DXGI per-pixel cumulative `luminance × time` heatmaps. |
| 3 | **VrrLab** (10-bit PQ HDR VRR Replay & Dark-Edge Overshoot) | [`MattTS01/VRR_Flicker_Test_OpenGL`](https://github.com/MattTS01/VRR_Flicker_Test_OpenGL), [`MariuzM/vrr-flicker-test`](https://github.com/MariuzM/vrr-flicker-test), [`EeK9X/Flatline`](https://github.com/EeK9X/Flatline), [`Orbmu2k/NvidiaGsyncTweaks`](https://github.com/Orbmu2k/NvidiaGsyncTweaks), [`mpawlowski7/vk-gsync-demo`](https://github.com/mpawlowski7/vk-gsync-demo) | **SURVIVOR #2 (Runner-Up)** — No tool replays CapFrameX/PresentMon CSVs over native 10-bit PQ HDR, *but* physical VRR flicker and near-black overshoot cannot be verified visually in software captures; prototyped and ranked behind `PhaseScope`. |
| 4 | **PhaseScope** (Input-to-Scanout Beat-Frequency & Sub-Frame Resampling Optical Bench) | [`MouseCadence`](https://www.microsoft.com/store/apps/) (raw packet cadence only), [`Nuitfanee/ClickSyncMouseTester`](https://github.com/Nuitfanee/ClickSyncMouseTester) (raw mouse tester), [`liupanfengstarrysky/Mouse-polling-rate-testing-tool`](https://github.com/liupanfengstarrysky/Mouse-polling-rate-testing-tool), [`WyvernIXTL/gamepadla-plus`](https://github.com/WyvernIXTL/gamepadla-plus), [`xdr0p/stuttometer`](https://github.com/xdr0p/stuttometer) (ETW frame pacing), [`TestUFO`](https://www.testufo.com/) (browser jitter dots) | **WINNER — NO EQUIVALENT FOUND** — Existing mouse testers only graph packet intervals in isolation. Frame analyzers (`PresentMon`, `Stuttometer`) only inspect frame times. `TestUFO` shows browser-throttled coordinate dots. **No tool combines uncoalesced mouse + DualSense HID timing against live D3D12 `GetFrameStatistics` scanout phase, a split-screen optical pan A/B (raw bucketing vs sub-frame QPC resampling), a polar phase-precession clock, a live packets/frame bucket strip, and an interactive harmonic FPS-cap sweet-spot matrix that physically drives the VRR swapchain.** |
| 5 | **WhineMap** (GPU Coil-Whine FPS-Sweep Spectrogram) | `OCCT 15+` Coil Whine mode ([ocbase.com](https://www.ocbase.com/)), [`gfhdhytghd/p6ksing`](https://github.com/gfhdhytghd/p6ksing), [`Boof2015/prism`](https://github.com/Boof2015/prism), [`iBlessi/coil-whine-db`](https://github.com/iBlessi/coil-whine-db), browser WebGL coil whine tests | **SURVIVOR #3 (Eliminated after prototype)** — OCCT partially overlaps load modulation; prototype confirmed headset/desk mics filter out or miss 2–12 kHz whine (`-140.0 dBFS` band peak). |
| 6 | **TriggerForge** (DualSense Trigger & Haptic Studio) | [`Jellybit/DualSense-Haptic-Designer`](https://github.com/Jellybit/DualSense-Haptic-Designer), [`marcoswferreira/dualsense-studio`](https://github.com/marcoswferreira/dualsense-studio), [`nikhil8182/dualsense-studio`](https://github.com/nikhil8182/dualsense-studio), [`DSX`](https://store.steampowered.com/app/1812620/DSX/) | **DROPPED** — `Jellybit/DualSense-Haptic-Designer` already offers a visual adaptive trigger curve designer + audio-to-haptics EQ workbench as a standalone Windows `.exe`. |
| — | *(Bonus check)* **VoltPulse** (GPU Transient Load-Step & ECC Slowdown) | [`AntonioPalese/gpu-psu-stress`](https://github.com/AntonioPalese/gpu-psu-stress), [`smohring/rtx-auto-curve-optimizer`](https://github.com/smohring/rtx-auto-curve-optimizer), [`GpuZelenograd/memtest_vulkan`](https://github.com/GpuZelenograd/memtest_vulkan), `OCCT 3D Adaptive` | **DROPPED** — `gpu-psu-stress` and `rtx-auto-curve-optimizer` already cover DX12 pulsed loads, NVML logging, and error checking. |

---

## 4. Exact Searches Executed (64 Queries Across 8 Platforms)

### Idea 1 — HDR Scope (`LumenScope`) — 8 queries
1. `Windows HDR waveform monitor CIE chromaticity desktop capture tool github`
2. `"HDR" screenshot converter JXR to PNG tone map live preview split screen Windows`
3. `site:reddit.com/r/HDR_Den OR site:reddit.com/r/OLED_Gaming HDR analyzer without ReShade desktop capture`
4. `Lilium HDR analysis alternative standalone Windows app no injection`
5. `DXGI DuplicateOutput1 float16 HDR scope waveform tool github`
6. `site:store.steampowered.com HDR calibration OR HDR analyzer OR tone map utility`
7. `OLED ABL simulator brightness limiter tool Windows HDR github OR reddit`
8. `Microsoft Store OR Product Hunt HDR screenshot tone mapper viewer Windows scRGB`

### Idea 2 — OLED Burn-In Dosimeter (`LumaDose`) — 8 queries
9. `OLED burn-in dosimeter pixel wear tracker heatmap Windows app github`
10. `site:reddit.com/r/OLED_Gaming app that tracks static HUD brightness burn in heatmap`
11. `cumulative screen luminance wear tracker monitor OLED Windows software`
12. `static element detector OLED burn in risk analyzer Windows github`
13. `site:store.steampowered.com OLED burn in tracker OR monitor wear utility`
14. `site:news.ycombinator.com OLED burn-in tracker OR pixel luminance dosimeter`
15. `site:producthunt.com OLED burn in monitor OR HDR tool Windows`
16. `Microsoft Store OLED burn in monitor HUD detector Windows app`

### Idea 3 — VRR Flicker / Dark-Edge Overshoot (`VrrLab`) — 12 queries
17. `VRR flicker test tool OLED frametime jitter simulator Windows github`
18. `site:reddit.com/r/OLED_Gaming VRR flicker test app OR frametime oscillation tool`
19. `OLED near-black chrominance overshoot test pattern app Windows github OR reddit`
20. `LFC boundary tester VRR flicker threshold tool Windows DirectX`
21. `site:store.steampowered.com VRR flicker OR OLED test OR refresh rate utility`
22. `Microsoft Store OR Product Hunt VRR flicker test OLED Windows app`
23. `G-Sync pendulum demo alternative OLED VRR flicker calibration github`
24. `site:reddit.com/r/HDR_Den OR site:reddit.com/r/OptimizedGaming VRR flicker frame cap finder tool`
25. `replay CapFrameX OR PresentMon CSV frametimes on VRR OLED monitor tool github`
26. `HDR PQ 10-bit VRR flicker test DirectX 12 OLED Windows github`
27. `OLED VRR flicker contour map frametime jitter nits threshold profiler Windows`
28. `interactive OLED chrominance overshoot moving dark edge test DirectX Windows github`

### Idea 4 — Input-to-Scanout Phase Bench (`PhaseScope`) — 12 queries
29. `mouse polling rate monitor refresh rate aliasing beat frequency test tool github`
30. `site:reddit.com/r/pcgaming OR site:reddit.com/r/OptimizedGaming mouse polling rate beat frequency camera pan stutter tool`
31. `raw input packets per frame vsync scanout phase analyzer Windows github`
32. `MouseTester alternative monitor refresh rate sync microstutter analyzer Windows`
33. `site:reddit.com/r/OLED_Gaming OR site:reddit.com/r/MouseReview mouse polling sync refresh rate stutter test app`
34. `controller polling rate refresh rate aliasing stutter test Windows github`
35. `site:news.ycombinator.com mouse polling refresh rate aliasing OR VRR flicker tool`
36. `site:store.steampowered.com mouse polling OR input latency OR frametime stutter test utility`
37. `"packets per frame" OR "angular velocity ripple" mouse polling refresh rate visualizer Windows app`
38. `mouse input resampling sub-frame camera pan A/B comparison tool DirectX github`
39. `mouse polling rate monitor refresh rate harmonic calculator OR visualizer app`
40. `"phase aliasing" OR "scanout phase" mouse controller visualizer DirectX 12 Windows`

### Idea 5 — GPU Transient / Undervolt Tester (`VoltPulse`) — 8 queries
41. `GPU transient load step undervolt stress test tool Windows DirectX github`
42. `site:reddit.com/r/overclocking OR site:reddit.com/r/nvidia GPU undervolt transient spike test app`
43. `GDDR7 OR GDDR6X ECC error silent slowdown VRAM stability benchmark Windows github`
44. `OCCT alternative GPU transient load spike bit flip tester DirectX 12`
45. `site:store.steampowered.com GPU stress test OR undervolt stability OR VRAM tester`
46. `memtest_vulkan alternative DirectX 12 compute silent bit flip GPU stability github`
47. `site:news.ycombinator.com GPU undervolt transient test OR GDDR ECC slowdown tester`
48. `Microsoft Store OR Product Hunt GPU undervolt transient stability tester Windows`

### Idea 6 — DualSense Trigger & Haptics Studio (`TriggerForge`) — 8 queries
49. `DualSense adaptive trigger curve editor waveform studio Windows app github`
50. `DualSense voice coil LRA haptics synthesizer waveform designer Windows github`
51. `site:reddit.com/r/Dualsense OR site:reddit.com/r/pcgaming DualSense adaptive trigger visual curve editor tool`
52. `DSX DualSenseX alternative adaptive trigger designer oscilloscope Windows github`
53. `site:store.steampowered.com DualSense adaptive trigger OR haptics editor utility`
54. `PlayStation DualSense haptic studio PC WASAPI channels 3 4 tool github`
55. `site:news.ycombinator.com DualSense haptics studio OR adaptive trigger editor Windows`
56. `Microsoft Store OR Product Hunt DualSense trigger haptics editor Windows`

### Idea 7 — Coil-Whine Acoustic Mapper (`WhineMap`) — 8 queries
57. `GPU coil whine frequency sweeper FPS spectrogram microphone tool github`
58. `site:reddit.com/r/nvidia OR site:reddit.com/r/pcgaming app to measure coil whine FPS sweep microphone`
59. `fan resonance acoustic sweeper spectrogram PC Windows app github`
60. `GPU coil whine finder FPS sweep DirectX tool Windows`
61. `site:store.steampowered.com OR site:producthunt.com coil whine OR fan acoustic mapper`
62. `site:news.ycombinator.com GPU coil whine spectrogram OR fan acoustic mapper`
63. `Microsoft Store coil whine OR GPU acoustic frequency tester Windows`
64. `coil whine FPS cap finder NVML microphone FFT tool`

---

## 5. Prototype Validation Results (Live on RTX 5080 + 5K2K 165.06 Hz OLED + DualSense Edge)

All 3 surviving prototypes were compiled with MSVC 14.44 (`/std:c++20 /O2`) and run natively as a standard (non-admin) user:

### Prototype 1: `proto_phasescope.exe` — **PASS (WINNER)**
- `DisplayConfig`: `'LG ULTRAGEAR+' 165.06 Hz | HDR=1 | bpc=10 | SDRWhite=80 nits`
- `NVML`: `NVIDIA GeForce RTX 5080 | Core=2025 MHz | Power=60.27 W | Temp=56 C`
- `DualSense`: Opened `VID=0x054C PID=0x0DF2` (DualSense Edge) **standard-user non-admin OK**, `InputReportByteLength=64`, **160 reports at `MeanDt=1.000 ms (~1000.1 Hz)`**, Sticks `L=(128,123) R=(124,128)`
- `DXGIOutput6`: `5120x2160 MaxLum=1500.0 MinLum=0.0000`
- `D3D12` + `scRGB FP16 SwapChain4` + `SetColorSpace1` + `D3D11On12` + `D2D1.3` + `Wrapped FP16 Bitmap1`: **ALL `hr=0x00000000`**
- `RawInput`: Sent 641 relative packets, received 640 (`99.8%` capture accuracy)
- `GetFrameStatistics`: `RefreshDelta=148` over 0.9 s (`164.44 Hz` real hardware refresh tracking)

### Prototype 2: `proto_vrrlab.exe` — PASS (Runner-Up)
- `HDR10 PQ R10G10B10A2_UNORM` swapchain + `SetColorSpace1(G2084_NONE_P2020)`: `hr=0x00000000`
- Default Windows timer sleep caused `MeanAbsErr=7453.0 us` without high-resolution waitable timer (easily fixable with `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION`, which we will apply in `PhaseScope`).
- Disqualifying drawback as primary app: OLED physical VRR gamma flicker and PQ near-black chrominance overshoot cannot be evaluated via screenshots or automated checks.

### Prototype 3: `proto_whinemap.exe` — PASS (Eliminated)
- Default mic captured 4320 samples at `48000 Hz, 2ch, 32-bit float`, `RMS=-45.7 dBFS`, **`2-12kHz BandPeak=-140.0 dBFS`**.
- Disqualifying drawback: Headset boom mic processing/distance suppressed the very band where inductor whine lives.

## 6. Why `PhaseScope` Won
1. **Unmistakable 10-second magic**: Every enthusiast who has upgraded to a 240Hz/165Hz OLED or a 1000Hz–8000Hz mouse/controller immediately *sees* the optical pan shimmer and *watches* the `6 · 6 · 7 · 6 · 6 · 7` packets-per-frame beat tick around a precision horological VBlank clock.
2. **Real, un-faked, multi-subsystem hardware depth**: Exploits D3D12 + HLSL shaders, DXGI 1.6 scRGB HDR `ALLOW_TEARING`, `GetFrameStatistics`, `QueryDisplayConfig`, uncoalesced `WM_INPUT`, direct DualSense Edge USB HID (1000 Hz live!), and dynamic `nvml.dll` — all working **with zero admin elevation**.
3. **Repeatable utility**: Enthusiasts reopen it whenever they buy a mouse/dongle, overclock a controller, change USB ports, or dial in a game's FPS cap via RTSS/Special K to kill micro-judder.
4. **Honest, verifiable craft**: Both the math (bucket distribution, beat Hz, ripple %) and the rendered split-screen optical instrument can be rigorously unit-tested and visually inspected.
