param(
    [string]$ExePath = ""
)

$ErrorActionPreference = "Stop"
$script:failures = 0

function Fail([string]$msg) {
    Write-Host "  [FAIL] $msg" -ForegroundColor Red
    $script:failures++
}

function Pass([string]$msg) {
    Write-Host "  [OK]   $msg" -ForegroundColor Green
}

Write-Host "=== PhaseScope Automated Security & Safety Audit ==="

# Determine candidate text files (git-tracked when inside repo, otherwise workspace walk)
$files = @()
$gitFiles = git ls-files 2>$null
if ($LASTEXITCODE -eq 0 -and $gitFiles) {
    $files = $gitFiles | Where-Object { Test-Path $_ }
} else {
    $files = Get-ChildItem -Recurse -File | Where-Object {
        $_.FullName -notmatch '\\(\.git|build|build_clean|build_analyze|dist|prototypes\\bin)\\'
    } | ForEach-Object { $_.FullName }
}

$textExts = @(".cpp", ".h", ".hpp", ".c", ".hlsl", ".rc", ".manifest", ".txt", ".md", ".yml", ".yaml", ".json", ".cmd", ".ps1", ".py", ".cmake", ".gitignore")
$textFiles = $files | Where-Object {
    $ext = [System.IO.Path]::GetExtension($_).ToLowerInvariant()
    $name = [System.IO.Path]::GetFileName($_)
    ($textExts -contains $ext) -or ($name -in @("LICENSE", "CMakeLists.txt"))
}

# 1. PII / Secret / Local-Path Scan
Write-Host "`n[1/4] Scanning tracked files for PII, secrets, and local machine traces..."
$piiPatterns = @(
    @{ Name = "Private key";        Regex = 'BEGIN (RSA |EC |DSA |OPENSSH )?PRIVATE KEY' },
    @{ Name = "GitHub token";       Regex = '\b(ghp_|github_pat_|gho_|ghu_|ghs_)[A-Za-z0-9_]{20,}' },
    @{ Name = "API key / token";    Regex = '\b(sk-[A-Za-z0-9]{20,}|AKIA[0-9A-Z]{16}|xox[baprs]-[A-Za-z0-9-]{10,})' },
    @{ Name = "Personal email";     Regex = '[A-Za-z0-9._%+-]+@(gmail|hotmail|outlook|yahoo|icloud|proton)\.[A-Za-z]{2,}' },
    @{ Name = "Windows user path";  Regex = 'C:\\Users\\[^\\"'']+' },
    @{ Name = "Local drive path";   Regex = '(?i)\b[A-Z]:\\(Projects|Users|Dev|Source|Repos|Work)\\' },
    @{ Name = "Local placeholder email"; Regex = '@local\b' }
)

$piiHits = 0
$skipPiiFiles = @("tools/security_audit.ps1", "tools\security_audit.ps1", "docs/SECURITY_AUDIT.md", "docs\SECURITY_AUDIT.md")
foreach ($f in $textFiles) {
    $norm = $f -replace '\\', '/'
    if ($skipPiiFiles -contains $f -or $skipPiiFiles -contains $norm) { continue }
    $lines = Get-Content -Path $f -ErrorAction SilentlyContinue
    if (-not $lines) { continue }
    for ($i = 0; $i -lt $lines.Count; $i++) {
        $line = $lines[$i]
        foreach ($pat in $piiPatterns) {
            if ($line -match $pat.Regex) {
                Fail "$($pat.Name) found in ${f}:$($i + 1)"
                $piiHits++
            }
        }
    }
}
if ($piiHits -eq 0) { Pass "Zero secrets, personal emails, or local machine paths across $($textFiles.Count) text files" }

# 2. PNG Metadata Privacy Check (pure binary PNG chunk parser — no Python required)
Write-Host "`n[2/4] Verifying PNG assets contain zero text/EXIF metadata chunks..."
$pngFiles = $files | Where-Object { [System.IO.Path]::GetExtension($_).ToLowerInvariant() -eq ".png" }
$forbiddenChunks = @("tEXt", "zTXt", "iTXt", "eXIf", "tIME")
$pngHits = 0
foreach ($pf in $pngFiles) {
    $bytes = [System.IO.File]::ReadAllBytes($pf)
    if ($bytes.Length -lt 8 -or $bytes[0] -ne 0x89 -or $bytes[1] -ne 0x50 -or $bytes[2] -ne 0x4E -or $bytes[3] -ne 0x47) {
        Fail "Invalid PNG header: $pf"
        $pngHits++
        continue
    }
    $pos = 8
    while ($pos + 8 -le $bytes.Length) {
        $len = ([uint32]$bytes[$pos] -shl 24) -bor ([uint32]$bytes[$pos + 1] -shl 16) -bor ([uint32]$bytes[$pos + 2] -shl 8) -bor [uint32]$bytes[$pos + 3]
        $type = [System.Text.Encoding]::ASCII.GetString($bytes, $pos + 4, 4)
        if ($forbiddenChunks -contains $type) {
            Fail "Metadata chunk '$type' found in $pf"
            $pngHits++
        }
        if ($type -eq "IEND") { break }
        $pos += 12 + [int]$len
    }
}
if ($pngHits -eq 0) { Pass "All $($pngFiles.Count) PNG files are stripped of tEXt/zTXt/iTXt/eXIf/tIME metadata" }

# 3. Unsafe C/C++ API & Privacy Pattern Audit on src/
Write-Host "`n[3/4] Auditing src/ for unsafe APIs, DLL hijacking, background hooks, and network calls..."
$srcFiles = $files | Where-Object { ($_ -replace '\\', '/') -match '^src/.*\.(cpp|h)$' }
$bannedSrc = @(
    @{ Name = "Unguarded LoadLibrary";        Regex = '\bLoadLibrary[AW]?\s*\(' },
    @{ Name = "Process exec / shell";         Regex = '\b(ShellExecute[AW]?|WinExec|system|_wsystem|popen)\s*\(' },
    @{ Name = "Unsafe CRT string copy";       Regex = '\b(strcpy|strcat|sprintf|wsprintf[AW]?|gets|wcscpy|wcscat)\s*\(' },
    @{ Name = "Background Raw Input hook";    Regex = '\bRIDEV_INPUTSINK\b' },
    @{ Name = "Keyboard/Low-level hook";      Regex = '\bSetWindowsHookEx[AW]?\b' },
    @{ Name = "Process memory / injection";   Regex = '\b(OpenProcess|WriteProcessMemory|CreateRemoteThread|VirtualAllocEx)\s*\(' },
    @{ Name = "Networking API call";          Regex = '\b(WSAStartup|InternetOpen[AW]?|WinHttpOpen|URLDownloadToFile)\s*\(' },
    @{ Name = "Hardcoded URL in C++ binary";  Regex = 'https?://' }
)
$srcHits = 0
foreach ($sf in $srcFiles) {
    $lines = Get-Content -Path $sf -ErrorAction SilentlyContinue
    if (-not $lines) { continue }
    for ($i = 0; $i -lt $lines.Count; $i++) {
        $line = $lines[$i]
        # Skip single-line comments when checking banned identifier references
        $trimmed = $line.TrimStart()
        if ($trimmed.StartsWith("//")) { continue }
        foreach ($pat in $bannedSrc) {
            if ($line -match $pat.Regex) {
                Fail "$($pat.Name) in ${sf}:$($i + 1) -> $trimmed"
                $srcHits++
            }
        }
    }
}
if ($srcHits -eq 0) { Pass "All $($srcFiles.Count) C++ source/header files clean (0 unsafe APIs, 0 hooks, 0 network calls)" }

# 4. PE Binary Mitigation & Import Verification via dumpbin
Write-Host "`n[4/4] Checking PE binary security mitigations and imported DLLs..."
if ([string]::IsNullOrWhiteSpace($ExePath)) {
    Pass "Skipped binary dumpbin check (no -ExePath provided)"
} elseif (-not (Test-Path $ExePath)) {
    Fail "Executable not found: $ExePath"
} else {
    $dumpbin = Get-Command dumpbin.exe -ErrorAction SilentlyContinue
    if (-not $dumpbin) {
        Fail "dumpbin.exe not found on PATH (run from x64 Native Tools / vcvars64 environment)"
    } else {
        $hdr = & $dumpbin.Source /headers /loadconfig $ExePath | Out-String
        $required = @(
            @{ Name = "ASLR (Dynamic base)";          Regex = 'Dynamic base' },
            @{ Name = "64-bit ASLR (High Entropy VA)";Regex = 'High Entropy Virtual Addresses' },
            @{ Name = "DEP (NX compatible)";          Regex = 'NX compatible' },
            @{ Name = "Control Flow Guard";           Regex = 'Control Flow Guard' },
            @{ Name = "CFG Instrumented";             Regex = 'CF Instrumented' },
            @{ Name = "Intel CET Shadow Stack";       Regex = 'CET compatible' }
        )
        foreach ($req in $required) {
            if ($hdr -match $req.Regex) {
                Pass "$($req.Name) enabled"
            } else {
                Fail "$($req.Name) MISSING in $ExePath"
            }
        }

        $imports = & $dumpbin.Source /imports $ExePath | Out-String
        $bannedDlls = @("ws2_32.dll", "winhttp.dll", "wininet.dll", "urlmon.dll", "dnsapi.dll", "cryptnet.dll")
        $dllHits = 0
        foreach ($dll in $bannedDlls) {
            if ($imports -match [regex]::Escape($dll)) {
                Fail "Unexpected network DLL imported: $dll"
                $dllHits++
            }
        }
        if ($dllHits -eq 0) { Pass "Zero networking DLLs imported (offline-only verified via dumpbin /imports)" }
    }
}

Write-Host ""
if ($script:failures -gt 0) {
    Write-Host "AUDIT FAILED with $($script:failures) finding(s)." -ForegroundColor Red
    exit 1
}
Write-Host "AUDIT PASSED (0 findings)." -ForegroundColor Green
exit 0
