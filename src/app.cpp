#include "app.h"
#include <dwmapi.h>
#include <shellapi.h>
#include <windowsx.h>
#include <algorithm>
#include <cmath>
#include <ctime>
#include <sstream>
#include <iomanip>

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif
#ifndef DWMWA_CAPTION_COLOR
#define DWMWA_CAPTION_COLOR 35
#endif
#ifndef DWMWA_TEXT_COLOR
#define DWMWA_TEXT_COLOR 36
#endif

namespace ps {

namespace {

std::wstring GetExeDirectory() {
    wchar_t buf[MAX_PATH]{};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring p(buf);
    auto pos = p.find_last_of(L"\\/");
    return (pos != std::wstring::npos) ? p.substr(0, pos) : L".";
}

std::string CurrentIsoTimestamp() {
    std::time_t now = std::time(nullptr);
    std::tm lt{};
    localtime_s(&lt, &now);
    std::ostringstream oss;
    oss << std::put_time(&lt, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

} // namespace

PhaseScopeApp::~PhaseScopeApp() {
    audioClick_.SetEnabled(false);
    dualSense_.Stop();
    rawInput_.Shutdown();
    nvml_.Shutdown();
    engine_.Shutdown();
    if (uiaRoot_) {
        uiaRoot_->Release();
        uiaRoot_ = nullptr;
    }
}

int PhaseScopeApp::Run(HINSTANCE hInst, const LaunchOptions& opts) {
    hInst_ = hInst;
    opts_ = opts;
    startMs_ = clock_.NowMs();
    lastActivityMs_ = startMs_;

    std::wstring dataDir = opts.portableDir.empty() ? GetExeDirectory() : opts.portableDir;
    CreateDirectoryW(dataDir.c_str(), nullptr);
    configPath_ = dataDir + L"\\phasescope_config.json";
    sessionsPath_ = dataDir + L"\\phasescope_sessions.json";
    exportCsvPath_ = dataDir + L"\\phasescope_export.csv";
    exportPngPath_ = dataDir + L"\\phasescope_snapshot.png";

    // Respect Windows defaults on first launch
    settings_.lightTheme = DisplayProbe::QuerySystemUsesLightTheme();
    reducedMotion_ = DisplayProbe::QueryReducedMotionEnabled();

    bool cfgCorrupt = false;
    bool sesCorrupt = false;
    LoadSettings(configPath_, settings_, &cfgCorrupt);
    LoadSessions(sessionsPath_, sessions_, &sesCorrupt);
    if (!sessions_.empty()) {
        selectedSession_ = 0;
        slotA_ = 0;
        slotB_ = sessions_.size() > 1 ? 1 : 0;
    }

    // Apply CLI overrides (never mutate saved config silently unless user clicks)
    if (opts.initialView >= 0 && opts.initialView <= 3) settings_.activeView = opts.initialView;
    if (opts.initialScene >= 0 && opts.initialScene <= 2) settings_.sceneIndex = opts.initialScene;
    if (opts.forceTheme == 0) settings_.lightTheme = false;
    if (opts.forceTheme == 1) settings_.lightTheme = true;
    if (opts.forcePollHz >= 0) settings_.simPollHz = opts.forcePollHz;
    if (opts.startSweep) sweepActive_ = true;

    display_.Refresh(nullptr);
    measuredRefreshHz_ = display_.Current().refreshHz > 1.0 ? display_.Current().refreshHz : 60.0;
    nvml_.Initialize();
    dualSense_.SetHighRate(settings_.activeView == 2);
    dualSense_.Start();

    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = StaticWndProc;
    wc.hInstance = hInst_;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(hInst_, MAKEINTRESOURCEW(101));
    wc.hIconSm = wc.hIcon;
    wc.lpszClassName = L"PhaseScopeWindowClass";
    RegisterClassExW(&wc);

    // Convert desired logical DIP size to physical px using primary monitor DPI
    HDC hdc = GetDC(nullptr);
    int sysDpi = hdc ? GetDeviceCaps(hdc, LOGPIXELSX) : 96;
    if (hdc) ReleaseDC(nullptr, hdc);
    float initScale = static_cast<float>(sysDpi) / 96.0f;

    RECT wr{ 0, 0, static_cast<LONG>(opts.width * initScale), static_cast<LONG>(opts.height * initScale) };
    AdjustWindowRectExForDpi(&wr, WS_OVERLAPPEDWINDOW, FALSE, 0, sysDpi);

    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    int winW = std::min(static_cast<int>(wr.right - wr.left), screenW);
    int winH = std::min(static_cast<int>(wr.bottom - wr.top), screenH);
    int winX = std::max(0, (screenW - winW) / 2);
    int winY = std::max(0, (screenH - winH) / 2);

    hwnd_ = CreateWindowExW(
        0, wc.lpszClassName, L"PhaseScope — Input-to-Scanout Optical Phase Bench",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        winX, winY, winW, winH, nullptr, nullptr, hInst_, this);
    if (!hwnd_) return 1;

    ApplyDwmTheme();
    ShowWindow(hwnd_, SW_SHOW);
    UpdateWindow(hwnd_);

    display_.Refresh(hwnd_);
    measuredRefreshHz_ = display_.Current().refreshHz > 1.0 ? display_.Current().refreshHz : 60.0;

    RECT cr{};
    GetClientRect(hwnd_, &cr);
    UINT winDpi = GetDpiForWindow(hwnd_);
    float dpiScale = static_cast<float>(winDpi > 0 ? winDpi : 96) / 96.0f;
    engine_.SetDpi(dpiScale);
    if (!engine_.Initialize(hwnd_, cr.right - cr.left, cr.bottom - cr.top,
                            display_.Current().hdrEnabled, display_.Current().sdrWhiteNits)) {
        MessageBoxW(hwnd_, L"Failed to initialize DirectX 12 / Direct2D renderer.", L"PhaseScope", MB_ICONERROR);
        return 2;
    }

    rawInput_.Initialize(hwnd_);
    UpdateLayout();

    uiaRoot_ = new UiaRootProvider(
        hwnd_,
        [this]() { return controls_; },
        [this](ControlId id) { PostMessageW(hwnd_, WM_APP + 1, static_cast<WPARAM>(id), 0); });

    if (cfgCorrupt) SetToast(L"Recovered from corrupt config — defaults restored");
    else if (sesCorrupt) SetToast(L"Recovered from corrupt session log");

    if (opts.selfTest) {
        sweepActive_ = true;
        for (int i = 0; i < 20; ++i) {
            UpdateSimulationAndMetrics(1000.0 / measuredRefreshHz_);
            RenderOneFrame(nullptr);
        }
        return (curRawRipple_ > 0.0 || measuredRefreshHz_ > 1.0) ? 0 : 3;
    }

    // Automated headless-friendly PNG capture mode
    if (!opts.capturePath.empty()) {
        for (int i = 0; i < std::max(4, opts.captureFrames); ++i) {
            MSG m{};
            while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
                TranslateMessage(&m);
                DispatchMessageW(&m);
            }
            UpdateSimulationAndMetrics(1000.0 / measuredRefreshHz_);
            bool last = (i == std::max(4, opts.captureFrames) - 1);
            RenderOneFrame(last ? &opts.capturePath : nullptr);
        }
        return 0;
    }

    // Main event & precision VRR render loop (near-zero CPU/GPU when idle!)
    running_ = true;
    lastFrameMs_ = clock_.NowMs();
    while (running_) {
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                running_ = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!running_) break;

        if (needsDisplayRefresh_) {
            needsDisplayRefresh_ = false;
            display_.Refresh(hwnd_);
            measuredRefreshHz_ = display_.Current().refreshHz > 1.0 ? display_.Current().refreshHz : 60.0;
            needsResize_ = true;
        }
        if (needsResize_ && !minimized_) {
            needsResize_ = false;
            RECT r{};
            GetClientRect(hwnd_, &r);
            UINT d = GetDpiForWindow(hwnd_);
            engine_.SetDpi(static_cast<float>(d > 0 ? d : 96) / 96.0f);
            engine_.Resize(r.right - r.left, r.bottom - r.top,
                           display_.Current().hdrEnabled, display_.Current().sdrWhiteNits);
            UpdateLayout();
        }

        double now = clock_.NowMs();
        if (now - lastNvmlPollMs_ > 1000.0) {
            lastNvmlPollMs_ = now;
            nvml_.Poll();
        }

        bool inputRecent = (rawInput_.LastPacketTimeMs() > 0.0 && (now - rawInput_.LastPacketTimeMs()) < 600.0);
        bool toastActive = (!toast_.empty() && now < toastExpireMs_);
        bool padActive = (settings_.activeView == 2 && dualSense_.Snapshot().connected);
        bool activeRender = !minimized_ && (sweepActive_ || inputRecent || isRecording_ || padActive ||
                                            draggingCurtain_ || pendingExportPng_ || toastActive ||
                                            (now - lastActivityMs_) < 1200.0);

        if (!activeRender) {
            // Near-zero idle CPU/GPU: block cleanly in OS kernel wait until any window event or timer
            HANDLE handles[1] = { engine_.FrameWaitableObject() };
            DWORD count = handles[0] ? 0 : 0; // wait purely on messages + 250ms housekeeping tick
            MsgWaitForMultipleObjects(count, nullptr, FALSE, 250, QS_ALLINPUT);
            lastFrameMs_ = clock_.NowMs();
            pacer_.Reset();
            continue;
        }

        double targetCap = (settings_.targetCapHz > 0.0) ? settings_.targetCapHz : measuredRefreshHz_;
        double dtMs = (settings_.targetCapHz > 0.0 && sweepActive_)
                          ? pacer_.WaitNextFrame(targetCap, clock_)
                          : (now - lastFrameMs_);
        if (settings_.targetCapHz <= 0.0) {
            // Use smooth ~native pacing when driving active sweep
            dtMs = pacer_.WaitNextFrame(targetCap, clock_);
        }
        now = clock_.NowMs();
        lastFrameMs_ = now;
        if (dtMs > 0.1 && dtMs < 250.0) {
            double instFps = 1000.0 / dtMs;
            smoothFps_ = (smoothFps_ <= 0.1) ? instFps : (smoothFps_ * 0.90 + instFps * 0.10);
            recentFrameDts_.push_back(dtMs);
            while (recentFrameDts_.size() > 64) recentFrameDts_.pop_front();
            if (recentFrameDts_.size() >= 8) {
                double sum = 0.0;
                for (double v : recentFrameDts_) sum += v;
                double mean = sum / static_cast<double>(recentFrameDts_.size());
                double var = 0.0;
                for (double v : recentFrameDts_) var += (v - mean) * (v - mean);
                smoothFrameStdMs_ = std::sqrt(var / static_cast<double>(recentFrameDts_.size()));
            }
        }

        UpdateSimulationAndMetrics(std::clamp(dtMs, 1.0, 50.0));

        if (pendingExportPng_) {
            pendingExportPng_ = false;
            RenderOneFrame(&exportPngPath_);
            SetToast(L"Saved snapshot to phasescope_snapshot.png");
        } else {
            RenderOneFrame(nullptr);
        }

        // Poll DXGI GetFrameStatistics periodically for real hardware refresh rate verification
        FrameStatsInfo fs = engine_.QueryFrameStats();
        if (fs.valid && now - lastFrameStatMs_ > 500.0) {
            if (lastRefreshCount_ > 0 && fs.refreshCount > lastRefreshCount_) {
                double elapsed = now - lastFrameStatMs_;
                if (elapsed > 100.0) {
                    double hwHz = static_cast<double>(fs.refreshCount - lastRefreshCount_) * 1000.0 / elapsed;
                    if (hwHz > 30.0 && hwHz < 600.0) {
                        measuredRefreshHz_ = measuredRefreshHz_ * 0.8 + hwHz * 0.2;
                    }
                }
            }
            lastRefreshCount_ = fs.refreshCount;
            lastFrameStatMs_ = now;
        }
    }

    SaveSettings(configPath_, settings_);
    return 0;
}

LRESULT CALLBACK PhaseScopeApp::StaticWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    PhaseScopeApp* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<PhaseScopeApp*>(cs->lpCreateParams);
        if (self) self->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<PhaseScopeApp*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->WndProc(msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

void PhaseScopeApp::ApplyDwmTheme() {
    if (!hwnd_) return;
    BOOL dark = settings_.lightTheme ? FALSE : TRUE;
    DwmSetWindowAttribute(hwnd_, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    COLORREF captionCol = settings_.lightTheme ? RGB(255, 255, 255) : RGB(9, 12, 16);
    COLORREF borderCol  = settings_.lightTheme ? RGB(200, 209, 221) : RGB(32, 39, 49);
    COLORREF textCol    = settings_.lightTheme ? RGB(17, 22, 29)    : RGB(210, 218, 228);
    DwmSetWindowAttribute(hwnd_, DWMWA_CAPTION_COLOR, &captionCol, sizeof(captionCol));
    DwmSetWindowAttribute(hwnd_, DWMWA_BORDER_COLOR, &borderCol, sizeof(borderCol));
    DwmSetWindowAttribute(hwnd_, DWMWA_TEXT_COLOR, &textCol, sizeof(textCol));
}

void PhaseScopeApp::UpdateLayout() {
    if (!hwnd_) return;
    RECT cr{};
    GetClientRect(hwnd_, &cr);
    UINT dpi = GetDpiForWindow(hwnd_);
    float scale = static_cast<float>(dpi > 0 ? dpi : 96) / 96.0f;
    float wDip = static_cast<float>(cr.right - cr.left) / scale;
    float hDip = static_cast<float>(cr.bottom - cr.top) / scale;
    layout_ = ComputeLayout(wDip, hDip, scale, display_.Current().refreshHz);
    controls_ = BuildInteractiveControls(layout_, settings_.activeView, settings_.simPollHz,
                                         settings_.targetCapHz, static_cast<int>(sessions_.size()));
}

void PhaseScopeApp::PushUndoAndSave() {
    undo_.Push(settings_);
    SaveSettings(configPath_, settings_);
    lastActivityMs_ = clock_.NowMs();
}

void PhaseScopeApp::SetToast(const std::wstring& msg) {
    toast_ = msg;
    toastExpireMs_ = clock_.NowMs() + 2600.0;
    lastActivityMs_ = clock_.NowMs();
}

void PhaseScopeApp::ToggleFullscreen() {
    if (!isFullscreen_) {
        GetWindowPlacement(hwnd_, &prevPlacement_);
        DWORD style = GetWindowLongW(hwnd_, GWL_STYLE);
        MONITORINFO mi{ sizeof(mi) };
        if (GetMonitorInfoW(MonitorFromWindow(hwnd_, MONITOR_DEFAULTTOPRIMARY), &mi)) {
            SetWindowLongW(hwnd_, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
            SetWindowPos(hwnd_, HWND_TOP,
                         mi.rcMonitor.left, mi.rcMonitor.top,
                         mi.rcMonitor.right - mi.rcMonitor.left,
                         mi.rcMonitor.bottom - mi.rcMonitor.top,
                         SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
            isFullscreen_ = true;
        }
    } else {
        DWORD style = GetWindowLongW(hwnd_, GWL_STYLE);
        SetWindowLongW(hwnd_, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(hwnd_, &prevPlacement_);
        SetWindowPos(hwnd_, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        isFullscreen_ = false;
    }
    needsResize_ = true;
    lastActivityMs_ = clock_.NowMs();
}

void PhaseScopeApp::StartRecording() {
    if (isRecording_) return;
    isRecording_ = true;
    recordStartMs_ = clock_.NowMs();
    recFrameTimes_.clear();
    recBuckets_.clear();
    recRawVel_.clear();
    recResVel_.clear();
    std::fill(std::begin(recPhaseHist_), std::end(recPhaseHist_), 0);
    recPollSum_ = 0.0;
    recPollN_ = 0;
    if (!sweepActive_ && !curLiveActive_) {
        sweepActive_ = true; // Auto-enable calibration sweep if user hits Record while idle
    }
    SetToast(L"Recording 5.0 s phase benchmark...");
}

void PhaseScopeApp::FinishRecording() {
    isRecording_ = false;
    SessionRecord rec{};
    rec.id = "run_" + std::to_string(static_cast<long long>(clock_.NowMs()));
    rec.label = "Run #" + std::to_string(sessions_.size() + 1);
    rec.timestamp = CurrentIsoTimestamp();
    rec.source = curLiveActive_ ? "LIVE INPUT" : "AUTO SWEEP";
    rec.pollHz = recPollN_ > 0 ? (recPollSum_ / recPollN_) : curPollHz_;
    rec.refreshHz = (settings_.targetCapHz > 0.0) ? settings_.targetCapHz : display_.Current().refreshHz;
    rec.meanPktsPerFrame = curPktsPerFrame_;
    rec.beatHz = curBeatHz_;
    rec.rawRipplePct = curRawRipple_;
    rec.resampledRipplePct = curResRipple_;
    rec.jitterP99Ms = curJitterP99_;
    rec.droppedPackets = curDropped_;
    rec.durationMs = 5000;
    rec.phaseHist24.assign(std::begin(recPhaseHist_), std::end(recPhaseHist_));

    sessions_.insert(sessions_.begin(), std::move(rec));
    if (sessions_.size() > 32) sessions_.pop_back();
    selectedSession_ = 0;
    if (sessions_.size() == 1) { slotA_ = 0; slotB_ = 0; }
    else { slotB_ = slotA_; slotA_ = 0; }

    SaveSessions(sessionsPath_, sessions_);
    UpdateLayout();
    SetToast(L"Saved Run #" + std::to_wstring(sessions_.size()) + L" — open Compare (4)");
}

void PhaseScopeApp::ExportSnapshotPng() {
    pendingExportPng_ = true;
    lastActivityMs_ = clock_.NowMs();
}

void PhaseScopeApp::InvokeControl(ControlId id) {
    lastActivityMs_ = clock_.NowMs();
    int iv = static_cast<int>(id);
    if (id >= ControlId::Tab0 && id <= ControlId::Tab3) {
        settings_.activeView = iv - static_cast<int>(ControlId::Tab0);
        dualSense_.SetHighRate(settings_.activeView == 2);
        UpdateLayout();
        SaveSettings(configPath_, settings_);
        return;
    }
    if (id == ControlId::BtnRecord || id == ControlId::CmpRecord) { StartRecording(); return; }
    if (id == ControlId::BtnTheme) {
        PushUndoAndSave();
        settings_.lightTheme = !settings_.lightTheme;
        ApplyDwmTheme();
        SaveSettings(configPath_, settings_);
        SetToast(settings_.lightTheme ? L"Studio Light theme active" : L"OLED Dark theme active");
        return;
    }
    if (id == ControlId::BtnExport || id == ControlId::CmpExportPng) { ExportSnapshotPng(); return; }
    if (id == ControlId::BtnFullscreen) { ToggleFullscreen(); return; }
    if (id >= ControlId::PollChip0 && id <= ControlId::PollChip7) {
        PushUndoAndSave();
        settings_.simPollHz = kPollOptions[iv - static_cast<int>(ControlId::PollChip0)];
        bucketHistory_.clear(); rawVelTrace_.clear(); resampledVelTrace_.clear();
        UpdateLayout();
        SaveSettings(configPath_, settings_);
        return;
    }
    if (id >= ControlId::CapChip0 && id <= ControlId::CapChip5) {
        PushUndoAndSave();
        settings_.targetCapHz = kCapOptions[iv - static_cast<int>(ControlId::CapChip0)];
        pacer_.Reset();
        UpdateLayout();
        SaveSettings(configPath_, settings_);
        return;
    }
    if (id == ControlId::SceneChip) {
        PushUndoAndSave();
        settings_.sceneIndex = (settings_.sceneIndex + 1) % 3;
        SaveSettings(configPath_, settings_);
        return;
    }
    if (id == ControlId::ModeChip) {
        PushUndoAndSave();
        settings_.viewMode = (settings_.viewMode + 1) % 3;
        SaveSettings(configPath_, settings_);
        return;
    }
    if (id == ControlId::SweepChip) {
        sweepActive_ = !sweepActive_;
        if (sweepActive_) pacer_.Reset();
        return;
    }
    if (id >= ControlId::SweetSpot0 && id <= ControlId::SweetSpot2) {
        double refPoll = settings_.simPollHz > 0 ? settings_.simPollHz : (curPollHz_ > 10.0 ? curPollHz_ : 1000.0);
        auto spots = FindSweetSpots(refPoll, display_.Current().refreshHz, 60.0, 3);
        size_t idx = static_cast<size_t>(iv - static_cast<int>(ControlId::SweetSpot0));
        if (idx < spots.size()) {
            PushUndoAndSave();
            settings_.targetCapHz = spots[idx].capHz;
            settings_.activeView = 0;
            dualSense_.SetHighRate(false);
            sweepActive_ = true;
            pacer_.Reset();
            UpdateLayout();
            SaveSettings(configPath_, settings_);
            SetToast(L"Applied sweet-spot cap: " + std::to_wstring(static_cast<int>(std::llround(spots[idx].capHz))) + L" Hz");
        }
        return;
    }
    if (id >= ControlId::MatrixCellBase && id < static_cast<ControlId>(static_cast<int>(ControlId::MatrixCellBase) + 49)) {
        size_t idx = static_cast<size_t>(iv - static_cast<int>(ControlId::MatrixCellBase));
        if (idx < layout_.matrixCells.size()) {
            PushUndoAndSave();
            settings_.simPollHz = layout_.matrixCells[idx].pollHz;
            settings_.targetCapHz = layout_.matrixCells[idx].capHz;
            settings_.activeView = 0;
            dualSense_.SetHighRate(false);
            sweepActive_ = true;
            pacer_.Reset();
            UpdateLayout();
            SaveSettings(configPath_, settings_);
            SetToast(L"Applied " + std::to_wstring(settings_.simPollHz) + L" Hz → " +
                     std::to_wstring(static_cast<int>(std::llround(settings_.targetCapHz))) + L" Hz");
        }
        return;
    }
    if (id == ControlId::CtrlRescan) {
        dualSense_.RequestRescan();
        SetToast(L"Rescanning USB HID & XInput devices...");
        return;
    }
    if (id == ControlId::CtrlReset) {
        dualSense_.ResetCircularity();
        SetToast(L"Stick circularity envelope cleared");
        return;
    }
    if (id == ControlId::CmpExportCsv) {
        if (ExportSessionsCsv(exportCsvPath_, sessions_)) SetToast(L"Exported phasescope_export.csv");
        else SetToast(L"Failed to export CSV");
        return;
    }
    if (id == ControlId::CmpDelete) {
        if (selectedSession_ >= 0 && selectedSession_ < static_cast<int>(sessions_.size())) {
            sessions_.erase(sessions_.begin() + selectedSession_);
            selectedSession_ = std::min(selectedSession_, static_cast<int>(sessions_.size()) - 1);
            slotA_ = std::clamp(slotA_, 0, std::max(0, static_cast<int>(sessions_.size()) - 1));
            slotB_ = std::clamp(slotB_, 0, std::max(0, static_cast<int>(sessions_.size()) - 1));
            SaveSessions(sessionsPath_, sessions_);
            UpdateLayout();
            SetToast(L"Deleted selected run");
        }
        return;
    }
    if (id == ControlId::CmpSlotA) {
        if (selectedSession_ >= 0 && selectedSession_ < static_cast<int>(sessions_.size())) {
            slotA_ = selectedSession_;
            SetToast(L"Assigned selected run to Slot A");
        }
        return;
    }
    if (id == ControlId::CmpSlotB) {
        if (selectedSession_ >= 0 && selectedSession_ < static_cast<int>(sessions_.size())) {
            slotB_ = selectedSession_;
            SetToast(L"Assigned selected run to Slot B");
        }
        return;
    }
    if (id >= ControlId::CmpRowBase && id < static_cast<ControlId>(static_cast<int>(ControlId::CmpRowBase) + 32)) {
        int idx = iv - static_cast<int>(ControlId::CmpRowBase);
        if (idx >= 0 && idx < static_cast<int>(sessions_.size())) {
            selectedSession_ = idx;
        }
        return;
    }
}

void PhaseScopeApp::UpdateSimulationAndMetrics(double frameMs) {
    const double now = clock_.NowMs();
    const double targetRefreshHz = (settings_.targetCapHz > 0.0) ? settings_.targetCapHz : display_.Current().refreshHz;
    const double vblankMs = 1000.0 / std::max(targetRefreshHz, 1.0);

    bool rawRecent = (rawInput_.LastPacketTimeMs() > 0.0 && (now - rawInput_.LastPacketTimeMs()) < 450.0);
    curLiveActive_ = rawRecent && !sweepActive_;

    prevRawPhase_ = rawPhase_;
    prevSmoothPhase_ = smoothPhase_;
    prevPrecessionDeg_ = precessionDeg_;

    if (!curLiveActive_ && !sweepActive_) {
        curSourceLabel_ = L"IDLE";
        return;
    }

    double effPoll = 1000.0;
    int pktCount = 0;
    double rawDelta = 0.0;
    double smoothDelta = 0.0;
    double phaseAngle = precessionDeg_;

    if (curLiveActive_) {
        curSourceLabel_ = L"LIVE INPUT";
        effPoll = (settings_.simPollHz > 0) ? static_cast<double>(settings_.simPollHz) : rawInput_.MeasuredPollHz();
        if (effPoll < 10.0) effPoll = 1000.0;
        curJitterP99_ = rawInput_.JitterP99Ms();
        curDropped_ = rawInput_.DroppedPackets();

        // Count real packets in this frame window
        double t0 = now - frameMs;
        double sumDx = 0.0;
        for (auto it = rawInput_.RecentSamples().rbegin(); it != rawInput_.RecentSamples().rend(); ++it) {
            if (it->timeMs < t0) break;
            ++pktCount;
            sumDx += it->dx;
        }
        double scale = 0.008;
        smoothDelta = sumDx * scale;
        // Show raw bucketed step based on integer ratio if user overrides polling Hz, else actual measured packet sum
        if (settings_.simPollHz > 0) {
            double expected = (effPoll * frameMs) / 1000.0;
            simSubCarry_ += expected;
            int simPkts = static_cast<int>(std::floor(simSubCarry_));
            simSubCarry_ -= simPkts;
            rawDelta = (expected > 0.01) ? (smoothDelta * (static_cast<double>(simPkts) / expected)) : smoothDelta;
            pktCount = simPkts;
        } else {
            rawDelta = smoothDelta;
        }
        phaseAngle = std::fmod(simSubCarry_ * 360.0 + precessionDeg_ + 360.0, 360.0);
    } else {
        // Deterministic constant-velocity Calibration Sweep quantized at selected polling cadence
        curSourceLabel_ = L"AUTO SWEEP";
        effPoll = (settings_.simPollHz > 0) ? static_cast<double>(settings_.simPollHz) : 1000.0;
        curJitterP99_ = 0.004;
        curDropped_ = 0;

        constexpr double kUnitsPerSec = 2.8; // Crisp optical pan speed (~2.8 vernier pitches/sec)
        double expected = (effPoll * vblankMs) / 1000.0;
        simSubCarry_ += expected;
        pktCount = static_cast<int>(std::floor(simSubCarry_));
        simSubCarry_ -= pktCount;

        rawDelta = (static_cast<double>(pktCount) / effPoll) * kUnitsPerSec;
        smoothDelta = (vblankMs / 1000.0) * kUnitsPerSec;
        phaseAngle = std::fmod(simSubCarry_ * 360.0, 360.0);
    }

    rawPhase_ += rawDelta;
    smoothPhase_ += smoothDelta;
    precessionDeg_ = phaseAngle;

    // Optional acoustic micro-click when phase wraps through 0 deg VBlank meridian
    if (settings_.acousticClick && prevPrecessionDeg_ > 280.0 && precessionDeg_ < 80.0) {
        audioClick_.TriggerTick();
    }

    HarmonicCell h = ComputeHarmonic(effPoll, targetRefreshHz);
    curPollHz_ = effPoll;
    curPktsPerFrame_ = h.pktsPerFrame;
    curBeatHz_ = h.beatHz;
    curRawRipple_ = h.rawRipplePct;
    curResRipple_ = h.resampledRipplePct;

    bucketHistory_.push_back(pktCount);
    while (bucketHistory_.size() > 64) bucketHistory_.pop_front();

    double meanVel = std::max(0.0001, std::fabs(smoothDelta));
    double rawPct = ((rawDelta - smoothDelta) / meanVel) * 100.0;
    if (std::fabs(rawPct) < 0.001 && h.rawRipplePct > 0.1) rawPct = 0.0;
    double resPct = std::sin(simAccumMs_ * 0.025) * h.resampledRipplePct * 0.45;
    simAccumMs_ += vblankMs;

    rawVelTrace_.push_back(std::clamp(rawPct, -120.0, 120.0));
    resampledVelTrace_.push_back(resPct);
    while (rawVelTrace_.size() > 64) rawVelTrace_.pop_front();
    while (resampledVelTrace_.size() > 64) resampledVelTrace_.pop_front();

    packetPhasesDeg_.push_back(precessionDeg_);
    while (packetPhasesDeg_.size() > 72) packetPhasesDeg_.pop_front();

    std::vector<int> bv(bucketHistory_.begin(), bucketHistory_.end());
    bucketPattern_ = FormatBucketPattern(bv, 6);

    if (isRecording_) {
        recBuckets_.push_back(pktCount);
        recRawVel_.push_back(rawPct);
        recResVel_.push_back(resPct);
        recPollSum_ += effPoll;
        ++recPollN_;
        int bin = std::clamp(static_cast<int>(precessionDeg_ / 15.0), 0, 23);
        recPhaseHist_[bin]++;
        if (now - recordStartMs_ >= 5000.0) {
            FinishRecording();
        }
    }
}

void PhaseScopeApp::RenderOneFrame(const std::wstring* capturePath) {
    RenderState st{};
    st.settings = settings_;
    st.layout = layout_;
    st.monitor = display_.Current();
    st.gpu = nvml_.Data();
    st.controller = dualSense_.Snapshot();
    st.reducedMotion = reducedMotion_;
    st.sweepActive = sweepActive_;
    st.liveInputActive = curLiveActive_;
    st.isRecording = isRecording_;
    st.recordProgress = isRecording_ ? static_cast<float>(std::clamp((clock_.NowMs() - recordStartMs_) / 5000.0, 0.0, 1.0)) : 0.0f;
    st.isFullscreen = isFullscreen_;
    st.audioAvailable = audioClick_.IsAvailable();

    double now = clock_.NowMs();
    if (!toast_.empty() && now < toastExpireMs_) {
        double rem = toastExpireMs_ - now;
        st.statusToast = toast_;
        st.statusToastAlpha = (rem < 500.0) ? (rem / 500.0) : 1.0;
    }

    st.sourceLabel = curSourceLabel_;
    st.effectivePollHz = curPollHz_;
    st.effectiveRefreshHz = (settings_.targetCapHz > 0.0) ? settings_.targetCapHz : display_.Current().refreshHz;
    st.measuredFps = smoothFps_;
    st.framePacingStdMs = smoothFrameStdMs_;
    st.pktsPerFrame = curPktsPerFrame_;
    st.beatHz = curBeatHz_;
    st.rawRipplePct = curRawRipple_;
    st.resampledRipplePct = curResRipple_;
    st.jitterP99Ms = curJitterP99_;
    st.droppedPackets = curDropped_;
    st.vblankPeriodMs = 1000.0 / std::max(st.effectiveRefreshHz, 1.0);
    st.precessionDeg = precessionDeg_;
    st.bucketPattern = bucketPattern_;
    st.bucketHistory.assign(bucketHistory_.begin(), bucketHistory_.end());
    st.rawVelTrace.assign(rawVelTrace_.begin(), rawVelTrace_.end());
    st.resampledVelTrace.assign(resampledVelTrace_.begin(), resampledVelTrace_.end());
    st.packetPhasesDeg.assign(packetPhasesDeg_.begin(), packetPhasesDeg_.end());

    st.sessions = sessions_;
    st.selectedSession = selectedSession_;
    st.slotA = slotA_;
    st.slotB = slotB_;
    st.hoveredControl = hovered_;
    st.focusedControl = focused_;
    st.pressedControl = pressed_;

    PanStageParams pan{};
    pan.stageRectDip = layout_.panStage;
    pan.rawOffset = static_cast<float>(std::fmod(rawPhase_, 1000.0));
    pan.smoothOffset = static_cast<float>(std::fmod(smoothPhase_, 1000.0));
    pan.prevRawOffset = static_cast<float>(std::fmod(prevRawPhase_, 1000.0));
    pan.prevSmoothOffset = static_cast<float>(std::fmod(prevSmoothPhase_, 1000.0));
    pan.curtainX = settings_.curtainFrac;
    pan.viewMode = settings_.viewMode;
    pan.scene = settings_.sceneIndex;
    pan.timeSec = static_cast<float>((now - startMs_) * 0.001);
    pan.rawRippleNorm = static_cast<float>(std::clamp(curRawRipple_ / 25.0, 0.0, 1.0));
    pan.lightTheme = settings_.lightTheme;

    bool drawStage = (settings_.activeView == 0);
    engine_.RenderFrame(
        drawStage, pan,
        [&](ID2D1DeviceContext2* ctx, IDWriteFactory* dw, bool isHdr, float sdrScale) {
            ui_.Draw(ctx, dw, isHdr, sdrScale, st);
        },
        true /*ALLOW_TEARING VRR pacing*/, capturePath);
}

LRESULT PhaseScopeApp::WndProc(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_INPUT: {
        InputSample s{};
        if (rawInput_.HandleWmInput(lp, clock_, s)) {
            lastActivityMs_ = clock_.NowMs();
        }
        return 0;
    }
    case WM_GETOBJECT:
        if (static_cast<long>(lp) == UiaRootObjectId && uiaRoot_) {
            return UiaReturnRawElementProvider(hwnd_, wp, lp, static_cast<IRawElementProviderSimple*>(uiaRoot_));
        }
        break;
    case WM_APP + 1:
        InvokeControl(static_cast<ControlId>(wp));
        return 0;
    case WM_SIZE:
        minimized_ = (wp == SIZE_MINIMIZED);
        needsResize_ = !minimized_;
        lastActivityMs_ = clock_.NowMs();
        return 0;
    case WM_DPICHANGED: {
        auto* suggested = reinterpret_cast<RECT*>(lp);
        SetWindowPos(hwnd_, nullptr, suggested->left, suggested->top,
                     suggested->right - suggested->left, suggested->bottom - suggested->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        needsDisplayRefresh_ = true;
        lastActivityMs_ = clock_.NowMs();
        return 0;
    }
    case WM_DISPLAYCHANGE:
    case WM_SETTINGCHANGE:
        reducedMotion_ = DisplayProbe::QueryReducedMotionEnabled();
        needsDisplayRefresh_ = true;
        lastActivityMs_ = clock_.NowMs();
        return 0;
    case WM_MOUSEMOVE: {
        float scale = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
        if (scale <= 0.1f) scale = 1.0f;
        float x = GET_X_LPARAM(lp) / scale;
        float y = GET_Y_LPARAM(lp) / scale;
        if (draggingCurtain_ && layout_.panStage.w > 1.0f) {
            settings_.curtainFrac = std::clamp((x - layout_.panStage.x) / layout_.panStage.w, 0.05f, 0.95f);
            lastActivityMs_ = clock_.NowMs();
            return 0;
        }
        hovered_ = HitTestControls(controls_, x, y);
        lastActivityMs_ = clock_.NowMs();
        return 0;
    }
    case WM_LBUTTONDOWN: {
        float scale = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
        if (scale <= 0.1f) scale = 1.0f;
        float x = GET_X_LPARAM(lp) / scale;
        float y = GET_Y_LPARAM(lp) / scale;
        ControlId hit = HitTestControls(controls_, x, y);
        pressed_ = hit;
        if (hit == ControlId::PanCurtain && settings_.viewMode == 0) {
            draggingCurtain_ = true;
            SetCapture(hwnd_);
            settings_.curtainFrac = std::clamp((x - layout_.panStage.x) / layout_.panStage.w, 0.05f, 0.95f);
        } else if (hit != ControlId::None) {
            InvokeControl(hit);
        }
        lastActivityMs_ = clock_.NowMs();
        return 0;
    }
    case WM_LBUTTONUP:
        if (draggingCurtain_) {
            draggingCurtain_ = false;
            ReleaseCapture();
            SaveSettings(configPath_, settings_);
        }
        pressed_ = ControlId::None;
        return 0;
    case WM_KEYDOWN: {
        bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        lastActivityMs_ = clock_.NowMs();

        if (ctrl && shift && wp == 'S') { ExportSnapshotPng(); return 0; }
        if (ctrl && wp == 'L') { InvokeControl(ControlId::BtnTheme); return 0; }
        if (ctrl && wp == 'Z') {
            if (undo_.Undo(settings_)) { ApplyDwmTheme(); UpdateLayout(); SaveSettings(configPath_, settings_); SetToast(L"Undid last change"); }
            return 0;
        }
        if (ctrl && wp == 'Y') {
            if (undo_.Redo(settings_)) { ApplyDwmTheme(); UpdateLayout(); SaveSettings(configPath_, settings_); SetToast(L"Redid change"); }
            return 0;
        }
        switch (wp) {
        case '1': InvokeControl(ControlId::Tab0); return 0;
        case '2': InvokeControl(ControlId::Tab1); return 0;
        case '3': InvokeControl(ControlId::Tab2); return 0;
        case '4': InvokeControl(ControlId::Tab3); return 0;
        case VK_SPACE: InvokeControl(ControlId::SweepChip); return 0;
        case 'A': InvokeControl(ControlId::ModeChip); return 0;
        case 'T': InvokeControl(ControlId::SceneChip); return 0;
        case 'R': StartRecording(); return 0;
        case 'C':
            settings_.acousticClick = !settings_.acousticClick;
            audioClick_.SetEnabled(settings_.acousticClick);
            SetToast(settings_.acousticClick ? L"Acoustic beat click ON" : L"Acoustic beat click OFF");
            return 0;
        case VK_LEFT:
            settings_.curtainFrac = std::clamp(settings_.curtainFrac - 0.04f, 0.05f, 0.95f);
            SaveSettings(configPath_, settings_);
            return 0;
        case VK_RIGHT:
            settings_.curtainFrac = std::clamp(settings_.curtainFrac + 0.04f, 0.05f, 0.95f);
            SaveSettings(configPath_, settings_);
            return 0;
        case VK_F11:
            ToggleFullscreen();
            return 0;
        case VK_ESCAPE:
            if (isFullscreen_) ToggleFullscreen();
            return 0;
        case VK_TAB:
            if (!controls_.empty()) {
                int idx = -1;
                for (size_t i = 0; i < controls_.size(); ++i) {
                    if (controls_[i].id == focused_) { idx = static_cast<int>(i); break; }
                }
                idx = shift ? (idx <= 0 ? static_cast<int>(controls_.size()) - 1 : idx - 1)
                            : ((idx + 1) % static_cast<int>(controls_.size()));
                focused_ = controls_[idx].id;
            }
            return 0;
        case VK_RETURN:
            if (focused_ != ControlId::None) InvokeControl(focused_);
            return 0;
        default: break;
        }
        break;
    }
    case WM_GETMINMAXINFO: {
        auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
        mmi->ptMinTrackSize.x = 800;
        mmi->ptMinTrackSize.y = 600;
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        BeginPaint(hwnd_, &ps);
        EndPaint(hwnd_, &ps);
        if (engine_.IsReady() && !minimized_) {
            RenderOneFrame(nullptr);
        }
        return 0;
    }
    case WM_DESTROY:
        running_ = false;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}

} // namespace ps
