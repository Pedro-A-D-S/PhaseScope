# Contributing to PhaseScope

Thank you for contributing to **PhaseScope**! This project is MIT-licensed open source and welcomes bug reports, hardware compatibility notes (monitors, mice, controllers), shader/UI improvements, documentation updates, and pull requests.

Please follow our [Code of Conduct](CODE_OF_CONDUCT.md) in all interactions.

---

## Prerequisites

- **Windows 10 or Windows 11 (x64)**
- **Visual Studio 2022 or Build Tools** with the **Desktop development with C++** workload (MSVC `14.44+`, CMake `3.20+`, Ninja)
- **Windows 10/11 SDK** (providing `fxc.exe`, `rc.exe`, DirectX 12, Direct2D 1.3, DirectWrite 3, DXGI 1.6, HID, UIAutomation headers)
- **PowerShell 5.1+** (for the automated security audit script)

No external NuGet/vcpkg/npm packages are required.

---

## Local Build, Test & Audit Workflow

```cmd
:: 1. Build Release and run unit tests (auto-detects VS via vswhere.exe)
tools\build.cmd

:: 2. Run the native self-test
build\PhaseScope.exe --self-test

:: 3. Run the automated security, PII, PNG metadata, and PE mitigation audit
powershell -NoProfile -ExecutionPolicy Bypass -File tools\security_audit.ps1 -ExePath build\PhaseScope.exe
```

To run **MSVC `/analyze` static security analysis** locally (from an x64 Native Tools prompt):

```cmd
cmake -B build_analyze -G Ninja -DCMAKE_BUILD_TYPE=Release -DPHASESCOPE_ANALYZE=ON
cmake --build build_analyze
```

For clean release verification from scratch, run `tools\clean_build.cmd`.

---

## Coding & Security Standards

- **Zero warnings policy**: All targets compile with `/W4 /WX /permissive- /utf-8 /GS /sdl /guard:cf` and link with `/DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /CETCOMPAT /GUARD:CF`.
- **Zero external bloat & zero network calls**: Do not add telemetry, HTTP clients, auto-updaters, kernel drivers, or admin elevation requirements.
- **DLL & input safety**:
  - Load optional system DLLs strictly with `LoadLibraryExW(..., LOAD_LIBRARY_SEARCH_SYSTEM32)`.
  - Keep `WM_INPUT` foreground-only (never add `RIDEV_INPUTSINK` or keyboard hooks).
  - Never use banned CRT string functions (`strcpy`, `strcat`, `sprintf`, etc.) or process-execution APIs (`ShellExecute`, `system`).
- **Honest telemetry**: Label any synthetic sweep distinctly from live hardware input. Never fabricate hardware readings.
- **Zero personal data**: Do not commit personal emails, local user paths, machine-specific serials, or PNG files with EXIF/text metadata. CI enforces this automatically via `tools/security_audit.ps1`.
- **Tests**: Add or update unit tests in `tests/test_core.cpp` for changes under `src/core/`.

---

## Commit Messages & Automated Releases

Merging to `main` **automatically builds, tests, audits, signs with provenance attestation, and publishes a new GitHub Release** containing `PhaseScope-vX.Y.Z-win64.zip` (with `PhaseScope.exe` inside) and `SHA256SUMS.txt`.

Version bumps follow **Conventional Commits**:

| Commit Prefix | SemVer Bump | Example |
|---|---|---|
| `fix:`, `perf:`, `docs:`, `chore:`, `refactor:` | Patch (`1.0.x`) | `fix: clamp DualSense bluetooth report length` |
| `feat:` | Minor (`1.x.0`) | `feat: add 8KHz polling preset indicator` |
| `BREAKING CHANGE:` or `feat!:` | Major (`x.0.0`) | `feat!: change session JSON schema v2` |
| `[skip release]` in message | No release | `docs: fix typo in README [skip release]` |

---

## Pull Request Checklist

Before opening a PR, please ensure:
1. `tools\build.cmd` succeeds with 0 warnings and all `PhaseScopeTests.exe` tests pass.
2. `tools\security_audit.ps1 -ExePath build\PhaseScope.exe` passes with 0 findings.
3. Changes are strictly scoped and described clearly (include hardware model + screenshot if changing rendering/UI).
4. Relevant documentation (`README.md`, `SECURITY.md`, `docs/ARCHITECTURE.md`) is updated if behavior or API usage changes.
