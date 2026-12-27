#pragma once
#include "ui/layout.h"
#include "ui/controls.h"
#include "core/session_store.h"
#include "core/phase_math.h"
#include "hardware/display_probe.h"
#include "hardware/nvml_probe.h"
#include "hardware/dualsense_hid.h"
#include <d2d1_3.h>
#include <dwrite_3.h>
#include <wrl/client.h>
#include <vector>
#include <string>

namespace ps {

struct RenderState {
    AppSettings settings;
    LayoutMetrics layout;
    MonitorInfo monitor;
    GpuTelemetry gpu;
    ControllerSnapshot controller;

    bool reducedMotion = false;
    bool sweepActive = false;
    bool liveInputActive = false;
    bool isRecording = false;
    float recordProgress = 0.0f; // 0..1
    bool isFullscreen = false;
    bool audioAvailable = true;

    std::wstring statusToast;
    double statusToastAlpha = 0.0;

    // Live measured phase metrics
    std::wstring sourceLabel = L"IDLE";
    double effectivePollHz = 0.0;
    double effectiveRefreshHz = 165.06;
    double measuredFps = 0.0;
    double framePacingStdMs = 0.0;
    double pktsPerFrame = 0.0;
    double beatHz = 0.0;
    double rawRipplePct = 0.0;
    double resampledRipplePct = 0.0;
    double jitterP99Ms = 0.0;
    int droppedPackets = 0;
    double vblankPeriodMs = 6.058;
    double precessionDeg = 0.0;
    std::string bucketPattern = "—";
    std::vector<int> bucketHistory;        // up to 48 recent frames
    std::vector<double> rawVelTrace;       // up to 64 frames (%)
    std::vector<double> resampledVelTrace; // up to 64 frames (%)
    std::vector<double> packetPhasesDeg;   // up to 96 recent arrival angles (0..360)

    // Compare view state
    std::vector<SessionRecord> sessions;
    int selectedSession = -1;
    int slotA = 0;
    int slotB = 1;

    // Interaction state
    ControlId hoveredControl = ControlId::None;
    ControlId focusedControl = ControlId::None;
    ControlId pressedControl = ControlId::None;
};

class UiRenderer {
public:
    UiRenderer() = default;
    ~UiRenderer() = default;

    void Draw(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, bool isHdr, float sdrScale, const RenderState& st);

private:
    void EnsureFormats(IDWriteFactory* dw);
    D2D1_COLOR_F C(uint32_t rgb, float a = 1.0f) const;

    struct Palette {
        uint32_t canvas;
        uint32_t surface;
        uint32_t well;
        uint32_t rule;
        uint32_t ruleSoft;
        uint32_t ink;
        uint32_t ink2;
        uint32_t muted;
        uint32_t amber;
        uint32_t amberDim;
        uint32_t teal;
        uint32_t tealDim;
        uint32_t red;
        uint32_t steel;
    };

    Palette pal_{};
    bool isHdr_ = false;
    float sdrScale_ = 1.0f;

    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtHero_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtKpi_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtTitle_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtUi_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtUiSemi_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtMono_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtMonoSm_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtMicro_;
    Microsoft::WRL::ComPtr<IDWriteTypography> tnumTypo_;

    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> br_;

    void FillRect(ID2D1DeviceContext2* ctx, const RectF& r, uint32_t rgb, float a = 1.0f);
    void StrokeRect(ID2D1DeviceContext2* ctx, const RectF& r, uint32_t rgb, float w = 1.0f, float a = 1.0f);
    void DrawRoundRect(ID2D1DeviceContext2* ctx, const RectF& r, float rad, uint32_t fillRgb, float fillA, uint32_t strokeRgb, float strokeW = 1.0f);
    void DrawLine(ID2D1DeviceContext2* ctx, float x0, float y0, float x1, float y1, uint32_t rgb, float w = 1.0f, float a = 1.0f);
    float DrawTextStr(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, const std::wstring& s,
                      const Microsoft::WRL::ComPtr<IDWriteTextFormat>& fmt,
                      const RectF& r, uint32_t rgb, float a = 1.0f,
                      DWRITE_TEXT_ALIGNMENT hAlign = DWRITE_TEXT_ALIGNMENT_LEADING,
                      DWRITE_PARAGRAPH_ALIGNMENT vAlign = DWRITE_PARAGRAPH_ALIGNMENT_CENTER,
                      bool tabular = false);
    float MeasureTextWidth(IDWriteFactory* dw, const std::wstring& s,
                           const Microsoft::WRL::ComPtr<IDWriteTextFormat>& fmt, bool tabular = false);

    void DrawTopBar(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, const RenderState& st);
    void DrawStatusBar(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, const RenderState& st);
    void DrawBrandGlyph(ID2D1DeviceContext2* ctx, float cx, float cy, float r);
    void DrawPhaseBench(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, const RenderState& st);
    void DrawPolarClock(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, const RenderState& st);
    void DrawBucketStrip(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, const RenderState& st);
    void DrawVelocityTrace(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, const RenderState& st);
    void DrawHarmonicMatrix(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, const RenderState& st);
    void DrawControllerView(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, const RenderState& st);
    void DrawStickPlot(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, const RectF& area, const wchar_t* title,
                       float curX, float curY, uint8_t rawX, uint8_t rawY,
                       const float sectorMax[36], const std::vector<Vec2f>& trail,
                       const StickStats& stats, bool connected);
    void DrawCompareView(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, const RenderState& st);
};

} // namespace ps
