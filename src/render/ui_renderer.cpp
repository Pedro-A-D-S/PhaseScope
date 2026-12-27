#include "render/ui_renderer.h"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <iomanip>

namespace ps {

namespace {

constexpr float kPi = 3.14159265358979323846f;

float SrgbToLinear(float c) {
    c = std::clamp(c, 0.0f, 1.0f);
    return (c <= 0.04045f) ? (c / 12.92f) : std::pow((c + 0.055f) / 1.055f, 2.4f);
}

std::wstring Widen(const std::string& s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (len <= 0) return {};
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), len);
    return out;
}

std::wstring FmtFloat(double v, int dec) {
    std::wostringstream oss;
    oss << std::fixed << std::setprecision(dec) << FiniteOr(v);
    return oss.str();
}

uint32_t LerpRgb(uint32_t a, uint32_t b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    auto ch = [&](int shift) -> uint32_t {
        float ca = static_cast<float>((a >> shift) & 0xFF);
        float cb = static_cast<float>((b >> shift) & 0xFF);
        return static_cast<uint32_t>(std::clamp(static_cast<int>(std::lround(ca + (cb - ca) * t)), 0, 255));
    };
    return (ch(16) << 16) | (ch(8) << 8) | ch(0);
}

} // namespace

D2D1_COLOR_F UiRenderer::C(uint32_t rgb, float a) const {
    float r = ((rgb >> 16) & 0xFF) / 255.0f;
    float g = ((rgb >> 8) & 0xFF) / 255.0f;
    float b = (rgb & 0xFF) / 255.0f;
    if (isHdr_) {
        r = SrgbToLinear(r) * sdrScale_;
        g = SrgbToLinear(g) * sdrScale_;
        b = SrgbToLinear(b) * sdrScale_;
    }
    return D2D1::ColorF(r, g, b, a);
}

void UiRenderer::EnsureFormats(IDWriteFactory* dw) {
    if (fmtHero_) return;
    auto mk = [&](const wchar_t* family, float size, DWRITE_FONT_WEIGHT w, Microsoft::WRL::ComPtr<IDWriteTextFormat>& out) {
        if (FAILED(dw->CreateTextFormat(family, nullptr, w, DWRITE_FONT_STYLE_NORMAL,
                                        DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", &out))) {
            dw->CreateTextFormat(L"Consolas", nullptr, w, DWRITE_FONT_STYLE_NORMAL,
                                 DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", &out);
        }
        if (out) out->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    };

    mk(L"Cascadia Mono", 30.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, fmtHero_);
    mk(L"Cascadia Mono", 22.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, fmtKpi_);
    mk(L"Segoe UI Variable Display", 14.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, fmtTitle_);
    mk(L"Segoe UI Variable Text", 12.5f, DWRITE_FONT_WEIGHT_NORMAL, fmtUi_);
    mk(L"Segoe UI Variable Text", 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, fmtUiSemi_);
    mk(L"Cascadia Mono", 12.0f, DWRITE_FONT_WEIGHT_NORMAL, fmtMono_);
    mk(L"Cascadia Mono", 11.0f, DWRITE_FONT_WEIGHT_NORMAL, fmtMonoSm_);
    mk(L"Cascadia Mono", 10.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, fmtMicro_);

    if (SUCCEEDED(dw->CreateTypography(&tnumTypo_))) {
        tnumTypo_->AddFontFeature({ DWRITE_FONT_FEATURE_TAG_TABULAR_FIGURES, 1 });
    }
}

void UiRenderer::FillRect(ID2D1DeviceContext2* ctx, const RectF& r, uint32_t rgb, float a) {
    if (!br_ || r.w <= 0 || r.h <= 0) return;
    br_->SetColor(C(rgb, a));
    ctx->FillRectangle(D2D1::RectF(r.x, r.y, r.right(), r.bottom()), br_.Get());
}

void UiRenderer::StrokeRect(ID2D1DeviceContext2* ctx, const RectF& r, uint32_t rgb, float w, float a) {
    if (!br_ || r.w <= 0 || r.h <= 0) return;
    br_->SetColor(C(rgb, a));
    ctx->DrawRectangle(D2D1::RectF(r.x + 0.5f, r.y + 0.5f, r.right() - 0.5f, r.bottom() - 0.5f), br_.Get(), w);
}

void UiRenderer::DrawRoundRect(ID2D1DeviceContext2* ctx, const RectF& r, float rad, uint32_t fillRgb, float fillA, uint32_t strokeRgb, float strokeW) {
    if (!br_ || r.w <= 0 || r.h <= 0) return;
    D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(D2D1::RectF(r.x + 0.5f, r.y + 0.5f, r.right() - 0.5f, r.bottom() - 0.5f), rad, rad);
    if (fillA > 0.0f) {
        br_->SetColor(C(fillRgb, fillA));
        ctx->FillRoundedRectangle(rr, br_.Get());
    }
    if (strokeW > 0.0f) {
        br_->SetColor(C(strokeRgb, 1.0f));
        ctx->DrawRoundedRectangle(rr, br_.Get(), strokeW);
    }
}

void UiRenderer::DrawLine(ID2D1DeviceContext2* ctx, float x0, float y0, float x1, float y1, uint32_t rgb, float w, float a) {
    if (!br_) return;
    br_->SetColor(C(rgb, a));
    ctx->DrawLine(D2D1::Point2F(x0, y0), D2D1::Point2F(x1, y1), br_.Get(), w);
}

float UiRenderer::MeasureTextWidth(IDWriteFactory* dw, const std::wstring& s,
                                   const Microsoft::WRL::ComPtr<IDWriteTextFormat>& fmt, bool tabular) {
    if (s.empty() || !fmt) return 0.0f;
    Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
    if (FAILED(dw->CreateTextLayout(s.c_str(), static_cast<UINT32>(s.size()), fmt.Get(), 2000.0f, 100.0f, &layout))) return 0.0f;
    if (tabular && tnumTypo_) {
        layout->SetTypography(tnumTypo_.Get(), { 0, static_cast<UINT32>(s.size()) });
    }
    DWRITE_TEXT_METRICS tm{};
    layout->GetMetrics(&tm);
    return tm.width;
}

float UiRenderer::DrawTextStr(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, const std::wstring& s,
                              const Microsoft::WRL::ComPtr<IDWriteTextFormat>& fmt,
                              const RectF& r, uint32_t rgb, float a,
                              DWRITE_TEXT_ALIGNMENT hAlign, DWRITE_PARAGRAPH_ALIGNMENT vAlign, bool tabular) {
    if (s.empty() || !fmt || !br_ || r.w <= 1.0f || r.h <= 1.0f) return 0.0f;
    Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
    if (FAILED(dw->CreateTextLayout(s.c_str(), static_cast<UINT32>(s.size()), fmt.Get(), r.w, r.h, &layout))) return 0.0f;
    layout->SetTextAlignment(hAlign);
    layout->SetParagraphAlignment(vAlign);
    if (tabular && tnumTypo_) {
        layout->SetTypography(tnumTypo_.Get(), { 0, static_cast<UINT32>(s.size()) });
    }
    DWRITE_TEXT_METRICS tm{};
    layout->GetMetrics(&tm);
    br_->SetColor(C(rgb, a));
    ctx->DrawTextLayout(D2D1::Point2F(r.x, r.y), layout.Get(), br_.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
    return tm.width;
}

void UiRenderer::DrawBrandGlyph(ID2D1DeviceContext2* ctx, float cx, float cy, float r) {
    if (!br_) return;
    D2D1_ELLIPSE disc = D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r);
    br_->SetColor(C(0x0B0E13));
    ctx->FillEllipse(disc, br_.Get());
    br_->SetColor(C(pal_.steel));
    ctx->DrawEllipse(disc, br_.Get(), 1.2f);

    // 260 deg teal arc approximation using polyline segments
    float ra = r * 0.68f;
    br_->SetColor(C(pal_.teal));
    const int segs = 22;
    for (int i = 0; i < segs; ++i) {
        float a0 = (105.0f + 250.0f * (i / static_cast<float>(segs))) * kPi / 180.0f;
        float a1 = (105.0f + 250.0f * ((i + 1) / static_cast<float>(segs))) * kPi / 180.0f;
        ctx->DrawLine(D2D1::Point2F(cx + std::cos(a0) * ra, cy + std::sin(a0) * ra),
                      D2D1::Point2F(cx + std::cos(a1) * ra, cy + std::sin(a1) * ra), br_.Get(), 1.9f);
    }
    // Meridian tick at 12 o'clock
    DrawLine(ctx, cx, cy - r + 2.0f, cx, cy - r * 0.36f, 0xEBF0F6, 1.8f);
    // Amber beat ticks
    for (float deg : { 22.0f, 54.0f, 82.0f }) {
        float a = deg * kPi / 180.0f;
        DrawLine(ctx, cx + std::cos(a) * (r * 0.50f), cy + std::sin(a) * (r * 0.50f),
                 cx + std::cos(a) * (r * 0.84f), cy + std::sin(a) * (r * 0.84f), pal_.amber, 1.6f);
    }
    br_->SetColor(C(pal_.amber));
    ctx->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 1.9f, 1.9f), br_.Get());
}

void UiRenderer::Draw(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, bool isHdr, float sdrScale, const RenderState& st) {
    EnsureFormats(dw);
    isHdr_ = isHdr;
    sdrScale_ = sdrScale;

    if (!br_) {
        ctx->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &br_);
    }

    if (st.settings.lightTheme) {
        pal_ = { 0xF3F5F8, 0xFFFFFF, 0xE7ECF2, 0xC8D1DD, 0xDCE2EB, 0x11161D, 0x4A5668, 0x6D7A8D, 0xA66A00, 0xE8D3A2, 0x0D7A68, 0xBCE3DC, 0xC4322B, 0x5A6F8C };
    } else {
        pal_ = { 0x000000, 0x090C10, 0x0D1117, 0x202731, 0x161B23, 0xE6EAF0, 0x919CAC, 0x5B6678, 0xE5A93B, 0x463212, 0x32C5AD, 0x103F38, 0xE5534B, 0x6E84A2 };
    }

    const auto& L = st.layout;

    // Fill chrome outside the HLSL panStage rect so we never erase the D3D12 shader output!
    if (st.settings.activeView == 0) {
        FillRect(ctx, L.topBar, pal_.surface);
        FillRect(ctx, { 0.0f, L.panStage.bottom(), L.widthDip, L.heightDip - L.panStage.bottom() }, pal_.canvas);
    } else {
        FillRect(ctx, { 0.0f, 0.0f, L.widthDip, L.heightDip }, pal_.canvas);
    }

    DrawTopBar(ctx, dw, st);

    switch (st.settings.activeView) {
    case 0: DrawPhaseBench(ctx, dw, st); break;
    case 1: DrawHarmonicMatrix(ctx, dw, st); break;
    case 2: DrawControllerView(ctx, dw, st); break;
    case 3: DrawCompareView(ctx, dw, st); break;
    default: DrawPhaseBench(ctx, dw, st); break;
    }

    DrawStatusBar(ctx, dw, st);

    // Subtle non-obstructive toast pinned top-right below top bar (never covers waveforms!)
    if (!st.statusToast.empty() && st.statusToastAlpha > 0.02) {
        float tw = std::min(440.0f, MeasureTextWidth(dw, st.statusToast, fmtMonoSm_) + 32.0f);
        float ty = L.topBar.bottom() + 46.0f;
        RectF tr = { L.widthDip - tw - 16.0f, ty, tw, 28.0f };
        DrawRoundRect(ctx, tr, 3.0f, pal_.surface, static_cast<float>(0.94 * st.statusToastAlpha), pal_.teal, 1.0f);
        DrawTextStr(ctx, dw, st.statusToast, fmtMonoSm_, tr, pal_.ink, static_cast<float>(st.statusToastAlpha),
                    DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }
}

void UiRenderer::DrawTopBar(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, const RenderState& st) {
    const auto& L = st.layout;
    FillRect(ctx, L.topBar, pal_.surface);
    DrawLine(ctx, 0.0f, L.topBar.bottom() - 0.5f, L.widthDip, L.topBar.bottom() - 0.5f, pal_.rule, 1.0f);

    DrawBrandGlyph(ctx, L.brandRect.x + 12.0f, L.topBar.cy(), 11.0f);
    DrawTextStr(ctx, dw, L"PHASESCOPE", fmtTitle_,
                { L.brandRect.x + 30.0f, 0.0f, L.brandRect.w - 30.0f, L.topBar.h },
                pal_.ink, 1.0f, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    const wchar_t* tabLabels[4] = {
        L.compact ? L"1 Bench" : L"1  Phase Bench",
        L.compact ? L"2 Matrix" : L"2  Harmonic Matrix",
        L.compact ? L"3 Pad" : L"3  Controller",
        L.compact ? L"4 Compare" : L"4  Compare"
    };
    for (int i = 0; i < 4; ++i) {
        const RectF& r = L.tabRects[i];
        ControlId cid = static_cast<ControlId>(static_cast<int>(ControlId::Tab0) + i);
        bool active = (st.settings.activeView == i);
        bool hov = (st.hoveredControl == cid);
        if (hov && !active) FillRect(ctx, r, pal_.well, 0.55f);
        DrawTextStr(ctx, dw, tabLabels[i], active ? fmtUiSemi_ : fmtUi_,
                    r, active ? pal_.ink : pal_.ink2, 1.0f,
                    DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        if (active) {
            FillRect(ctx, { r.x + 10.0f, r.bottom() - 2.5f, r.w - 20.0f, 2.5f }, pal_.teal);
        }
        if (st.focusedControl == cid) {
            StrokeRect(ctx, { r.x + 2, r.y + 4, r.w - 4, r.h - 8 }, pal_.teal, 1.5f);
        }
    }

    // Hardware pill
    if (L.hwPillRect.w >= 140.0f) {
        DrawRoundRect(ctx, L.hwPillRect, 2.0f, pal_.well, 1.0f, pal_.rule, 1.0f);
        br_->SetColor(C(st.monitor.hdrEnabled ? pal_.teal : pal_.steel));
        ctx->FillEllipse(D2D1::Ellipse(D2D1::Point2F(L.hwPillRect.x + 12.0f, L.hwPillRect.cy()), 3.2f, 3.2f), br_.Get());
        std::wstring hw = st.monitor.friendlyName;
        if (hw.size() > 14) hw = hw.substr(0, 14);
        std::wostringstream oss;
        oss << hw << L" · " << FmtFloat(st.monitor.refreshHz, 2) << L"Hz "
            << (st.monitor.hdrEnabled ? L"HDR" : L"SDR");
        if (st.gpu.available && L.hwPillRect.w > 240.0f) {
            oss << L" · " << st.gpu.gpuName;
        }
        DrawTextStr(ctx, dw, oss.str(), fmtMicro_,
                    { L.hwPillRect.x + 22.0f, L.hwPillRect.y, L.hwPillRect.w - 28.0f, L.hwPillRect.h },
                    pal_.ink2, 1.0f, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
    }

    auto drawBtn = [&](const RectF& r, ControlId id, const std::wstring& txt, bool active, uint32_t activeCol) {
        bool hov = (st.hoveredControl == id);
        uint32_t bg = active ? activeCol : (hov ? pal_.well : pal_.surface);
        uint32_t bd = active ? activeCol : (hov ? pal_.steel : pal_.rule);
        uint32_t fg = active ? (st.settings.lightTheme ? 0xFFFFFF : 0x05070A) : pal_.ink2;
        DrawRoundRect(ctx, r, 2.0f, bg, active ? 0.92f : 1.0f, bd, 1.0f);
        DrawTextStr(ctx, dw, txt, fmtMicro_, r, fg, 1.0f, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        if (st.focusedControl == id) StrokeRect(ctx, { r.x - 1, r.y - 1, r.w + 2, r.h + 2 }, pal_.teal, 1.5f);
    };

    std::wstring recLabel = st.isRecording ? (FmtFloat(st.recordProgress * 5.0, 1) + L"s") : L"REC";
    drawBtn(L.btnRecord, ControlId::BtnRecord, recLabel, st.isRecording, pal_.red);
    drawBtn(L.btnTheme, ControlId::BtnTheme, st.settings.lightTheme ? L"DARK" : L"LIGHT", false, pal_.teal);
    drawBtn(L.btnExport, ControlId::BtnExport, L"PNG", false, pal_.teal);
    drawBtn(L.btnFullscreen, ControlId::BtnFullscreen, st.isFullscreen ? L"EXIT" : L"FS", st.isFullscreen, pal_.teal);

    // Subtle 2px recording progress bar along top bar bottom edge
    if (st.isRecording) {
        FillRect(ctx, { 0.0f, L.topBar.bottom() - 2.0f, L.widthDip * std::clamp(st.recordProgress, 0.0f, 1.0f), 2.0f }, pal_.red);
    }
}

void UiRenderer::DrawStatusBar(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, const RenderState& st) {
    const auto& L = st.layout;
    FillRect(ctx, L.statusBar, pal_.surface);
    DrawLine(ctx, 0.0f, L.statusBar.y + 0.5f, L.widthDip, L.statusBar.y + 0.5f, pal_.rule, 1.0f);

    uint32_t dotCol = st.isRecording ? pal_.red : (st.liveInputActive ? pal_.teal : (st.sweepActive ? pal_.amber : pal_.muted));
    br_->SetColor(C(dotCol));
    ctx->FillEllipse(D2D1::Ellipse(D2D1::Point2F(16.0f, L.statusBar.cy()), 3.2f, 3.2f), br_.Get());

    std::wostringstream left;
    left << st.sourceLabel;
    if (st.gpu.available) {
        left << L"  |  " << st.gpu.gpuName << L" · " << st.gpu.coreClockMhz << L" MHz · "
             << FmtFloat(st.gpu.powerWatts, 1) << L" W · " << st.gpu.tempC << L"°C";
    }
    if (st.controller.connected && !L.compact) {
        left << L"  |  " << st.controller.name << L" " << FmtFloat(st.controller.pollHz, 1) << L" Hz";
    }
    if (st.reducedMotion) {
        left << L"  |  REDUCED MOTION";
    }
    if (!L.compact) {
        left << L"  |  " << (isHdr_ ? L"scRGB HDR" : L"SDR");
    }
    if (st.measuredFps > 1.0 && (st.sweepActive || st.liveInputActive) && L.widthDip >= 1120.0f) {
        left << L"  |  " << FmtFloat(st.measuredFps, 1) << L" FPS (σ " << FmtFloat(st.framePacingStdMs, 2) << L" ms)";
    }
    if (st.settings.acousticClick) {
        left << L"  |  ACOUSTIC";
    }

    std::wstring hints = (L.widthDip >= 1260.0f)
        ? L"[Space] Sweep  [A] Mode  [←/→] Curtain  [T] Scene  [R] Record  [C] Click  [F11] Fullscreen"
        : ((L.widthDip >= 960.0f)
            ? L"[Space] Sweep  [A] Mode  [←/→] Curtain  [R] Record  [F11] FS"
            : L"[Space] Sweep  [1-4] Views  [R] Rec");
    float hintsW = MeasureTextWidth(dw, hints, fmtMicro_) + 18.0f;
    float rightReserve = std::min(hintsW, L.widthDip * 0.52f);
    DrawTextStr(ctx, dw, left.str(), fmtMicro_,
                { 26.0f, L.statusBar.y, std::max(80.0f, L.widthDip - rightReserve - 34.0f), L.statusBar.h },
                pal_.ink2, 1.0f, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);

    DrawTextStr(ctx, dw, hints, fmtMicro_,
                { L.widthDip - rightReserve - 12.0f, L.statusBar.y, rightReserve, L.statusBar.h },
                pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
}

void UiRenderer::DrawPhaseBench(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, const RenderState& st) {
    const auto& L = st.layout;
    const auto& ps = L.panStage;

    // Subtle stamps drawn atop the HLSL pan stage (always dark-backed for optical clarity)
    auto drawStamp = [&](const RectF& r, uint32_t dotRgb, uint32_t borderRgb, const std::wstring& txt) {
        DrawRoundRect(ctx, r, 2.0f, 0x080B10, 0.88f, borderRgb, 1.0f);
        FillRect(ctx, { r.x + 8.0f, r.y + 8.0f, 5.0f, r.h - 16.0f }, dotRgb, 1.0f);
        DrawTextStr(ctx, dw, txt, fmtMicro_, { r.x + 19.0f, r.y, r.w - 24.0f, r.h },
                    0xDCE4EE, 1.0f, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
    };

    if (st.settings.viewMode != 2) {
        bool locked = (st.effectivePollHz > 0.5 && st.rawRipplePct < 0.1);
        std::wstring rawLbl = locked ? L"RAW · HARMONIC LOCK" : L"RAW · INTEGER BUCKET";
        if (!st.bucketHistory.empty()) {
            int mn = *std::min_element(st.bucketHistory.begin(), st.bucketHistory.end());
            int mx = *std::max_element(st.bucketHistory.begin(), st.bucketHistory.end());
            rawLbl += L" (" + std::to_wstring(mn) + L"/" + std::to_wstring(mx) + L")";
        }
        drawStamp({ ps.x + 16.0f, ps.y + 12.0f, 236.0f, 24.0f },
                  locked ? 0x32C5AD : 0xE5A93B,
                  locked ? 0x19534B : 0x574019,
                  rawLbl);
    }
    if (st.settings.viewMode != 1) {
        drawStamp({ ps.right() - 252.0f, ps.y + 12.0f, 236.0f, 24.0f }, 0x32C5AD, 0x19534B, L"RESAMPLED · SUB-FRAME QPC");
    }

    // Center diamond handle on the draggable optical curtain (hidden behind idle onboarding card)
    bool showOnboarding = (!st.sweepActive && !st.liveInputActive);
    if (st.settings.viewMode == 0 && !showOnboarding) {
        float cx = ps.x + ps.w * st.settings.curtainFrac;
        float cy = ps.cy();
        Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
        Microsoft::WRL::ComPtr<ID2D1Factory> fac;
        ctx->GetFactory(&fac);
        if (fac && SUCCEEDED(fac->CreatePathGeometry(&geo))) {
            Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
            if (SUCCEEDED(geo->Open(&sink))) {
                sink->BeginFigure(D2D1::Point2F(cx, cy - 8.5f), D2D1_FIGURE_BEGIN_FILLED);
                sink->AddLine(D2D1::Point2F(cx + 6.5f, cy));
                sink->AddLine(D2D1::Point2F(cx, cy + 8.5f));
                sink->AddLine(D2D1::Point2F(cx - 6.5f, cy));
                sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                sink->Close();
                br_->SetColor(C(0x0B0E14, 0.96f));
                ctx->FillGeometry(geo.Get(), br_.Get());
                br_->SetColor(C(0xE6EAF0, 1.0f));
                ctx->DrawGeometry(geo.Get(), br_.Get(), 1.2f);
            }
        }
    }

    // Honest Idle First-Launch prompt right inside optical stage (no fake motion!)
    if (!st.sweepActive && !st.liveInputActive) {
        float pw = std::min(ps.w - 40.0f, 520.0f);
        RectF pr = { ps.cx() - pw * 0.5f, ps.cy() - 34.0f, pw, 68.0f };
        DrawRoundRect(ctx, pr, 3.0f, 0x070A0F, 0.92f, 0x2F3A48, 1.0f);
        DrawTextStr(ctx, dw, L"Move mouse or DualSense stick to measure live",
                    fmtTitle_, { pr.x + 12.0f, pr.y + 10.0f, pr.w - 24.0f, 24.0f },
                    0xE6EAF0, 1.0f, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        DrawTextStr(ctx, dw, L"or press Space for deterministic Calibration Sweep  ·  Drag divider to A/B compare",
                    fmtMicro_, { pr.x + 12.0f, pr.y + 36.0f, pr.w - 24.0f, 22.0f },
                    0x919CAC, 1.0f, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    } else {
        // Bottom-center non-overlapping source badge
        std::wostringstream sb;
        sb << st.sourceLabel << L" · " << FmtFloat(st.effectivePollHz, 0) << L"Hz → "
           << FmtFloat(st.effectiveRefreshHz, 2) << L"Hz";
        float bw = MeasureTextWidth(dw, sb.str(), fmtMicro_, true) + 34.0f;
        RectF brRect = { ps.cx() - bw * 0.5f, ps.bottom() - 34.0f, bw, 22.0f };
        DrawRoundRect(ctx, brRect, 2.0f, 0x080B10, 0.90f, 0x2B3442, 1.0f);
        br_->SetColor(C(st.liveInputActive ? 0x32C5AD : 0xE5A93B));
        ctx->FillEllipse(D2D1::Ellipse(D2D1::Point2F(brRect.x + 11.0f, brRect.cy()), 3.0f, 3.0f), br_.Get());
        DrawTextStr(ctx, dw, sb.str(), fmtMicro_, { brRect.x + 19.0f, brRect.y, brRect.w - 24.0f, brRect.h },
                    0xDCE4EE, 1.0f, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
    }

    // Thin divider + Control Ribbon
    DrawLine(ctx, 0.0f, ps.bottom() - 0.5f, L.widthDip, ps.bottom() - 0.5f, pal_.rule, 1.0f);
    FillRect(ctx, L.controlRibbon, pal_.surface);
    DrawLine(ctx, 0.0f, L.controlRibbon.bottom() - 0.5f, L.widthDip, L.controlRibbon.bottom() - 0.5f, pal_.rule, 1.0f);

    float pad = L.compact ? 12.0f : 20.0f;
    DrawTextStr(ctx, dw, L"POLL", fmtMicro_, { pad, L.controlRibbon.y, 44.0f, L.controlRibbon.h }, pal_.muted);
    const wchar_t* pTxt[8] = { L"LIVE", L"125", L"250", L"500", L"1000", L"2000", L"4000", L"8000" };
    for (int i = 0; i < 8; ++i) {
        const RectF& r = L.pollChips[i];
        ControlId cid = static_cast<ControlId>(static_cast<int>(ControlId::PollChip0) + i);
        bool sel = (st.settings.simPollHz == kPollOptions[i]);
        bool hov = (st.hoveredControl == cid);
        DrawRoundRect(ctx, r, 2.0f, sel ? pal_.tealDim : (hov ? pal_.well : pal_.canvas), 1.0f, sel ? pal_.teal : pal_.rule, 1.0f);
        DrawTextStr(ctx, dw, pTxt[i], fmtMicro_, r, sel ? pal_.ink : pal_.ink2, 1.0f,
                    DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
        if (st.focusedControl == cid) StrokeRect(ctx, { r.x - 1, r.y - 1, r.w + 2, r.h + 2 }, pal_.teal, 1.2f);
    }

    float capLblW = L.compact ? 30.0f : 52.0f;
    float capLblX = L.capChips[0].x - (L.compact ? 34.0f : 58.0f);
    bool customCap = (st.settings.targetCapHz > 0.0);
    if (customCap) {
        for (int i = 1; i < 6; ++i) {
            if (std::fabs(st.settings.targetCapHz - kCapOptions[i]) < 0.5) { customCap = false; break; }
        }
    }
    DrawTextStr(ctx, dw, L.compact ? L"CAP" : L"VRR CAP", fmtMicro_, { capLblX, L.controlRibbon.y, capLblW, L.controlRibbon.h },
                customCap ? pal_.teal : pal_.muted);
    for (int i = 0; i < 6; ++i) {
        const RectF& r = L.capChips[i];
        ControlId cid = static_cast<ControlId>(static_cast<int>(ControlId::CapChip0) + i);
        bool sel = (i == 0 && (st.settings.targetCapHz <= 0.0 || customCap)) || (i > 0 && std::fabs(st.settings.targetCapHz - kCapOptions[i]) < 0.5);
        bool hov = (st.hoveredControl == cid);
        std::wstring lbl = (i == 0)
            ? (customCap ? (FmtFloat(st.settings.targetCapHz, 1) + L"★") : (std::to_wstring(static_cast<int>(std::llround(st.monitor.refreshHz))) + L" NAT"))
            : std::to_wstring(static_cast<int>(kCapOptions[i]));
        uint32_t bg = sel ? ((customCap && i == 0) ? pal_.tealDim : pal_.amberDim) : (hov ? pal_.well : pal_.canvas);
        uint32_t bd = sel ? ((customCap && i == 0) ? pal_.teal : pal_.amber) : pal_.rule;
        DrawRoundRect(ctx, r, 2.0f, bg, 1.0f, bd, 1.0f);
        DrawTextStr(ctx, dw, lbl, fmtMicro_, r, sel ? pal_.ink : pal_.ink2, 1.0f,
                    DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
    }

    if (L.sceneChip.w > 0) {
        const wchar_t* sNames[3] = { L"VERNIER HORIZON", L"DEEP SPACE", L"FPS SIGHTLINE" };
        bool hov = (st.hoveredControl == ControlId::SceneChip);
        DrawRoundRect(ctx, L.sceneChip, 2.0f, hov ? pal_.well : pal_.canvas, 1.0f, pal_.rule, 1.0f);
        DrawTextStr(ctx, dw, sNames[std::clamp(st.settings.sceneIndex, 0, 2)], fmtMicro_, L.sceneChip, pal_.ink2, 1.0f,
                    DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }
    if (L.modeChip.w > 0) {
        const wchar_t* mNames[3] = { L"SPLIT A/B", L"FULL RAW", L"FULL SMOOTH" };
        bool hov = (st.hoveredControl == ControlId::ModeChip);
        DrawRoundRect(ctx, L.modeChip, 2.0f, hov ? pal_.well : pal_.canvas, 1.0f, pal_.rule, 1.0f);
        DrawTextStr(ctx, dw, mNames[std::clamp(st.settings.viewMode, 0, 2)], fmtMicro_, L.modeChip, pal_.ink2, 1.0f,
                    DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }
    if (L.sweepChip.w > 0) {
        bool hov = (st.hoveredControl == ControlId::SweepChip);
        DrawRoundRect(ctx, L.sweepChip, 2.0f, st.sweepActive ? pal_.tealDim : (hov ? pal_.well : pal_.canvas), 1.0f,
                      st.sweepActive ? pal_.teal : pal_.rule, 1.0f);
        DrawTextStr(ctx, dw, st.sweepActive ? L"STOP SWEEP" : L"AUTO SWEEP", fmtMicro_, L.sweepChip,
                    st.sweepActive ? pal_.ink : pal_.ink2, 1.0f,
                    DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    // Bottom Left: Scanout Phase Polar Clock
    DrawLine(ctx, L.benchLeft.right() - 0.5f, L.benchLeft.y, L.benchLeft.right() - 0.5f, L.benchLeft.bottom(), pal_.rule, 1.0f);
    DrawTextStr(ctx, dw, L"SCANOUT PHASE CLOCK", fmtMicro_,
                { 18.0f, L.benchLeft.y + 10.0f, 180.0f, 18.0f }, pal_.ink2);
    DrawTextStr(ctx, dw, L"VBLANK " + FmtFloat(st.vblankPeriodMs, 3) + L" ms", fmtMicro_,
                { L.benchLeft.right() - 138.0f, L.benchLeft.y + 10.0f, 122.0f, 18.0f }, pal_.muted, 1.0f,
                DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
    DrawPolarClock(ctx, dw, st);

    // Bottom Right: Open hairline-divided KPIs (zero card boxes!)
    const wchar_t* kpiLbl[4] = { L"MEASURED POLLING", L"PKTS / FRAME", L"RAW RIPPLE", L"RESAMPLED RIPPLE" };
    bool hasData = (st.effectivePollHz > 0.5);
    std::wstring kpiVal[4] = {
        hasData ? FmtFloat(st.effectivePollHz, 1) : L"—",
        hasData ? FmtFloat(st.pktsPerFrame, 3) : L"—",
        hasData ? FmtFloat(st.rawRipplePct, 2) : L"—",
        hasData ? FmtFloat(st.resampledRipplePct, 2) : L"—"
    };
    std::wstring bucketSummary = L"";
    if (hasData && !st.bucketHistory.empty()) {
        int bMin = *std::min_element(st.bucketHistory.begin(), st.bucketHistory.end());
        int bMax = *std::max_element(st.bucketHistory.begin(), st.bucketHistory.end());
        if (bMin == bMax) bucketSummary = L"lock " + std::to_wstring(bMin) + L":1";
        else bucketSummary = std::to_wstring(bMin) + L"/" + std::to_wstring(bMax) + L" pkts";
    }
    std::wstring kpiUnit[4] = {
        hasData ? L"Hz" : L"",
        bucketSummary,
        hasData ? L"%" : L"",
        hasData ? L"%" : L""
    };
    uint32_t kpiCol[4] = {
        hasData ? pal_.ink : pal_.muted,
        hasData ? (st.rawRipplePct > 1.0 ? pal_.amber : pal_.teal) : pal_.muted,
        hasData ? (st.rawRipplePct > 12.0 ? pal_.red : (st.rawRipplePct > 1.0 ? pal_.amber : pal_.teal)) : pal_.muted,
        hasData ? pal_.teal : pal_.muted
    };

    for (int i = 0; i < 4; ++i) {
        const RectF& r = L.kpiRects[i];
        if (i > 0) DrawLine(ctx, r.x - 10.0f, r.y + 6.0f, r.x - 10.0f, r.bottom() - 8.0f, pal_.rule, 1.0f);
        DrawTextStr(ctx, dw, kpiLbl[i], fmtMicro_, { r.x, r.y, r.w - 8.0f, 16.0f }, pal_.muted);
        const auto& vf = L.compact ? fmtKpi_ : fmtHero_;
        float vw = DrawTextStr(ctx, dw, kpiVal[i], vf, { r.x, r.y + 18.0f, r.w - 8.0f, 40.0f },
                               kpiCol[i], 1.0f, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
        if (!kpiUnit[i].empty() && r.w > vw + 26.0f) {
            DrawTextStr(ctx, dw, kpiUnit[i], fmtMicro_, { r.x + vw + 8.0f, r.y + 34.0f, r.w - vw - 14.0f, 18.0f },
                        pal_.ink2, 1.0f, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
        }
    }
    DrawLine(ctx, L.kpiRects[0].x, L.kpiRects[0].bottom() + 2.0f, L.kpiRects[3].right(), L.kpiRects[0].bottom() + 2.0f, pal_.rule, 1.0f);

    DrawBucketStrip(ctx, dw, st);
    DrawVelocityTrace(ctx, dw, st);
}

void UiRenderer::DrawPolarClock(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, const RenderState& st) {
    const RectF& a = st.layout.polarClockArea;
    float cx = a.cx();
    float cy = a.cy() + 2.0f;
    float r = std::max(44.0f, std::min(a.w, a.h) * 0.455f);

    br_->SetColor(C(pal_.well));
    ctx->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), br_.Get());
    br_->SetColor(C(pal_.rule));
    ctx->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), br_.Get(), 1.0f);
    br_->SetColor(C(pal_.ruleSoft));
    ctx->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r * 0.72f, r * 0.72f), br_.Get(), 1.0f);
    ctx->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r * 0.44f, r * 0.44f), br_.Get(), 1.0f);

    // Degree ticks
    for (int deg = 0; deg < 360; deg += 15) {
        float ang = (deg - 90.0f) * kPi / 180.0f;
        float tLen = (deg % 90 == 0) ? 10.0f : ((deg % 30 == 0) ? 6.0f : 3.5f);
        DrawLine(ctx, cx + std::cos(ang) * (r - tLen), cy + std::sin(ang) * (r - tLen),
                 cx + std::cos(ang) * (r - 1.0f), cy + std::sin(ang) * (r - 1.0f),
                 (deg % 90 == 0) ? pal_.ink2 : pal_.muted, 1.0f);
    }

    // Cardinal labels outside ring
    DrawTextStr(ctx, dw, L"0° VBLANK", fmtMicro_, { cx - 44.0f, cy - r - 18.0f, 88.0f, 15.0f },
                pal_.teal, 1.0f, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    DrawTextStr(ctx, dw, L"180°", fmtMicro_, { cx - 22.0f, cy + r + 3.0f, 44.0f, 15.0f },
                pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    if (a.w > r * 2.0f + 56.0f) {
        DrawTextStr(ctx, dw, L"90°", fmtMicro_, { cx + r + 4.0f, cy - 8.0f, 30.0f, 16.0f }, pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_LEADING);
        DrawTextStr(ctx, dw, L"270°", fmtMicro_, { cx - r - 34.0f, cy - 8.0f, 30.0f, 16.0f }, pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);
    }

    // VBlank meridian
    DrawLine(ctx, cx, cy - r - 3.0f, cx, cy - r * 0.45f, pal_.teal, 1.8f);

    // Recent packet arrival phase ticks (radial orbiting marks)
    size_t n = st.packetPhasesDeg.size();
    for (size_t i = 0; i < n; ++i) {
        float fade = 0.18f + 0.82f * (static_cast<float>(i + 1) / static_cast<float>(n));
        float ang = (static_cast<float>(st.packetPhasesDeg[i]) - 90.0f) * kPi / 180.0f;
        bool accent = (i % 6 == 0);
        float r0 = r * (accent ? 0.56f : 0.72f);
        float r1 = r - 11.0f;
        DrawLine(ctx, cx + std::cos(ang) * r0, cy + std::sin(ang) * r0,
                 cx + std::cos(ang) * r1, cy + std::sin(ang) * r1,
                 accent ? pal_.amber : pal_.teal, (i + 4 >= n) ? 2.0f : 1.1f, fade);
    }

    // Outer-track precession pointer (never crosses center text!)
    if (st.effectivePollHz > 0.5) {
        float pa = (static_cast<float>(st.precessionDeg) - 90.0f) * kPi / 180.0f;
        float px = cx + std::cos(pa) * (r - 5.0f);
        float py = cy + std::sin(pa) * (r - 5.0f);
        br_->SetColor(C(pal_.ink));
        ctx->FillEllipse(D2D1::Ellipse(D2D1::Point2F(px, py), 4.0f, 4.0f), br_.Get());
        br_->SetColor(C(pal_.amber));
        ctx->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(px, py), 6.2f, 6.2f), br_.Get(), 1.4f);
    }

    // Clean central readout inside inner ring
    DrawTextStr(ctx, dw, L"BEAT FREQ", fmtMicro_, { cx - 50.0f, cy - 18.0f, 100.0f, 14.0f },
                pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    std::wstring beatStr = (st.effectivePollHz > 0.5) ? (FmtFloat(st.beatHz, 2) + L" Hz") : L"—";
    DrawTextStr(ctx, dw, beatStr, fmtTitle_, { cx - 56.0f, cy - 2.0f, 112.0f, 22.0f },
                (st.effectivePollHz > 0.5 && st.beatHz < 0.2) ? pal_.teal : pal_.ink, 1.0f,
                DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
}

void UiRenderer::DrawBucketStrip(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, const RenderState& st) {
    const RectF& r = st.layout.bucketStrip;
    FillRect(ctx, r, pal_.well);
    StrokeRect(ctx, r, pal_.rule, 1.0f);

    std::wstring bTitle = (r.w < 540.0f) ? L"BUCKET STREAM (48F)" : L"PACKETS / FRAME BUCKET STREAM (LAST 48 VBLANKS)";
    DrawTextStr(ctx, dw, bTitle, fmtMicro_,
                { r.x + 12.0f, r.y + 6.0f, std::max(100.0f, r.w - 208.0f), 18.0f }, pal_.ink2);
    bool patLocked = (st.effectivePollHz > 0.5 && st.rawRipplePct < 0.1);
    DrawTextStr(ctx, dw, L"PATTERN: " + Widen(st.bucketPattern), fmtMicro_,
                { r.right() - 196.0f, r.y + 6.0f, 184.0f, 18.0f }, patLocked ? pal_.teal : pal_.amber, 1.0f,
                DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);

    float ix = r.x + 14.0f, iy = r.y + 28.0f;
    float iw = r.w - 28.0f, ih = std::max(18.0f, r.h - 46.0f);
    if (st.bucketHistory.empty()) {
        DrawTextStr(ctx, dw, L"Awaiting live input or Calibration Sweep", fmtMicro_,
                    { ix, iy, iw, ih }, pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        return;
    }

    int maxVal = std::max(2, *std::max_element(st.bucketHistory.begin(), st.bucketHistory.end()));
    int minVal = *std::min_element(st.bucketHistory.begin(), st.bucketHistory.end());
    const size_t slots = 48;
    float gap = 3.0f;
    float bw = (iw - gap * (slots - 1)) / static_cast<float>(slots);
    size_t start = st.bucketHistory.size() > slots ? st.bucketHistory.size() - slots : 0;
    size_t count = st.bucketHistory.size() - start;

    for (size_t i = 0; i < count; ++i) {
        int val = st.bucketHistory[start + i];
        bool isSpike = (maxVal > minVal && val == maxVal);
        float frac = std::clamp(static_cast<float>(val) / static_cast<float>(maxVal + 1), 0.14f, 1.0f);
        float bh = ih * frac;
        float bx = ix + (slots - count + i) * (bw + gap);
        float by = iy + ih - bh;
        FillRect(ctx, { bx, by, bw, bh }, isSpike ? pal_.amber : pal_.tealDim);
        FillRect(ctx, { bx, by, bw, 2.0f }, isSpike ? pal_.amber : pal_.teal);
        if (bw >= 11.0f && (i % 4 == 0 || isSpike)) {
            DrawTextStr(ctx, dw, std::to_wstring(val), fmtMicro_,
                        { bx - 3.0f, iy + ih + 1.0f, bw + 6.0f, 15.0f },
                        isSpike ? pal_.amber : pal_.muted, 1.0f,
                        DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
        }
    }
}

void UiRenderer::DrawVelocityTrace(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, const RenderState& st) {
    const RectF& r = st.layout.velocityTrace;
    FillRect(ctx, r, pal_.well);
    StrokeRect(ctx, r, pal_.rule, 1.0f);

    std::wstring vTitle = (r.w < 540.0f) ? L"VELOCITY RIPPLE TRACE" : L"ANGULAR VELOCITY RIPPLE TRACE (RAW vs SUB-FRAME QPC)";
    DrawTextStr(ctx, dw, vTitle, fmtMicro_,
                { r.x + 12.0f, r.y + 6.0f, std::max(100.0f, r.w - 246.0f), 18.0f }, pal_.ink2);
    std::wstring legend = L"— RAW " + FmtFloat(st.rawRipplePct, 1) + L"%   — RESAMPLED " + FmtFloat(st.resampledRipplePct, 2) + L"%";
    DrawTextStr(ctx, dw, legend, fmtMicro_,
                { r.right() - 238.0f, r.y + 6.0f, 226.0f, 18.0f }, pal_.ink2, 1.0f,
                DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);

    float gx = r.x + 48.0f, gy = r.y + 30.0f;
    float gw = r.w - 64.0f, gh = std::max(24.0f, r.h - 42.0f);
    float midY = gy + gh * 0.5f;

    float range = static_cast<float>(std::max(20.0, std::ceil(std::max(st.rawRipplePct, 15.0) * 0.7 / 10.0) * 10.0));
    DrawLine(ctx, gx, gy, gx + gw, gy, pal_.ruleSoft, 1.0f);
    DrawLine(ctx, gx, midY, gx + gw, midY, pal_.rule, 1.0f);
    DrawLine(ctx, gx, gy + gh, gx + gw, gy + gh, pal_.ruleSoft, 1.0f);

    DrawTextStr(ctx, dw, L"+" + std::to_wstring(static_cast<int>(range)) + L"%", fmtMicro_, { r.x + 6.0f, gy - 7.0f, 38.0f, 14.0f }, pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
    DrawTextStr(ctx, dw, L"0%", fmtMicro_, { r.x + 6.0f, midY - 7.0f, 38.0f, 14.0f }, pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
    DrawTextStr(ctx, dw, L"-" + std::to_wstring(static_cast<int>(range)) + L"%", fmtMicro_, { r.x + 6.0f, gy + gh - 7.0f, 38.0f, 14.0f }, pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);

    if (st.rawVelTrace.size() < 2) {
        DrawTextStr(ctx, dw, L"Awaiting live input or Calibration Sweep", fmtMicro_,
                    { gx, gy + 4.0f, gw, std::max(16.0f, (midY - gy) - 8.0f) }, pal_.muted, 1.0f,
                    DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        return;
    }

    auto valToY = [&](double v) {
        float n = std::clamp(static_cast<float>(v) / range, -1.0f, 1.0f);
        return midY - n * (gh * 0.46f);
    };

    // Step-plot for raw bucketed velocity (Amber)
    size_t n = st.rawVelTrace.size();
    for (size_t i = 0; i + 1 < n; ++i) {
        float x0 = gx + gw * (static_cast<float>(i) / static_cast<float>(n - 1));
        float x1 = gx + gw * (static_cast<float>(i + 1) / static_cast<float>(n - 1));
        float y0 = valToY(st.rawVelTrace[i]);
        float y1 = valToY(st.rawVelTrace[i + 1]);
        DrawLine(ctx, x0, y0, x1, y0, pal_.amber, 1.8f);
        DrawLine(ctx, x1, y0, x1, y1, pal_.amber, 1.2f);
    }

    // Smooth curve for resampled velocity (Teal)
    size_t nr = st.resampledVelTrace.size();
    for (size_t i = 0; i + 1 < nr; ++i) {
        float x0 = gx + gw * (static_cast<float>(i) / static_cast<float>(nr - 1));
        float x1 = gx + gw * (static_cast<float>(i + 1) / static_cast<float>(nr - 1));
        DrawLine(ctx, x0, valToY(st.resampledVelTrace[i]), x1, valToY(st.resampledVelTrace[i + 1]), pal_.teal, 1.8f);
    }
}

void UiRenderer::DrawHarmonicMatrix(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, const RenderState& st) {
    const auto& L = st.layout;
    DrawTextStr(ctx, dw, L"HARMONIC POLLING × VRR CAP MATRIX", fmtTitle_,
                { L.matrixHeader.x, L.matrixHeader.y, 460.0f, 24.0f }, pal_.ink);
    DrawTextStr(ctx, dw, L"Exact packet-bucket velocity ripple & beat frequency calculated for your display. Click any cell to apply live.",
                fmtUi_, { L.matrixHeader.x, L.matrixHeader.y + 24.0f, std::max(240.0f, L.matrixHeader.w - 380.0f), 22.0f }, pal_.ink2);
    if (L.matrixHeader.w >= 760.0f) {
        DrawTextStr(ctx, dw, L"■ LOCK 0%   ■ SMOOTH <5%   ■ JUDDER 5–22%   ■ SEVERE >22%", fmtMicro_,
                    { L.matrixHeader.right() - 372.0f, L.matrixHeader.y + 24.0f, 372.0f, 22.0f }, pal_.muted, 1.0f,
                    DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    // Matrix container
    FillRect(ctx, L.matrixGridArea, pal_.surface);
    StrokeRect(ctx, L.matrixGridArea, pal_.rule, 1.0f);

    double capCols[7] = { st.monitor.refreshHz > 1.0 ? st.monitor.refreshHz : 165.06, 160.0, 144.0, 120.0, 100.0, 90.0, 60.0 };
    const float rowHeaderW = 74.0f;
    const float colHeaderH = 38.0f;
    float cellW = (L.matrixGridArea.w - rowHeaderW - 6.0f) / 7.0f;
    float cellH = (L.matrixGridArea.h - colHeaderH - 6.0f) / 7.0f;

    DrawTextStr(ctx, dw, L"POLL \\ HZ", fmtMicro_,
                { L.matrixGridArea.x + 6.0f, L.matrixGridArea.y + 6.0f, rowHeaderW - 8.0f, colHeaderH - 8.0f },
                pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    for (int c = 0; c < 7; ++c) {
        RectF hdr = { L.matrixGridArea.x + rowHeaderW + c * cellW, L.matrixGridArea.y + 4.0f, cellW, colHeaderH - 6.0f };
        std::wstring ch = FmtFloat(capCols[c], c == 0 ? 1 : 0) + L" Hz";
        if (c == 0) {
            DrawTextStr(ctx, dw, ch, fmtMicro_, { hdr.x, hdr.y, hdr.w, 17.0f },
                        pal_.teal, 1.0f, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
            DrawTextStr(ctx, dw, L"● NATIVE", fmtMicro_, { hdr.x, hdr.y + 15.0f, hdr.w, 14.0f },
                        pal_.teal, 0.85f, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        } else {
            DrawTextStr(ctx, dw, ch, fmtMicro_, hdr,
                        pal_.ink2, 1.0f, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
        }
    }

    for (int r = 0; r < 7; ++r) {
        DrawTextStr(ctx, dw, std::to_wstring(kMatrixPolls[r]) + L" Hz", fmtMonoSm_,
                    { L.matrixGridArea.x + 4.0f, L.matrixGridArea.y + colHeaderH + r * cellH, rowHeaderW - 8.0f, cellH },
                    pal_.ink2, 1.0f, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
    }

    for (size_t i = 0; i < L.matrixCells.size(); ++i) {
        const auto& mc = L.matrixCells[i];
        HarmonicCell h = ComputeHarmonic(mc.pollHz, mc.capHz);
        uint32_t bg = pal_.well;
        uint32_t valCol = pal_.ink;
        if (h.rawRipplePct < 0.05) {
            bg = st.settings.lightTheme ? 0xC8EAE3 : 0x0F3D36;      // Exact LOCK (Teal)
            valCol = pal_.teal;
        } else if (h.rawRipplePct <= 5.0) {
            bg = st.settings.lightTheme ? 0xDFEBE9 : 0x112524;      // Smooth <5% (Cool Slate-Teal)
            valCol = st.settings.lightTheme ? 0x165E52 : 0xA8DDD4;
        } else if (h.rawRipplePct <= 22.0) {
            bg = st.settings.lightTheme ? 0xF3E4C1 : 0x3A290E;      // Perceptible Judder 5-22% (Amber)
            valCol = pal_.amber;
        } else {
            bg = st.settings.lightTheme ? 0xF0CECC : 0x3A1919;      // Severe >22% (Vermilion)
            valCol = pal_.red;
        }

        bool isActive = (st.settings.simPollHz == mc.pollHz || (st.settings.simPollHz == 0 && std::fabs(st.effectivePollHz - mc.pollHz) < mc.pollHz * 0.15))
                        && std::fabs((st.settings.targetCapHz <= 0.0 ? st.monitor.refreshHz : st.settings.targetCapHz) - mc.capHz) < 1.5;
        ControlId cid = static_cast<ControlId>(static_cast<int>(ControlId::MatrixCellBase) + static_cast<int>(i));
        bool hov = (st.hoveredControl == cid);

        FillRect(ctx, mc.rect, bg, hov ? 1.0f : 0.94f);
        StrokeRect(ctx, mc.rect, isActive ? pal_.ink : (hov ? pal_.teal : pal_.ruleSoft), isActive ? 2.0f : 1.0f);

        std::wstring rip = FmtFloat(h.rawRipplePct, h.rawRipplePct < 1.0 ? 2 : 1) + L"%";
        DrawTextStr(ctx, dw, rip, fmtMonoSm_, { mc.rect.x + 2, mc.rect.y + mc.rect.h * 0.16f, mc.rect.w - 4, 20.0f },
                    valCol, 1.0f, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
        std::wstring sub = (h.rawRipplePct < 0.05)
            ? (L"LOCK " + std::to_wstring(h.bucketLow) + L":1")
            : (std::to_wstring(h.bucketLow) + L"/" + std::to_wstring(h.bucketHigh) + L" · " + FmtFloat(h.beatHz, 1) + L"Hz");
        if (mc.rect.h > 44.0f) {
            DrawTextStr(ctx, dw, sub, fmtMicro_, { mc.rect.x + 2, mc.rect.y + mc.rect.h * 0.52f, mc.rect.w - 4, 16.0f },
                        pal_.ink2, 1.0f, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
        }
    }

    // Sweet Spot Sidebar
    FillRect(ctx, L.matrixSweetSpots, pal_.surface);
    StrokeRect(ctx, L.matrixSweetSpots, pal_.rule, 1.0f);
    double refPoll = st.settings.simPollHz > 0 ? st.settings.simPollHz : (st.effectivePollHz > 10.0 ? st.effectivePollHz : 1000.0);
    DrawTextStr(ctx, dw, L"TOP 3 SWEET-SPOT CAPS", fmtMicro_,
                { L.matrixSweetSpots.x + 14.0f, L.matrixSweetSpots.y + 14.0f, L.matrixSweetSpots.w - 28.0f, 18.0f }, pal_.teal);

    auto spots = FindSweetSpots(refPoll, st.monitor.refreshHz > 1.0 ? st.monitor.refreshHz : 165.06, 60.0, 3);
    for (size_t i = 0; i < 3 && i < spots.size(); ++i) {
        const RectF& brRect = L.sweetSpotBtn[i];
        ControlId cid = static_cast<ControlId>(static_cast<int>(ControlId::SweetSpot0) + static_cast<int>(i));
        bool hov = (st.hoveredControl == cid);
        DrawRoundRect(ctx, brRect, 2.0f, hov ? pal_.tealDim : pal_.well, 1.0f, hov ? pal_.teal : pal_.rule, 1.0f);
        DrawTextStr(ctx, dw, L"#" + std::to_wstring(i + 1) + L"  " + FmtFloat(spots[i].capHz, 2) + L" Hz CAP", fmtTitle_,
                    { brRect.x + 12.0f, brRect.y + 10.0f, brRect.w - 24.0f, 22.0f }, pal_.ink, 1.0f,
                    DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
        DrawTextStr(ctx, dw, Widen(spots[i].reason), fmtMicro_,
                    { brRect.x + 12.0f, brRect.y + 34.0f, brRect.w - 24.0f, 18.0f }, pal_.teal);
        DrawTextStr(ctx, dw, L"Ripple " + FmtFloat(spots[i].rawRipplePct, 2) + L"%  ·  " + FmtFloat(spots[i].pktsPerFrame, 2) + L" pkts/f",
                    fmtMicro_, { brRect.x + 12.0f, brRect.y + 54.0f, brRect.w - 24.0f, 18.0f }, pal_.ink2, 1.0f,
                    DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
    }

    std::wstring hovNote = L"Calculated for " + FmtFloat(refPoll, 0) + L" Hz polling\nClick any cell or sweet spot to apply live.";
    int hid = static_cast<int>(st.hoveredControl);
    if (hid >= static_cast<int>(ControlId::MatrixCellBase) && hid < static_cast<int>(ControlId::MatrixCellBase) + static_cast<int>(L.matrixCells.size())) {
        const auto& hc = L.matrixCells[hid - static_cast<int>(ControlId::MatrixCellBase)];
        HarmonicCell hh = ComputeHarmonic(hc.pollHz, hc.capHz);
        hovNote = L"Preview: " + std::to_wstring(hc.pollHz) + L" Hz → " + FmtFloat(hc.capHz, 1) + L" Hz\nRipple "
                  + FmtFloat(hh.rawRipplePct, 2) + L"%  ·  Beat " + FmtFloat(hh.beatHz, 2) + L" Hz";
    }
    DrawTextStr(ctx, dw, hovNote, fmtMicro_,
                { L.matrixSweetSpots.x + 14.0f, L.matrixSweetSpots.bottom() - 48.0f, L.matrixSweetSpots.w - 28.0f, 36.0f },
                (hid >= static_cast<int>(ControlId::MatrixCellBase)) ? pal_.teal : pal_.muted);
}

void UiRenderer::DrawStickPlot(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, const RectF& area, const wchar_t* title,
                               float curX, float curY, uint8_t rawX, uint8_t rawY,
                               const float sectorMax[36], const std::vector<Vec2f>& trail,
                               const StickStats& stats, bool connected) {
    FillRect(ctx, area, pal_.surface);
    StrokeRect(ctx, area, pal_.rule, 1.0f);
    DrawTextStr(ctx, dw, title, fmtMicro_, { area.x + 14.0f, area.y + 10.0f, area.w - 130.0f, 18.0f }, pal_.ink2);
    DrawTextStr(ctx, dw, L"ERR " + FmtFloat(stats.circularityErrorPct, 1) + L"%", fmtMicro_,
                { area.right() - 104.0f, area.y + 10.0f, 90.0f, 18.0f },
                stats.circularityErrorPct > 8.0 ? pal_.amber : pal_.teal, 1.0f,
                DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);

    float cx = area.cx();
    float cy = area.y + area.h * 0.50f;
    float r = std::max(36.0f, std::min(area.w, area.h - 70.0f) * 0.42f);

    br_->SetColor(C(pal_.well));
    ctx->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), br_.Get());
    br_->SetColor(C(pal_.rule));
    ctx->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), br_.Get(), 1.0f);
    br_->SetColor(C(pal_.ruleSoft));
    ctx->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r * 0.50f, r * 0.50f), br_.Get(), 1.0f);
    ctx->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r * 0.10f, r * 0.10f), br_.Get(), 1.0f);
    DrawLine(ctx, cx - r, cy, cx + r, cy, pal_.ruleSoft, 1.0f);
    DrawLine(ctx, cx, cy - r, cx, cy + r, pal_.ruleSoft, 1.0f);

    // Outer circularity envelope
    for (int i = 0; i < 36; ++i) {
        if (sectorMax[i] > 0.7f) {
            float a = (static_cast<float>(i) + 0.5f) * (2.0f * kPi / 36.0f);
            float rr = r * std::min(sectorMax[i], 1.18f);
            uint32_t sc = (std::fabs(sectorMax[i] - 1.0f) < 0.08f) ? pal_.teal : pal_.amber;
            DrawLine(ctx, cx + std::cos(a) * r, cy + std::sin(a) * r,
                     cx + std::cos(a) * rr, cy + std::sin(a) * rr, sc, 3.0f);
        }
    }

    // Recent path trail
    for (size_t i = 1; i < trail.size(); ++i) {
        float fade = static_cast<float>(i) / static_cast<float>(trail.size());
        DrawLine(ctx, cx + trail[i - 1].x * r, cy + trail[i - 1].y * r,
                 cx + trail[i].x * r, cy + trail[i].y * r, pal_.teal, 1.1f, fade * 0.7f);
    }

    if (connected) {
        float px = cx + std::clamp(curX, -1.1f, 1.1f) * r;
        float py = cy + std::clamp(curY, -1.1f, 1.1f) * r;
        DrawLine(ctx, cx, cy, px, py, pal_.amber, 1.2f, 0.7f);
        br_->SetColor(C(pal_.ink));
        ctx->FillEllipse(D2D1::Ellipse(D2D1::Point2F(px, py), 5.0f, 5.0f), br_.Get());
    }

    double driftPctX = ((static_cast<double>(rawX) - 127.5) / 127.5) * 100.0;
    double driftPctY = ((static_cast<double>(rawY) - 127.5) / 127.5) * 100.0;
    std::wostringstream foot;
    foot << L"ADC (" << static_cast<int>(rawX) << L"," << static_cast<int>(rawY)
         << L")  ·  Δ (" << (driftPctX >= 0 ? L"+" : L"") << FmtFloat(driftPctX, 1) << L"%,"
         << (driftPctY >= 0 ? L"+" : L"") << FmtFloat(driftPctY, 1) << L"%)  ·  "
         << stats.rimSectorsFilled << L"/36 rim";
    DrawTextStr(ctx, dw, foot.str(), fmtMicro_, { area.x + 8.0f, area.bottom() - 26.0f, area.w - 16.0f, 18.0f },
                pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
}

void UiRenderer::DrawControllerView(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, const RenderState& st) {
    const auto& L = st.layout;
    const auto& c = st.controller;
    DrawTextStr(ctx, dw, L"CONTROLLER MICROSCOPE", fmtTitle_,
                { L.ctrlHeader.x, L.ctrlHeader.y, 400.0f, 24.0f }, pal_.ink);
    std::wostringstream sub;
    if (c.connected) {
        sub << c.name << L"  ·  " << c.transport << L"  ·  VID 0x" << std::hex << std::uppercase << std::setw(4) << std::setfill(L'0')
            << c.vid << L" PID 0x" << std::setw(4) << c.pid << std::dec
            << L"  ·  " << FmtFloat(c.pollHz, 1) << L" Hz (" << FmtFloat(c.meanIntervalMs, 3) << L" ms)";
    } else {
        sub << L"Connect a Sony DualSense / DualSense Edge or XInput controller via USB to inspect live HID timing.";
    }
    DrawTextStr(ctx, dw, sub.str(), fmtUi_,
                { L.ctrlHeader.x, L.ctrlHeader.y + 24.0f, std::max(200.0f, L.ctrlBtnReset.x - L.ctrlHeader.x - 16.0f), 22.0f },
                c.connected ? pal_.teal : pal_.ink2, 1.0f, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);

    DrawRoundRect(ctx, L.ctrlBtnReset, 2.0f, st.hoveredControl == ControlId::CtrlReset ? pal_.well : pal_.surface, 1.0f, pal_.rule, 1.0f);
    DrawTextStr(ctx, dw, L"RESET RIM", fmtMicro_, L.ctrlBtnReset, pal_.ink2, 1.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
    DrawRoundRect(ctx, L.ctrlBtnRescan, 2.0f, st.hoveredControl == ControlId::CtrlRescan ? pal_.tealDim : pal_.surface, 1.0f, pal_.teal, 1.0f);
    DrawTextStr(ctx, dw, L"RESCAN HID", fmtMicro_, L.ctrlBtnRescan, pal_.ink, 1.0f, DWRITE_TEXT_ALIGNMENT_CENTER);

    DrawStickPlot(ctx, dw, L.ctrlLeftStick, L"LEFT STICK CIRCULARITY", c.lx, c.ly, c.rawLx, c.rawLy, c.leftSectorMax, c.leftTrail, c.leftStats, c.connected);
    DrawStickPlot(ctx, dw, L.ctrlRightStick, L"RIGHT STICK CIRCULARITY", c.rx, c.ry, c.rawRx, c.rawRy, c.rightSectorMax, c.rightTrail, c.rightStats, c.connected);

    // Triggers & Beat Summary
    FillRect(ctx, L.ctrlTriggers, pal_.surface);
    StrokeRect(ctx, L.ctrlTriggers, pal_.rule, 1.0f);
    DrawTextStr(ctx, dw, L"TRIGGERS & DISPLAY BEAT", fmtMicro_, { L.ctrlTriggers.x + 14.0f, L.ctrlTriggers.y + 10.0f, L.ctrlTriggers.w - 28.0f, 18.0f }, pal_.ink2);

    auto drawBar = [&](float y, const wchar_t* lbl, float frac, uint32_t col) {
        DrawTextStr(ctx, dw, lbl, fmtMicro_, { L.ctrlTriggers.x + 14.0f, y, 36.0f, 18.0f }, pal_.muted);
        RectF track = { L.ctrlTriggers.x + 54.0f, y + 4.0f, L.ctrlTriggers.w - 110.0f, 10.0f };
        FillRect(ctx, track, pal_.well);
        FillRect(ctx, { track.x, track.y, track.w * std::clamp(frac, 0.0f, 1.0f), track.h }, col);
        DrawTextStr(ctx, dw, std::to_wstring(static_cast<int>(std::lround(frac * 100.0f))) + L"%", fmtMicro_,
                    { track.right() + 6.0f, y, 42.0f, 18.0f }, pal_.ink2, 1.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
    };
    drawBar(L.ctrlTriggers.y + 42.0f, L"L2", c.l2, pal_.amber);
    drawBar(L.ctrlTriggers.y + 72.0f, L"R2", c.r2, pal_.teal);

    HarmonicCell padBeat = ComputeHarmonic(c.pollHz, st.monitor.refreshHz);
    float ty = L.ctrlTriggers.y + 114.0f;
    auto infoRow = [&](const wchar_t* k, const std::wstring& v, uint32_t col) {
        DrawTextStr(ctx, dw, k, fmtMicro_, { L.ctrlTriggers.x + 14.0f, ty, 120.0f, 20.0f }, pal_.muted);
        DrawTextStr(ctx, dw, v, fmtMonoSm_, { L.ctrlTriggers.x + 120.0f, ty, L.ctrlTriggers.w - 134.0f, 20.0f },
                    col, 1.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
        ty += 26.0f;
    };
    infoRow(L"REPORTS", std::to_wstring(c.totalReports), pal_.ink);
    infoRow(L"JITTER P99", FmtFloat(c.jitterP99Ms, 3) + L" ms", pal_.ink);
    infoRow(L"BATTERY", c.connected && c.isDualSense ? (std::to_wstring(c.batteryPct) + (c.charging ? L"% CHG" : L"%")) : L"—", pal_.ink);
    infoRow(L"PAD→OLED BEAT", c.pollHz > 1.0 ? (FmtFloat(padBeat.beatHz, 2) + L" Hz") : L"—", pal_.amber);
    infoRow(L"PKTS / VBLANK", c.pollHz > 1.0 ? FmtFloat(padBeat.pktsPerFrame, 2) : L"—", pal_.teal);

    // Actionable Display-Sync Recommendation
    if (c.pollHz > 10.0) {
        auto padSpots = FindSweetSpots(c.pollHz, st.monitor.refreshHz > 1.0 ? st.monitor.refreshHz : 165.06, 60.0, 1);
        if (!padSpots.empty()) {
            RectF recBox = { L.ctrlTriggers.x + 14.0f, L.ctrlTriggers.bottom() - 62.0f, L.ctrlTriggers.w - 28.0f, 48.0f };
            DrawRoundRect(ctx, recBox, 2.0f, pal_.well, 1.0f, pal_.tealDim, 1.0f);
            DrawTextStr(ctx, dw, L"BEST SYNC CAP FOR PAD", fmtMicro_,
                        { recBox.x + 10.0f, recBox.y + 6.0f, recBox.w - 20.0f, 15.0f }, pal_.teal);
            DrawTextStr(ctx, dw, FmtFloat(padSpots[0].capHz, 2) + L" Hz  (" + Widen(padSpots[0].reason) + L")",
                        fmtMicro_, { recBox.x + 10.0f, recBox.y + 23.0f, recBox.w - 20.0f, 18.0f },
                        pal_.ink, 1.0f, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
        }
    }

    // Polling interval histogram with Y-axis ms scale & mean hairline
    FillRect(ctx, L.ctrlHistogram, pal_.surface);
    StrokeRect(ctx, L.ctrlHistogram, pal_.rule, 1.0f);
    DrawTextStr(ctx, dw, L"HID REPORT INTERVAL STREAM (ms)", fmtMicro_,
                { L.ctrlHistogram.x + 14.0f, L.ctrlHistogram.y + 8.0f, 280.0f, 18.0f }, pal_.ink2);
    if (!c.recentIntervalsMs.empty()) {
        float hx = L.ctrlHistogram.x + 54.0f, hy = L.ctrlHistogram.y + 34.0f;
        float hw = L.ctrlHistogram.w - 68.0f, hh = std::max(24.0f, L.ctrlHistogram.h - 48.0f);
        float maxDt = std::max(2.0f, *std::max_element(c.recentIntervalsMs.begin(), c.recentIntervalsMs.end()));
        DrawLine(ctx, hx, hy, hx + hw, hy, pal_.ruleSoft, 1.0f);
        DrawLine(ctx, hx, hy + hh * 0.5f, hx + hw, hy + hh * 0.5f, pal_.ruleSoft, 1.0f);
        DrawLine(ctx, hx, hy + hh, hx + hw, hy + hh, pal_.rule, 1.0f);
        DrawTextStr(ctx, dw, FmtFloat(maxDt, 1) + L"ms", fmtMicro_, { L.ctrlHistogram.x + 6.0f, hy - 7.0f, 44.0f, 14.0f }, pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
        DrawTextStr(ctx, dw, FmtFloat(maxDt * 0.5f, 1) + L"ms", fmtMicro_, { L.ctrlHistogram.x + 6.0f, hy + hh * 0.5f - 7.0f, 44.0f, 14.0f }, pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
        DrawTextStr(ctx, dw, L"0.0ms", fmtMicro_, { L.ctrlHistogram.x + 6.0f, hy + hh - 7.0f, 44.0f, 14.0f }, pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);

        size_t n = c.recentIntervalsMs.size();
        float bw = hw / static_cast<float>(std::max<size_t>(n, 1));
        for (size_t i = 0; i < n; ++i) {
            float dt = c.recentIntervalsMs[i];
            float bh = std::clamp(dt / maxDt, 0.05f, 1.0f) * hh;
            bool spike = (c.meanIntervalMs > 0.2 && dt > c.meanIntervalMs * 1.5);
            FillRect(ctx, { hx + i * bw, hy + hh - bh, std::max(1.5f, bw - 1.5f), bh }, spike ? pal_.amber : pal_.teal);
        }
        // Horizontal mean reference line
        float meanY = hy + hh * (1.0f - std::clamp(static_cast<float>(c.meanIntervalMs) / maxDt, 0.0f, 1.0f));
        DrawLine(ctx, hx, meanY, hx + hw, meanY, pal_.ink, 1.0f, 0.55f);

        DrawTextStr(ctx, dw, L"Mean " + FmtFloat(c.meanIntervalMs, 3) + L" ms  ·  Peak " + FmtFloat(maxDt, 3) + L" ms",
                    fmtMicro_, { L.ctrlHistogram.right() - 280.0f, L.ctrlHistogram.y + 8.0f, 266.0f, 18.0f },
                    pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
    } else {
        DrawTextStr(ctx, dw, L"No controller HID reports received yet", fmtMicro_, L.ctrlHistogram, pal_.muted, 1.0f,
                    DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }
}

void UiRenderer::DrawCompareView(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, const RenderState& st) {
    const auto& L = st.layout;
    DrawTextStr(ctx, dw, L"SESSION COMPARE & EXPORT", fmtTitle_,
                { L.cmpHeader.x, L.cmpHeader.y, 400.0f, 24.0f }, pal_.ink);
    DrawTextStr(ctx, dw, L"Record 5-second pans (R) to benchmark mice, polling rates, USB ports, or FPS caps locally.",
                fmtUi_, { L.cmpHeader.x, L.cmpHeader.y + 24.0f, std::max(200.0f, L.cmpBtnDelete.x - L.cmpHeader.x - 16.0f), 22.0f }, pal_.ink2);

    bool hasRuns = !st.sessions.empty();
    auto drawAction = [&](const RectF& r, ControlId id, const std::wstring& txt, uint32_t borderCol, bool enabled = true) {
        bool hov = enabled && (st.hoveredControl == id);
        DrawRoundRect(ctx, r, 2.0f, hov ? pal_.well : pal_.surface, enabled ? 1.0f : 0.45f, enabled ? borderCol : pal_.ruleSoft, 1.0f);
        DrawTextStr(ctx, dw, txt, fmtMicro_, r, enabled ? pal_.ink : pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
    };
    drawAction(L.cmpBtnDelete, ControlId::CmpDelete, L"DELETE", pal_.rule, hasRuns);
    drawAction(L.cmpBtnExportPng, ControlId::CmpExportPng, L"EXPORT PNG", pal_.rule, true);
    drawAction(L.cmpBtnExportCsv, ControlId::CmpExportCsv, L"EXPORT CSV", pal_.rule, hasRuns);
    drawAction(L.cmpBtnRecord, ControlId::CmpRecord, st.isRecording ? L"RECORDING..." : L"RECORD 5s", st.isRecording ? pal_.red : pal_.teal, true);

    // Session List
    FillRect(ctx, L.cmpListArea, pal_.surface);
    StrokeRect(ctx, L.cmpListArea, pal_.rule, 1.0f);
    DrawTextStr(ctx, dw, L"SAVED RUNS (" + std::to_wstring(st.sessions.size()) + L")", fmtMicro_,
                { L.cmpListArea.x + 12.0f, L.cmpListArea.y + 12.0f, L.cmpListArea.w - 24.0f, 18.0f }, pal_.ink2);

    if (st.sessions.empty()) {
        DrawTextStr(ctx, dw, L"No runs saved yet.\nPress R to capture your first 5s pan.", fmtUi_,
                    { L.cmpListArea.x + 18.0f, L.cmpListArea.y + 60.0f, L.cmpListArea.w - 36.0f, 80.0f },
                    pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    } else {
        int vis = std::min<int>(static_cast<int>(st.sessions.size()), 8);
        for (int i = 0; i < vis; ++i) {
            RectF rr = { L.cmpListArea.x + 8.0f, L.cmpListArea.y + 42.0f + i * 48.0f, L.cmpListArea.w - 16.0f, 44.0f };
            if (rr.bottom() >= L.cmpSlotBtnA.y - 4.0f) break;
            const auto& s = st.sessions[i];
            bool sel = (st.selectedSession == i);
            bool isA = (st.slotA == i);
            bool isB = (st.slotB == i);
            FillRect(ctx, rr, sel ? pal_.well : pal_.surface);
            StrokeRect(ctx, rr, sel ? pal_.teal : pal_.ruleSoft, 1.0f);
            std::wstring tag = isA ? L"[A] " : (isB ? L"[B] " : L"");
            DrawTextStr(ctx, dw, tag + Widen(s.label), fmtUiSemi_, { rr.x + 10.0f, rr.y + 5.0f, rr.w - 90.0f, 18.0f },
                        isA ? pal_.amber : (isB ? pal_.teal : pal_.ink));
            DrawTextStr(ctx, dw, FmtFloat(s.pollHz, 0) + L"Hz → " + FmtFloat(s.refreshHz, 1) + L"Hz  ·  Ripple " + FmtFloat(s.rawRipplePct, 1) + L"%",
                        fmtMicro_, { rr.x + 10.0f, rr.y + 23.0f, rr.w - 20.0f, 16.0f }, pal_.muted, 1.0f,
                        DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
        }
    }
    drawAction(L.cmpSlotBtnA, ControlId::CmpSlotA, L"SET SLOT A", pal_.amber, hasRuns);
    drawAction(L.cmpSlotBtnB, ControlId::CmpSlotB, L"SET SLOT B", pal_.teal, hasRuns);

    // Detail Comparison Matrix
    FillRect(ctx, L.cmpDetailArea, pal_.surface);
    StrokeRect(ctx, L.cmpDetailArea, pal_.rule, 1.0f);
    bool hasA = (st.slotA >= 0 && st.slotA < static_cast<int>(st.sessions.size()));
    bool hasB = (st.slotB >= 0 && st.slotB < static_cast<int>(st.sessions.size()));
    if (!hasA && !hasB) {
        DrawTextStr(ctx, dw, L"Record two runs (R) to inspect side-by-side phase deltas.", fmtUi_,
                    L.cmpDetailArea, pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    } else {
        const auto& a = hasA ? st.sessions[st.slotA] : st.sessions[st.slotB];
        const auto& b = hasB ? st.sessions[st.slotB] : st.sessions[st.slotA];
        float x0 = L.cmpDetailArea.x + 16.0f;
        float w = L.cmpDetailArea.w - 32.0f;
        float y = L.cmpDetailArea.y + 12.0f;
        DrawTextStr(ctx, dw, L"METRIC", fmtMicro_, { x0, y, w * 0.30f, 20.0f }, pal_.muted);
        DrawTextStr(ctx, dw, L"SLOT A: " + Widen(a.label), fmtMicro_, { x0 + w * 0.30f, y, w * 0.25f, 20.0f }, pal_.amber);
        DrawTextStr(ctx, dw, L"SLOT B: " + Widen(b.label), fmtMicro_, { x0 + w * 0.55f, y, w * 0.25f, 20.0f }, pal_.teal);
        DrawTextStr(ctx, dw, L"DELTA (B − A)", fmtMicro_, { x0 + w * 0.80f, y, w * 0.20f, 20.0f }, pal_.ink2, 1.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);
        DrawLine(ctx, x0, y + 24.0f, x0 + w, y + 24.0f, pal_.rule, 1.0f);
        y += 32.0f;

        auto row = [&](const wchar_t* name, double va, double vb, const wchar_t* unit, int dec, bool lowerBetter) {
            double d = vb - va;
            uint32_t dc = pal_.ink2;
            if (std::fabs(d) > 0.005) dc = ((d < 0) == lowerBetter) ? pal_.teal : pal_.amber;
            DrawTextStr(ctx, dw, name, fmtMonoSm_, { x0, y, w * 0.30f, 24.0f }, pal_.ink);
            DrawTextStr(ctx, dw, FmtFloat(va, dec) + (unit[0] ? (L" " + std::wstring(unit)) : L""), fmtMonoSm_, { x0 + w * 0.30f, y, w * 0.25f, 24.0f }, pal_.ink2, 1.0f, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
            DrawTextStr(ctx, dw, FmtFloat(vb, dec) + (unit[0] ? (L" " + std::wstring(unit)) : L""), fmtMonoSm_, { x0 + w * 0.55f, y, w * 0.25f, 24.0f }, pal_.ink, 1.0f, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
            std::wstring ds = (d > 0.0001 ? L"+" : L"") + FmtFloat(d, dec) + (unit[0] ? (L" " + std::wstring(unit)) : L"");
            if (std::fabs(d) <= 0.0001) ds = L"0" + (unit[0] ? (L" " + std::wstring(unit)) : L"");
            DrawTextStr(ctx, dw, ds, fmtMonoSm_, { x0 + w * 0.80f, y, w * 0.20f, 24.0f }, dc, 1.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
            DrawLine(ctx, x0, y + 25.0f, x0 + w, y + 25.0f, pal_.ruleSoft, 1.0f);
            y += 28.0f;
        };

        row(L"Polling Rate", a.pollHz, b.pollHz, L"Hz", 1, false);
        row(L"Scanout Cap", a.refreshHz, b.refreshHz, L"Hz", 2, false);
        row(L"Packets / Frame", a.meanPktsPerFrame, b.meanPktsPerFrame, L"", 3, false);
        row(L"Beat Frequency", a.beatHz, b.beatHz, L"Hz", 2, true);
        row(L"Raw Ripple", a.rawRipplePct, b.rawRipplePct, L"%", 2, true);
        row(L"Resampled Ripple", a.resampledRipplePct, b.resampledRipplePct, L"%", 2, true);
        row(L"P99 Packet Jitter", a.jitterP99Ms, b.jitterP99Ms, L"ms", 3, true);
        row(L"Dropped Packets", a.droppedPackets, b.droppedPackets, L"", 0, true);
    }

    // Phase Histogram Overlay (independently normalized per run so drifting vs locked both read clearly!)
    FillRect(ctx, L.cmpHistArea, pal_.surface);
    StrokeRect(ctx, L.cmpHistArea, pal_.rule, 1.0f);
    DrawTextStr(ctx, dw, L"PHASE-ANGLE DENSITY (0°–360° VBLANK, NORMALIZED PER RUN)", fmtMicro_,
                { L.cmpHistArea.x + 14.0f, L.cmpHistArea.y + 8.0f, 400.0f, 18.0f }, pal_.ink2);
    if (hasA || hasB) {
        const auto& a = hasA ? st.sessions[st.slotA] : st.sessions[st.slotB];
        const auto& b = hasB ? st.sessions[st.slotB] : st.sessions[st.slotA];
        int maxA = 1, maxB = 1;
        for (int v : a.phaseHist24) maxA = std::max(maxA, v);
        for (int v : b.phaseHist24) maxB = std::max(maxB, v);
        std::wstring legB = L"B peak " + std::to_wstring(maxB) + L"/bin";
        std::wstring legA = L"A peak " + std::to_wstring(maxA) + L"/bin";
        float bwB = MeasureTextWidth(dw, legB, fmtMicro_, true);
        float bwA = MeasureTextWidth(dw, legA, fmtMicro_, true);
        float lxB = L.cmpHistArea.right() - 14.0f - bwB;
        float lxA = lxB - 28.0f - bwA;
        FillRect(ctx, { lxA - 12.0f, L.cmpHistArea.y + 13.0f, 7.0f, 7.0f }, pal_.amber);
        DrawTextStr(ctx, dw, legA, fmtMicro_, { lxA, L.cmpHistArea.y + 8.0f, bwA + 4.0f, 18.0f }, pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
        FillRect(ctx, { lxB - 12.0f, L.cmpHistArea.y + 13.0f, 7.0f, 7.0f }, pal_.teal);
        DrawTextStr(ctx, dw, legB, fmtMicro_, { lxB, L.cmpHistArea.y + 8.0f, bwB + 4.0f, 18.0f }, pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);

        float gx = L.cmpHistArea.x + 44.0f, gy = L.cmpHistArea.y + 34.0f;
        float gw = L.cmpHistArea.w - 60.0f, gh = std::max(20.0f, L.cmpHistArea.h - 54.0f);
        DrawLine(ctx, gx, gy, gx + gw, gy, pal_.ruleSoft, 1.0f);
        DrawLine(ctx, gx, gy + gh * 0.5f, gx + gw, gy + gh * 0.5f, pal_.ruleSoft, 1.0f);
        DrawLine(ctx, gx, gy + gh, gx + gw, gy + gh, pal_.rule, 1.0f);
        DrawTextStr(ctx, dw, L"100%", fmtMicro_, { L.cmpHistArea.x + 6.0f, gy - 7.0f, 34.0f, 14.0f }, pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
        DrawTextStr(ctx, dw, L"50%", fmtMicro_, { L.cmpHistArea.x + 6.0f, gy + gh * 0.5f - 7.0f, 34.0f, 14.0f }, pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
        DrawTextStr(ctx, dw, L"0%", fmtMicro_, { L.cmpHistArea.x + 6.0f, gy + gh - 7.0f, 34.0f, 14.0f }, pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);

        float bw = gw / 24.0f;
        for (int k = 0; k < 24; ++k) {
            float va = k < static_cast<int>(a.phaseHist24.size()) ? static_cast<float>(a.phaseHist24[k]) / maxA : 0.0f;
            float vb = k < static_cast<int>(b.phaseHist24.size()) ? static_cast<float>(b.phaseHist24[k]) / maxB : 0.0f;
            FillRect(ctx, { gx + k * bw + 2.0f, gy + gh * (1.0f - va), bw * 0.44f, gh * va }, pal_.amber, 0.85f);
            FillRect(ctx, { gx + k * bw + 2.0f + bw * 0.46f, gy + gh * (1.0f - vb), bw * 0.44f, gh * vb }, pal_.teal, 0.85f);
            if (k % 6 == 0) {
                DrawTextStr(ctx, dw, std::to_wstring(k * 15) + L"°", fmtMicro_,
                            { gx + k * bw - 4.0f, gy + gh + 2.0f, 34.0f, 16.0f }, pal_.muted);
            }
        }
    } else {
        DrawTextStr(ctx, dw, L"No phase distribution data yet — record a run (R) to plot VBlank arrival density.",
                    fmtUi_, L.cmpHistArea, pal_.muted, 1.0f, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }
}

} // namespace ps
