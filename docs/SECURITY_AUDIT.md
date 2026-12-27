# PhaseScope Security Audit Report

**Audit Date:** 2026-12-27  
**Target Version:** `v1.0.0` (`PhaseScope.exe`, Windows x64)  
**Methodology:** Layered static analysis, runtime hardening review, binary mitigation verification, privacy/PII scrubbing, and CI/CD supply-chain hardening.

---

## 1. Scope & Threat Model

PhaseScope is an offline, standard-user (`asInvoker`) native Windows desktop utility written in C++20 with zero external dependencies.

### Trust Boundaries & Attack Surfaces Reviewed
1. **Dynamic Library Loading**: Optional `nvml.dll` loading and Win32 loader search order.
2. **Untrusted Local Files**: `phasescope_config.json`, `phasescope_sessions.json`, and exported `phasescope_export.csv`.
3. **Command-Line Arguments**: `--width`, `--height`, `--frames`, `--view`, `--scene`, `--poll`, `--portable`, `--capture`.
4. **Hardware / Device Inputs**: Raw mouse input (`WM_INPUT`), USB/Bluetooth HID reports (`SetupAPI`/`ReadFile` for Sony DualSense family).
5. **UI Automation & COM**: `IRawElementProviderFragment` `SAFEARRAY` construction and lifetime.
6. **Binary & Supply Chain**: Compiler/linker exploit mitigations, GitHub Actions workflow permissions & action pinning, build provenance, and secret/PII hygiene.

### Out of Scope
- Physical hardware faults or malicious kernel/administrator attackers (the app intentionally runs as standard user without a kernel driver).

---

## 2. Findings & Remediations

| ID | Severity | Area | Finding | Remediation | Status |
|---|---|---|---|---|---|
| `PS-001` | High | DLL Loading | `nvml_probe.cpp` called `LoadLibraryW(L"nvml.dll")` without search-path restriction (DLL planting / hijacking vector). | Added `SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32)` in `wWinMain` and changed call to `LoadLibraryExW(L"nvml.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)`. | Fixed |
| `PS-002` | Medium | Privacy / Input | `raw_input.cpp` used `RIDEV_INPUTSINK`, receiving relative mouse deltas even when other apps were focused. | Changed `rid.dwFlags = 0` so mouse polling is strictly **foreground-only** while PhaseScope is active. | Fixed |
| `PS-003` | Medium | Concurrency / HID | `dualsense_hid.cpp` called `CancelIo` on read timeout without waiting for overlapped completion, and did not check `CreateEventW` or `HidP_GetCaps` return values. | Replaced with `CancelIoEx(hDev, &ov)` + synchronous `GetOverlappedResult`, added null guard on `ov.hEvent`, and checked `HidP_GetCaps(...) == HIDP_STATUS_SUCCESS`. | Fixed |
| `PS-004` | Medium | Parser / DoS | `session_store.cpp` read JSON files without size limits and did not cap parsed session count or array length. | Added 16 MB file-size cap (`kMaxJsonFileBytes`), max `4096` sessions (`kMaxSessions`), and max `64` integer array elements (`kMaxIntArrayElements`). | Fixed |
| `PS-005` | Medium | Export Injection | `ExportSessionsCsv` quoted fields but did not neutralize spreadsheet formula prefixes (`=`, `+`, `-`, `@`, `\t`, `\r`). | Prefixed leading formula triggers with `'` per OWASP CSV Injection guidance; verified by unit tests. | Fixed |
| `PS-006` | Low | CLI Validation | `main.cpp` passed `_wtoi` values directly for `--width`, `--height`, `--frames`, `--view`, `--scene`, `--poll`. | Clamped all numeric ranges and allowlisted `--poll` to `{0,125,250,500,1000,2000,4000,8000}`. | Fixed |
| `PS-007` | Low | Static Analysis (`/analyze`) | MSVC `/analyze` flagged `C28251` on `wWinMain` annotations, `C6031` on `HidP_GetCaps`, and `C6031` on `SafeArrayPutElement` (plus missing null check on `SafeArrayCreateVector`). | Added SAL annotations to `wWinMain`, checked `HidP_GetCaps`, null-checked `SafeArrayCreateVector`, and handled `SafeArrayPutElement` `HRESULT` cleanly. Zero `/analyze` warnings remain. | Fixed |
| `PS-008` | Low | Binary Hardening | Release builds lacked explicit `/GS`, `/sdl`, `/guard:cf`, and `/CETCOMPAT` flags. | Enabled `/GS /sdl /guard:cf` and `/DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /CETCOMPAT /GUARD:CF` across all CMake targets; verified via `dumpbin`. | Fixed |
| `PS-009` | Low | Privacy / Hygiene | Local workspace path, exact disk sizes, insider OS build string, and hardcoded SDK/VS paths existed in scratch docs/scripts and git history. | Scrubbed all machine traces, switched build scripts to `vswhere.exe` & dynamic SDK discovery, squashed git history onto a clean `main` branch with GitHub noreply identity. | Fixed |

---

## 3. Automated Verification Evidence (`v1.0.0`)

Executed locally and enforced on every push/PR in `.github/workflows/ci.yml`:

- **Unit & Security Regression Suite (`PhaseScopeTests.exe`)**: `60 passed, 0 failed` (including CSV formula-injection neutralization, bounded JSON arrays, truncated JSON rejection, NaN/Inf/1M-packet resilience, DualSense report parsing).
- **Compiler Warnings (`/W4 /WX /permissive- /GS /sdl /guard:cf`)**: `0 warnings, 0 errors`.
- **MSVC Static Analysis (`/analyze /analyze:external-`)**: `0 warnings, 0 errors` across all 24 build targets.
- **Self-Test (`PhaseScope.exe --self-test`)**: Exit code `0`.
- **Automated Audit (`tools/security_audit.ps1 -ExePath build_clean\PhaseScope.exe`)**:
  - `[OK]` Zero secrets, private keys, tokens, personal emails, or local machine paths across tracked text files.
  - `[OK]` All 14 PNG assets free of `tEXt`, `zTXt`, `iTXt`, `eXIf`, and `tIME` metadata chunks.
  - `[OK]` All 29 C++ source/header files clean of banned CRT string functions, unguarded `LoadLibrary`, process-execution APIs, background hooks, injection APIs, and hardcoded URLs.
  - `[OK]` PE headers verified via `dumpbin /headers /loadconfig`:
    - `Dynamic base` (ASLR)
    - `High Entropy Virtual Addresses` (64-bit ASLR)
    - `NX compatible` (DEP)
    - `Control Flow Guard` (`CF Instrumented`)
    - `CET compatible` (Intel CET Shadow Stack)
  - `[OK]` Zero networking DLLs imported via `dumpbin /imports` (`ws2_32.dll`, `winhttp.dll`, `wininet.dll`, `urlmon.dll`, `dnsapi.dll`, `cryptnet.dll`).

---

## 4. CI/CD & Supply-Chain Controls

- **SHA-pinned GitHub Actions**: Every `uses:` reference in `.github/workflows/` is pinned to a full 40-character commit SHA.
- **Least-privilege permissions**:
  - `ci.yml`: `contents: read`, `persist-credentials: false`.
  - `codeql.yml`: `actions: read`, `contents: read`, `security-events: write`, `persist-credentials: false`.
  - `release.yml`: `contents: write`, `id-token: write`, `attestations: write`.
- **Continuous Scanning**: CodeQL (`cpp` and `actions`) on every push/PR to `main` plus weekly schedule; Dependabot monitoring `github-actions` weekly.
- **Provenance**: Every automated release publishes `PhaseScope-vX.Y.Z-win64.zip`, `SHA256SUMS.txt`, and GitHub build provenance attestations (`actions/attest-build-provenance`).
