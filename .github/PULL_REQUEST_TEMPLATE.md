## Summary
<!-- Briefly describe what this PR changes and why. -->

## Type of Change
- [ ] `feat:` New feature (triggers minor release on merge to `main`)
- [ ] `fix:` Bug fix (triggers patch release on merge to `main`)
- [ ] `perf:` / `refactor:` Performance or code cleanup
- [ ] `docs:` Documentation update
- [ ] `BREAKING CHANGE:` / `!:` Breaking change (triggers major release on merge to `main`)

## Verification Checklist
- [ ] `tools\build.cmd` builds cleanly with 0 warnings (`/W4 /WX /sdl /guard:cf`)
- [ ] `PhaseScopeTests.exe` passes all unit tests
- [ ] `tools\security_audit.ps1 -ExePath build\PhaseScope.exe` passes with 0 findings
- [ ] No personal paths, emails, tokens, or PNG metadata included
- [ ] No new network calls, admin requirements, or background hooks introduced
- [ ] Updated docs (`README.md`, `SECURITY.md`, `docs/ARCHITECTURE.md`) if applicable

## Hardware Tested (if UI / timing / HID change)
<!-- e.g., Windows 11, RTX 4080, 144Hz IPS SDR, Xbox Wireless -->
