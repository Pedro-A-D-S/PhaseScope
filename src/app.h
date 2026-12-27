#pragma once
#include "core/timing.h"
#include "core/phase_math.h"
#include "core/session_store.h"
#include "hardware/display_probe.h"
#include "hardware/raw_input.h"
#include "hardware/dualsense_hid.h"
#include "hardware/nvml_probe.h"
#include "hardware/audio_click.h"
#include "render/d3d12_engine.h"
#include "render/ui_renderer.h"
#include "ui/controls.h"
#include "ui/uia_provider.h"
#include <windows.h>
#include <string>
#include <deque>
#include <vector>

namespace ps {

struct LaunchOptions {
    std::wstring capturePath;
    std::wstring portableDir;
    int initialView = -1;
    int initialScene = -1;
    int forceTheme = -1;     // -1=config/auto, 0=dark, 1=light
    int forcePollHz = -1;
    bool startSweep = false;
    bool selfTest = false;
    int captureFrames = 18;
    int width = 1440;
    int height = 900;
};

class PhaseScopeApp {
public:
    PhaseScopeApp() = default;
    ~PhaseScopeApp();

    int Run(HINSTANCE hInst, const LaunchOptions& opts);
    HWND Hwnd() const { return hwnd_; }

private:
    static LRESULT CALLBACK StaticWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT WndProc(UINT msg, WPARAM wp, LPARAM lp);

    void ApplyDwmTheme();
    void UpdateLayout();
    void InvokeControl(ControlId id);
    void PushUndoAndSave();
    void SetToast(const std::wstring& msg);
    void ToggleFullscreen();
    void StartRecording();
    void FinishRecording();
    void UpdateSimulationAndMetrics(double frameMs);
    void RenderOneFrame(const std::wstring* capturePath = nullptr);
    void ExportSnapshotPng();

    HINSTANCE hInst_ = nullptr;
    HWND hwnd_ = nullptr;
    LaunchOptions opts_{};

    std::wstring configPath_;
    std::wstring sessionsPath_;
    std::wstring exportCsvPath_;
    std::wstring exportPngPath_;

    HighResClock clock_;
    PrecisionPacer pacer_;
    DisplayProbe display_;
    RawInputCapture rawInput_;
    DualSenseReader dualSense_;
    NvmlProbe nvml_;
    AcousticBeatClick audioClick_;
    D3D12Engine engine_;
    UiRenderer ui_;
    UndoStack undo_;

    AppSettings settings_{};
    LayoutMetrics layout_{};
    std::vector<ControlItem> controls_;
    UiaRootProvider* uiaRoot_ = nullptr;

    // Live interactive state
    bool running_ = false;
    bool minimized_ = false;
    bool sweepActive_ = false;
    bool draggingCurtain_ = false;
    bool isFullscreen_ = false;
    WINDOWPLACEMENT prevPlacement_{ sizeof(prevPlacement_) };
    bool reducedMotion_ = false;

    double startMs_ = 0.0;
    double lastFrameMs_ = 0.0;
    double lastActivityMs_ = 0.0;
    double lastNvmlPollMs_ = 0.0;
    double lastFrameStatMs_ = 0.0;
    UINT lastRefreshCount_ = 0;
    double measuredRefreshHz_ = 165.06;
    double smoothFps_ = 0.0;
    double smoothFrameStdMs_ = 0.0;
    std::deque<double> recentFrameDts_;

    // Optical pan state
    double rawPhase_ = 0.0;
    double smoothPhase_ = 0.0;
    double prevRawPhase_ = 0.0;
    double prevSmoothPhase_ = 0.0;
    double simAccumMs_ = 0.0;
    double simSubCarry_ = 0.0;
    double precessionDeg_ = 0.0;
    double prevPrecessionDeg_ = 0.0;

    std::deque<int> bucketHistory_;
    std::deque<double> rawVelTrace_;
    std::deque<double> resampledVelTrace_;
    std::deque<double> packetPhasesDeg_;
    std::string bucketPattern_ = "—";
    double curPollHz_ = 0.0;
    double curPktsPerFrame_ = 0.0;
    double curBeatHz_ = 0.0;
    double curRawRipple_ = 0.0;
    double curResRipple_ = 0.0;
    double curJitterP99_ = 0.0;
    int curDropped_ = 0;
    std::wstring curSourceLabel_ = L"IDLE";
    bool curLiveActive_ = false;

    // Recording 5s session
    bool isRecording_ = false;
    double recordStartMs_ = 0.0;
    std::vector<double> recFrameTimes_;
    std::vector<int> recBuckets_;
    std::vector<double> recRawVel_;
    std::vector<double> recResVel_;
    int recPhaseHist_[24]{};
    double recPollSum_ = 0.0;
    int recPollN_ = 0;

    // Session Compare
    std::vector<SessionRecord> sessions_;
    int selectedSession_ = 0;
    int slotA_ = 0;
    int slotB_ = 1;

    // UI interaction & toast
    ControlId hovered_ = ControlId::None;
    ControlId focused_ = ControlId::None;
    ControlId pressed_ = ControlId::None;
    std::wstring toast_;
    double toastExpireMs_ = 0.0;

    // Pending async resize / display update
    bool needsResize_ = false;
    bool needsDisplayRefresh_ = false;
    bool pendingExportPng_ = false;
};

} // namespace ps
