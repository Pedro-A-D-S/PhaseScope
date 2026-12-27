# Security Policy & Full Disclosure

## Supported Versions

| Version | Supported |
|---|---|
| `1.x` (latest release on `main`) | Yes |
| `< 1.0` | No |

---

## Reporting a Vulnerability

Please **do not** report security vulnerabilities through public GitHub Issues, Discussions, or Pull Requests.

Instead, report vulnerabilities privately via **GitHub Security Advisories**:

- **[Open a Private Security Advisory](https://github.com/Pedro-A-D-S/PhaseScope/security/advisories/new)**

Please include:
- A clear description of the vulnerability and potential impact
- Affected PhaseScope version / commit SHA
- Minimal reproduction steps or proof-of-concept input (e.g., malformed JSON or CLI flag)
- Your Windows version and hardware setup if relevant

### Response Timeline
- **Initial acknowledgment**: Within **48 hours**
- **Triage & severity assessment**: Within **7 days**
- **Fix & coordinated disclosure**: We aim to ship a patched release via the automated GitHub release pipeline and publish the advisory credit (with your consent) once a fix is available.

---

## Full Security & Privacy Disclosure

PhaseScope is designed as a **zero-trust, offline-first, standard-user native Windows utility**. Users and security reviewers can verify every claim below directly from source code and CI artifacts.

### 1. Zero Network Access & Zero Telemetry
- PhaseScope performs **no HTTP/HTTPS requests, no analytics, no telemetry, no crash uploads, no auto-update checks, and no account sign-in**.
- CI runs `dumpbin /imports PhaseScope.exe` on every build and fails if any networking DLL (`ws2_32.dll`, `winhttp.dll`, `wininet.dll`, `urlmon.dll`, `dnsapi.dll`, `cryptnet.dll`) is imported.

### 2. Zero Elevation, Zero Kernel Drivers, Zero Game Injection
- Embedded manifest (`resources/app.manifest`) requests `asInvoker` (standard user — never triggers UAC).
- Does **not** install kernel drivers, services, scheduled tasks, or shell extensions.
- Does **not** call `OpenProcess`, `WriteProcessMemory`, `CreateRemoteThread`, `VirtualAllocEx`, or `SetWindowsHookEx`.
- Does **not** modify games, GPU drivers, display settings, or Windows Registry.

### 3. Complete Windows API & Hardware Access Inventory

| Subsystem | APIs / Libraries Used | Access Scope | Why |
|---|---|---|---|
| Rendering & HDR | `d3d12`, `d3d11`, `dxgi`, `d2d1`, `dwrite`, `dwmapi`, `windowscodecs` | Read/render own window only | Native scRGB FP16 HDR / SDR swapchain, HLSL optical pan stage, WIC PNG export |
| Display Timing | `QueryDisplayConfig`, `GetDisplayConfigBufferSizes`, `DXGIOutput6::GetDesc1`, `GetFrameStatistics` | Read-only | Detect refresh rate, monitor name, HDR/WCG status, SDR white nits, VBlank timestamps |
| Raw Mouse Timing | `RegisterRawInputDevices` (`0x01/0x02`, `dwFlags = 0`), `GetRawInputData` | **Foreground only** relative `(dx, dy)` deltas | Measure mouse polling rate & packet bucketing while PhaseScope is focused. Never registers keyboards, buttons, or background `RIDEV_INPUTSINK` |
| Controller HID | `SetupAPI`, `hid.dll`, `CreateFileW(GENERIC_READ)`, `xinput` | **Read-only** (`VID_054C` Sony DualSense family + XInput) | Live thumbstick circularity, triggers, battery, and USB polling interval analysis. Never writes HID output reports or flashes firmware |
| GPU Telemetry | `LoadLibraryExW(L"nvml.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)` | **Read-only** (optional) | Read GPU name, clocks, temperature, power, utilization; degrades cleanly on AMD/Intel GPUs |
| Acoustic Click | `WASAPI` (`IMMDeviceEnumerator`, `IAudioClient`, `IAudioRenderClient`) | Optional shared-mode audio output, **off by default** | User-toggled `[C]` 2.5 ms beat-wrap micro-click; never opens microphones |
| Accessibility | `UIAutomationCore` | Own window controls only | Named controls and `InvokePattern` for screen readers and keyboard users |
| Local Storage | `phasescope_config.json`, `phasescope_sessions.json`, `phasescope_export.csv`, `phasescope_snapshot.png` | Current exe folder (or `--portable <dir>`) | Persist local preferences, recordings, and explicit exports |

### 4. Binary, Compiler & Input Hardening
- **DLL hijacking defense**: `SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32)` at entry in `wWinMain`; `nvml.dll` loaded strictly from `System32` via `LOAD_LIBRARY_SEARCH_SYSTEM32`.
- **MSVC exploit mitigations**: Compiled with `/W4 /WX /permissive- /GS /sdl /guard:cf` and linked with `/DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /CETCOMPAT /GUARD:CF`.
- **Verified PE headers**: CI enforces ASLR, 64-bit High-Entropy VA, DEP/NX, Control Flow Guard (`CF Instrumented`), and Intel CET Shadow Stack on every release build via `dumpbin`.
- **Input & parser hardening**:
  - CLI arguments clamped (`--width` `640..7680`, `--height` `480..4320`, `--frames` `1..600`, `--view` `0..3`, `--scene` `0..2`, allowlisted `--poll`).
  - JSON file reads capped at **16 MB**, `phaseHist24` array parsing capped at 64 entries, max `4096` session records.
  - CSV exports neutralize formula injection (`=`, `+`, `-`, `@`, `\t`, `\r` prefixed with `'` per OWASP guidance).
  - Overlapped HID reads cancel safely via `CancelIoEx` + synchronous `GetOverlappedResult` before reusing buffers or closing handles.
  - Non-finite floats (`NaN`/`Inf`) and zero/backward timestamps guarded in core math and telemetry analyzers.

### 5. Supply-Chain Security & Artifact Verification
Every official GitHub Release is built cleanly on GitHub-hosted `windows-latest` runners from public source code:
- **Zero third-party source dependencies** (only Microsoft Windows SDK & MSVC standard library).
- **SHA-pinned GitHub Actions** with least-privilege `permissions:` blocks and weekly Dependabot updates.
- **Automated CodeQL** (`cpp` and `actions` query suites) + MSVC `/analyze` static analysis.
- **Build Provenance Attestations** (`actions/attest-build-provenance`) + `SHA256SUMS.txt`.

Verify a downloaded release locally:

```powershell
# 1. Verify SHA-256 checksum
Get-FileHash .\PhaseScope-v1.0.0-win64.zip -Algorithm SHA256
Get-Content .\SHA256SUMS.txt

# 2. Verify cryptographic GitHub build provenance (requires GitHub CLI)
gh attestation verify .\PhaseScope-v1.0.0-win64.zip --repo Pedro-A-D-S/PhaseScope
```

> **Note on Unsigned Executables / SmartScreen**: As an independent open-source project without an EV code-signing certificate, Windows SmartScreen may show an "Unknown publisher" prompt on first launch. Verify the checksum and GitHub build provenance above, or build directly from source with `tools\build.cmd`.

See [docs/SECURITY_AUDIT.md](docs/SECURITY_AUDIT.md) for the complete security audit report and remediated findings.
