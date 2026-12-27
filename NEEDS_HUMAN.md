# NEEDS_HUMAN — Physical Verification Items

Every automated API, shader, render, HDR/SDR swapchain, UIA accessibility, keyboard shortcut, raw-input injection, DualSense Edge USB HID read, NVML probe, CSV/PNG export, persistence, and clean-rebuild check was verified directly during this unattended run.

Only the following physical-desk observations require a human at the monitor:

1. **Naked-Eye OLED Pursuit Perception (`165.06 Hz`)**: Judge subjectively with your own eyes on the `LG ULTRAGEAR+` panel how dramatic the side-by-side shutter reduction looks between `RAW · INTEGER BUCKET` (left, amber) and `RESAMPLED · SUB-FRAME QPC` (right, teal) during slow vs fast mouse pans (`Space` sweep vs real hand motion).
2. **Physical 360° DualSense Edge Stick Rotation**: Rotate both thumbsticks all the way around the outer octagonal/circular gates to populate all `36/36` rim sectors in View 3 (`Controller Microscope`) and inspect your physical module circularity error % and L2/R2 trigger linearity.
3. **Physical Multi-Monitor Drag & Live Windows HDR Toggle (`Win+Alt+B`)**: This machine has one active monitor (`LG ULTRAGEAR+` with HDR ON). Moving the window onto an SDR secondary display and toggling Windows HDR live (`Win+Alt+B`) triggers automatic swapchain recreation (`R16G16B16A16_FLOAT` scRGB ↔ `R8G8B8A8_UNORM` SDR); the code path is implemented and compiles cleanly, but could not be triggered physically without modifying OS display settings.
4. **USB Hot-Plug / Unplug & Sleep/Wake Cycle**: Unplugging and replugging the DualSense Edge cable mid-session (or clicking `RESCAN HID`) and resuming Windows from full hardware sleep/hibernation should be spot-checked manually.
5. **Audible Acoustic Beat Click (`[C]`)**: The optional, off-by-default WASAPI beat-flip micro-click compiles and gracefully initializes/degrades, but subjective loudness/tone comfort on your headset/speakers should be confirmed with ears.
