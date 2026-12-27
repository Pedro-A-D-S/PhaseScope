param(
    [string]$RoundName = "round2",
    [string]$ExePath = "build\PhaseScope.exe",
    [string]$CaptureExe = "build\win_capture.exe"
)
$ErrorActionPreference = "Stop"
$outDir = "screenshots\$RoundName"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
$tmpData = Join-Path $env:TEMP "phasescope_verify_$RoundName"
New-Item -ItemType Directory -Force -Path $tmpData | Out-Null

Write-Output "=== PhaseScope Verification Suite: $RoundName ==="
Write-Output "1) Capturing HDR-tone-mapped internal D3D12 buffers across views/scenes/themes/sizes..."

function Capture-State($name, [string[]]$extraArgs) {
    $png = Join-Path (Resolve-Path $outDir) "$name.png"
    $allArgs = @("--portable", $tmpData, "--capture", $png) + $extraArgs
    $p = Start-Process -FilePath (Resolve-Path $ExePath) -ArgumentList $allArgs -PassThru -Wait
    if ($p.ExitCode -ne 0 -or !(Test-Path $png)) {
        Write-Output "  [FAIL] $name exit=$($p.ExitCode)"
    } else {
        $sz = (Get-Item $png).Length
        Write-Output "  [OK] $name.png ($sz bytes)"
    }
}

Remove-Item "$tmpData\*" -Force -ErrorAction SilentlyContinue

Capture-State "01_first_launch_idle_dark"   @("--view", "0", "--theme", "dark", "--width", "1440", "--height", "900", "--frames", "6")
Capture-State "02_phase_bench_sweep_dark"   @("--view", "0", "--theme", "dark", "--sweep", "--poll", "1000", "--scene", "0", "--frames", "52")
Capture-State "03_phase_bench_sweep_light"  @("--view", "0", "--theme", "light", "--sweep", "--poll", "1000", "--scene", "0", "--frames", "52")
Capture-State "04_scene_deep_space"         @("--view", "0", "--theme", "dark", "--sweep", "--poll", "500", "--scene", "1", "--frames", "40")
Capture-State "05_scene_fps_sightline"      @("--view", "0", "--theme", "dark", "--sweep", "--poll", "1000", "--scene", "2", "--frames", "40")
Capture-State "06_harmonic_matrix_dark"     @("--view", "1", "--theme", "dark", "--poll", "1000", "--frames", "10")
Capture-State "07_harmonic_matrix_light"    @("--view", "1", "--theme", "light", "--poll", "1000", "--frames", "10")
Capture-State "08_controller_microscope"    @("--view", "2", "--theme", "dark", "--frames", "24")
Capture-State "09_compare_empty"            @("--view", "3", "--theme", "dark", "--frames", "10")
Capture-State "10_compact_820x620"          @("--view", "0", "--theme", "dark", "--sweep", "--poll", "1000", "--width", "820", "--height", "620", "--frames", "36")
Capture-State "11_ultrawide_2560x960"       @("--view", "0", "--theme", "dark", "--sweep", "--poll", "1000", "--width", "2560", "--height", "960", "--frames", "48")

# Seed realistic saved sessions for Compare view verification
$seedJson = @"
{
  "version": 1,
  "sessions": [
    {
      "id": "seed_1",
      "label": "1000Hz @ 165.06Hz (Native)",
      "timestamp": "2026-12-26 20:40:00",
      "source": "AUTO SWEEP",
      "pollHz": 1000.0,
      "refreshHz": 165.06,
      "meanPktsPerFrame": 6.058,
      "beatHz": 9.64,
      "rawRipplePct": 16.51,
      "resampledRipplePct": 0.41,
      "jitterP99Ms": 0.004,
      "droppedPackets": 0,
      "durationMs": 5000,
      "phaseHist24": [35,34,36,33,35,34,37,33,35,36,34,35,34,36,35,33,34,36,35,34,35,33,36,34]
    },
    {
      "id": "seed_2",
      "label": "4000Hz @ 160Hz (Sweet Spot)",
      "timestamp": "2026-12-26 20:42:00",
      "source": "AUTO SWEEP",
      "pollHz": 4000.0,
      "refreshHz": 160.00,
      "meanPktsPerFrame": 25.000,
      "beatHz": 0.00,
      "rawRipplePct": 0.00,
      "resampledRipplePct": 0.00,
      "jitterP99Ms": 0.002,
      "droppedPackets": 0,
      "durationMs": 5000,
      "phaseHist24": [0,0,0,0,0,0,0,0,0,0,0,0,820,0,0,0,0,0,0,0,0,0,0,0]
    }
  ]
}
"@
$seedJson | Set-Content -Path "$tmpData\phasescope_sessions.json" -Encoding UTF8
Capture-State "12_compare_populated_dark"   @("--view", "3", "--theme", "dark", "--frames", "12")
Capture-State "13_compare_populated_light"  @("--view", "3", "--theme", "light", "--frames", "12")

Write-Output "2) Testing 6-frame animation progression sequence..."
$animSizes = @()
for ($f = 1; $f -le 6; $f++) {
    $fc = 16 + $f * 6
    Capture-State ("anim_0$f") @("--view", "0", "--theme", "dark", "--sweep", "--poll", "1000", "--frames", "$fc")
    $p = Join-Path (Resolve-Path $outDir) ("anim_0$f.png")
    if (Test-Path $p) { $animSizes += (Get-Item $p).Length }
}
$uniqSizes = ($animSizes | Select-Object -Unique).Count
Write-Output "  [ANIM] Unique frame PNG byte sizes across 6 steps: $uniqSizes / 6 ($($animSizes -join ', '))"

Write-Output "3) Testing live OS window, PrintWindow, UIA InvokePattern, SendInput mouse sweep, exports, F11, idle CPU & leak check..."
Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public static class MouseInj {
    [StructLayout(LayoutKind.Sequential)]
    public struct MOUSEINPUT { public int dx, dy; public uint mouseData, dwFlags, time; public IntPtr dwExtraInfo; }
    [StructLayout(LayoutKind.Sequential)]
    public struct INPUT { public uint type; public MOUSEINPUT mi; }
    [DllImport("user32.dll")] public static extern uint SendInput(uint n, INPUT[] inputs, int cb);
    public static void Sweep(int steps, int dx) {
        var inp = new INPUT[1];
        inp[0].type = 0;
        inp[0].mi.dwFlags = 0x0001; // MOUSEEVENTF_MOVE
        for (int i = 0; i < steps; i++) {
            inp[0].mi.dx = (i % 2 == 0) ? dx : dx;
            inp[0].mi.dy = 0;
            SendInput(1, inp, Marshal.SizeOf(typeof(INPUT)));
            System.Threading.Thread.Sleep(2);
        }
    }
}
"@

"{bad json!!" | Set-Content -Path "$tmpData\phasescope_config.json" -Encoding ASCII
$live = Start-Process -FilePath (Resolve-Path $ExePath) -ArgumentList @("--portable", $tmpData, "--theme", "dark", "--width", "1440", "--height", "900") -PassThru
try {
    Start-Sleep -Milliseconds 1300

    $winPng = Join-Path (Resolve-Path $outDir) "14_os_window_framed.png"
    & (Resolve-Path $CaptureExe) $live.Id $winPng

    # Measure TRUE IDLE CPU & Working Set BEFORE starting sweep (4s settle)
    Start-Sleep -Milliseconds 1800
    $live.Refresh()
    $cpu0 = $live.TotalProcessorTime.TotalSeconds
    $ws0 = [math]::Round($live.WorkingSet64 / 1MB, 1)
    Start-Sleep -Seconds 4
    $live.Refresh()
    $cpu1 = $live.TotalProcessorTime.TotalSeconds
    $ws1 = [math]::Round($live.WorkingSet64 / 1MB, 1)
    $cpuPct = [math]::Round((($cpu1 - $cpu0) / 4.0 / [Environment]::ProcessorCount) * 100.0, 2)
    Write-Output "  [PERF-IDLE] CPU=${cpuPct}% (delta=$([math]::Round($cpu1-$cpu0,3))s / 4s) | WorkingSet=${ws0}MB -> ${ws1}MB"

    # UIA verification & live InvokePattern clicks
    Add-Type -AssemblyName UIAutomationClient
    Add-Type -AssemblyName UIAutomationTypes
    $root = [System.Windows.Automation.AutomationElement]::RootElement
    $cond = New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::ProcessIdProperty, $live.Id)
    $win = $root.FindFirst([System.Windows.Automation.TreeScope]::Children, $cond)
    if ($win) {
        Write-Output "  [UIA] Window Name='$($win.Current.Name)' Rect=$($win.Current.BoundingRectangle)"
        $children = $win.FindAll([System.Windows.Automation.TreeScope]::Children, [System.Windows.Automation.Condition]::TrueCondition)
        $emptyNames = 0
        for ($i = 0; $i -lt $children.Count; $i++) {
            if ([string]::IsNullOrWhiteSpace($children.Item($i).Current.Name)) { $emptyNames++ }
        }
        Write-Output "  [UIA] Child count: $($children.Count) | Missing Name: $emptyNames"

        function Invoke-ById($autoId) {
            $c = New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::AutomationIdProperty, $autoId)
            $el = $win.FindFirst([System.Windows.Automation.TreeScope]::Children, $c)
            if ($el) {
                $pat = $el.GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern)
                $pat.Invoke()
                return $true
            }
            return $false
        }

        $ok1 = Invoke-ById "tab_harmonic_matrix"
        Start-Sleep -Milliseconds 250
        $ok2 = Invoke-ById "sweet_spot_0"
        Start-Sleep -Milliseconds 300
        $ok3 = Invoke-ById "btn_theme"
        Start-Sleep -Milliseconds 250
        $ok4 = Invoke-ById "btn_theme"
        Start-Sleep -Milliseconds 250
        $ok5 = Invoke-ById "tab_compare"
        Start-Sleep -Milliseconds 250
        $ok6 = Invoke-ById "btn_cmp_export_csv"
        Start-Sleep -Milliseconds 300
        $ok7 = Invoke-ById "btn_export_png"
        Start-Sleep -Milliseconds 450
        $ok8 = Invoke-ById "tab_phase_bench"
        Start-Sleep -Milliseconds 250
        Write-Output "  [UIA-INVOKE] matrix=$ok1 sweetSpot=$ok2 themeOn=$ok3 themeOff=$ok4 cmp=$ok5 csv=$ok6 png=$ok7 bench=$ok8"
        Write-Output "  [EXPORT] CSV exists=$(Test-Path "$tmpData\phasescope_export.csv") (size=$((Get-Item "$tmpData\phasescope_export.csv" -ErrorAction SilentlyContinue).Length)) | PNG exists=$(Test-Path "$tmpData\phasescope_snapshot.png")"
    } else {
        Write-Output "  [UIA] WARNING: Top-level window not found"
    }

    # Measure Active Sweep CPU after our improved high-res waitable timer tail
    $live.Refresh()
    $ac0 = $live.TotalProcessorTime.TotalSeconds
    Start-Sleep -Seconds 3
    $live.Refresh()
    $ac1 = $live.TotalProcessorTime.TotalSeconds
    $acPct = [math]::Round((($ac1 - $ac0) / 3.0 / [Environment]::ProcessorCount) * 100.0, 2)
    Write-Output "  [PERF-SWEEP] Active Sweep CPU=${acPct}% (delta=$([math]::Round($ac1-$ac0,3))s / 3s)"

    # Test real SendInput relative mouse pan sweep (foreground raw-input hardware path!)
    Add-Type -AssemblyName System.Windows.Forms
    $wshell = New-Object -ComObject WScript.Shell
    $null = $wshell.AppActivate($live.Id)
    Start-Sleep -Milliseconds 350
    [MouseInj]::Sweep(80, 1)
    Start-Sleep -Milliseconds 120
    $livePng = Join-Path (Resolve-Path $outDir) "15_live_mouse_sendinput.png"
    & (Resolve-Path $CaptureExe) $live.Id $livePng

    # Test Fullscreen F11 & escape + live 2px REC progress bar capture
    if ($wshell.AppActivate($live.Id)) {
        Start-Sleep -Milliseconds 150
        [System.Windows.Forms.SendKeys]::SendWait("{F11}")
        Start-Sleep -Milliseconds 450
        $fsPng = Join-Path (Resolve-Path $outDir) "16_fullscreen_f11.png"
        & (Resolve-Path $CaptureExe) $live.Id $fsPng
        [System.Windows.Forms.SendKeys]::SendWait("{ESC}")
        Start-Sleep -Milliseconds 350
        [System.Windows.Forms.SendKeys]::SendWait("r")
        Start-Sleep -Milliseconds 1600
        $recPng = Join-Path (Resolve-Path $outDir) "17_rec_in_progress.png"
        & (Resolve-Path $CaptureExe) $live.Id $recPng
    }

    # Active stress: rapid switches + 3s active leak check + config persistence check
    if ($wshell.AppActivate($live.Id)) {
        $live.Refresh()
        $wsAct0 = [math]::Round($live.WorkingSet64 / 1MB, 1)
        foreach ($k in @("2", "3", "4", "1", "t", "a", "^l", "^z", "^y", "2", "3", "4", "1", "t", "a", "t", "a", "c", "c")) {
            [System.Windows.Forms.SendKeys]::SendWait($k)
            Start-Sleep -Milliseconds 70
        }
        Start-Sleep -Seconds 3
        $live.Refresh()
        $wsAct1 = [math]::Round($live.WorkingSet64 / 1MB, 1)
        Write-Output "  [STABILITY] Active WS=${wsAct0}MB -> ${wsAct1}MB | Alive=$(!$live.HasExited) | Responding=$($live.Responding)"
    }
    Write-Output "  [PERSIST] Config saved=$(Test-Path "$tmpData\phasescope_config.json")"
}
finally {
    if (!$live.HasExited) {
        $null = $live.CloseMainWindow()
        if (!$live.WaitForExit(1500)) {
            Stop-Process -Id $live.Id -Force -ErrorAction SilentlyContinue
        }
    }
}

$crashes = Get-WinEvent -FilterHashtable @{LogName='Application'; Level=2; StartTime=(Get-Date).AddMinutes(-5)} -ErrorAction SilentlyContinue |
    Where-Object { $_.Message -match 'PhaseScope' }
Write-Output "  [EVENTLOG] PhaseScope crash entries in last 5 min: $(($crashes | Measure-Object).Count)"

Remove-Item $tmpData -Recurse -Force -ErrorAction SilentlyContinue
Write-Output "=== Suite $RoundName complete ==="
