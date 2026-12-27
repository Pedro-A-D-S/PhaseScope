#include "ui/layout.h"
#include <algorithm>
#include <cmath>

namespace ps {

LayoutMetrics ComputeLayout(float widthDip, float heightDip, float dpiScale, double nativeRefreshHz) {
    LayoutMetrics L{};
    L.widthDip = std::max(widthDip, 480.0f);
    L.heightDip = std::max(heightDip, 360.0f);
    L.dpiScale = std::max(dpiScale, 0.5f);
    L.compact = (L.widthDip < 1040.0f || L.heightDip < 680.0f);
    L.ultrawide = (L.widthDip / std::max(L.heightDip, 1.0f)) > 2.0f;

    const float topH = L.compact ? 42.0f : 48.0f;
    const float botH = 28.0f;
    const float pad = L.compact ? 12.0f : 20.0f;

    L.topBar = { 0.0f, 0.0f, L.widthDip, topH };
    L.statusBar = { 0.0f, L.heightDip - botH, L.widthDip, botH };

    // Top bar items
    L.brandRect = { pad, 0.0f, L.compact ? 126.0f : 152.0f, topH };
    float tabX = L.brandRect.right() + (L.compact ? 8.0f : 18.0f);
    const float tabW = L.compact ? 94.0f : 128.0f;
    for (int i = 0; i < 4; ++i) {
        L.tabRects[i] = { tabX, 0.0f, tabW, topH };
        tabX += tabW + (L.compact ? 2.0f : 6.0f);
    }

    // Right utility buttons (exact width accounting so zero overlap even at 820x620)
    const float btnH = 26.0f;
    const float btnY = (topH - btnH) * 0.5f;
    const float fsW = L.compact ? 36.0f : 44.0f;
    const float expW = L.compact ? 38.0f : 44.0f;
    const float themeW = L.compact ? 48.0f : 54.0f;
    const float recW = L.compact ? 40.0f : 50.0f;
    float bx = L.widthDip - pad - fsW;
    L.btnFullscreen = { bx, btnY, fsW, btnH };
    bx -= (expW + 5.0f);
    L.btnExport     = { bx, btnY, expW, btnH };
    bx -= (themeW + 5.0f);
    L.btnTheme      = { bx, btnY, themeW, btnH };
    bx -= (recW + 5.0f);
    L.btnRecord     = { bx, btnY, recW, btnH };

    const float pillRight = L.btnRecord.x - 12.0f;
    const float pillMaxW = pillRight - (tabX + 10.0f);
    if (pillMaxW >= 150.0f) {
        float pw = std::min(pillMaxW, 300.0f);
        L.hwPillRect = { pillRight - pw, btnY, pw, btnH };
    } else {
        L.hwPillRect = { 0, 0, 0, 0 };
    }

    // Body area between top bar and status bar
    const float bodyY = topH;
    const float bodyH = std::max(240.0f, L.heightDip - topH - botH);

    // ===== VIEW 0: PHASE BENCH (Direction A Horological Phase Instrument) =====
    float stageFrac = L.compact ? 0.37f : (L.ultrawide ? 0.46f : 0.43f);
    float stageH = std::clamp(bodyH * stageFrac, 150.0f, L.ultrawide ? 520.0f : 430.0f);
    L.panStage = { 0.0f, bodyY, L.widthDip, stageH };

    float rbH = L.compact ? 38.0f : 42.0f;
    L.controlRibbon = { 0.0f, L.panStage.bottom(), L.widthDip, rbH };

    // Ribbon chips (clean compact fit without collisions)
    float ry = L.controlRibbon.y + (rbH - 24.0f) * 0.5f;
    float cx = pad + (L.compact ? 38.0f : 50.0f);
    const float pChipW = L.compact ? 36.0f : 46.0f;
    for (int i = 0; i < 8; ++i) {
        float w = (i == 0) ? (L.compact ? 34.0f : 44.0f) : pChipW;
        L.pollChips[i] = { cx, ry, w, 24.0f };
        cx += w + 3.0f;
    }

    float capLabelGap = L.compact ? 38.0f : 72.0f;
    float capX = cx + capLabelGap;
    for (int i = 0; i < 6; ++i) {
        float w = (i == 0) ? (L.compact ? 54.0f : 72.0f) : (L.compact ? 32.0f : 40.0f);
        L.capChips[i] = { capX, ry, w, 24.0f };
        capX += w + 3.0f;
    }

    // Right-aligned Scene / Mode / Sweep toggles (only if enough width, otherwise compactly fitted)
    float rightEnd = L.widthDip - pad;
    float sweepW = L.compact ? 64.0f : 86.0f;
    float modeW  = L.compact ? 62.0f : 82.0f;
    float sceneW = L.compact ? 84.0f : 114.0f;
    if (rightEnd - (sweepW + modeW + sceneW + 12.0f) >= capX + 8.0f) {
        L.sweepChip = { rightEnd - sweepW, ry, sweepW, 24.0f };
        L.modeChip  = { L.sweepChip.x - modeW - 6.0f, ry, modeW, 24.0f };
        L.sceneChip = { L.modeChip.x - sceneW - 6.0f, ry, sceneW, 24.0f };
    } else if (rightEnd - (sweepW + 6.0f) >= capX + 4.0f) {
        L.sweepChip = { rightEnd - sweepW, ry, sweepW, 24.0f };
        L.modeChip = { 0, 0, 0, 0 };
        L.sceneChip = { 0, 0, 0, 0 };
    }

    // Bottom Bench split
    float benchY = L.controlRibbon.bottom();
    float benchH = std::max(140.0f, L.statusBar.y - benchY);
    float leftW = std::clamp(L.widthDip * (L.ultrawide ? 0.24f : 0.30f), L.compact ? 220.0f : 310.0f, 460.0f);

    L.benchLeft = { 0.0f, benchY, leftW, benchH };
    L.polarClockArea = { 16.0f, benchY + 34.0f, leftW - 32.0f, std::max(80.0f, benchH - 48.0f) };

    L.benchRight = { leftW, benchY, L.widthDip - leftW, benchH };
    float innerX = L.benchRight.x + pad;
    float innerW = std::max(200.0f, L.benchRight.w - pad * 2.0f);
    float kpiH = L.compact ? 60.0f : 74.0f;
    float kw = innerW * 0.25f;
    for (int i = 0; i < 4; ++i) {
        L.kpiRects[i] = { innerX + kw * i, benchY + 12.0f, kw, kpiH };
    }

    float plotsY = benchY + 12.0f + kpiH + 10.0f;
    float plotsH = std::max(80.0f, L.statusBar.y - plotsY - 14.0f);
    float bucketH = std::clamp(plotsH * 0.42f, 54.0f, 145.0f);
    L.bucketStrip = { innerX, plotsY, innerW, bucketH };
    L.velocityTrace = { innerX, L.bucketStrip.bottom() + 12.0f, innerW, std::max(46.0f, L.statusBar.y - (L.bucketStrip.bottom() + 26.0f)) };

    // ===== VIEW 1: HARMONIC MATRIX =====
    L.matrixHeader = { pad, bodyY + 16.0f, L.widthDip - pad * 2.0f, 54.0f };
    float sweetW = L.compact ? 240.0f : 310.0f;
    float gridY = L.matrixHeader.bottom() + 12.0f;
    float gridH = std::max(180.0f, L.statusBar.y - gridY - 20.0f);
    float gridW = std::max(300.0f, L.widthDip - pad * 3.0f - sweetW);
    L.matrixGridArea = { pad, gridY, gridW, gridH };
    L.matrixSweetSpots = { L.matrixGridArea.right() + pad, gridY, sweetW, gridH };

    double capCols[7] = { nativeRefreshHz > 1.0 ? nativeRefreshHz : 165.06, 160.0, 144.0, 120.0, 100.0, 90.0, 60.0 };
    const float rowHeaderW = 74.0f;
    const float colHeaderH = 38.0f;
    float cellW = (gridW - rowHeaderW - 6.0f) / 7.0f;
    float cellH = (gridH - colHeaderH - 6.0f) / 7.0f;
    L.matrixCells.clear();
    for (int r = 0; r < 7; ++r) {
        for (int c = 0; c < 7; ++c) {
            MatrixCellLayout mc{};
            mc.pollHz = kMatrixPolls[r];
            mc.capHz = capCols[c];
            mc.rect = {
                gridW > 0 ? (L.matrixGridArea.x + rowHeaderW + c * cellW + 2.0f) : 0.0f,
                L.matrixGridArea.y + colHeaderH + r * cellH + 2.0f,
                std::max(12.0f, cellW - 4.0f),
                std::max(12.0f, cellH - 4.0f)
            };
            L.matrixCells.push_back(mc);
        }
    }

    float ssY = L.matrixSweetSpots.y + 44.0f;
    for (int i = 0; i < 3; ++i) {
        L.sweetSpotBtn[i] = { L.matrixSweetSpots.x + 14.0f, ssY + i * 96.0f, sweetW - 28.0f, 82.0f };
    }

    // ===== VIEW 2: CONTROLLER MICROSCOPE =====
    L.ctrlHeader = { pad, bodyY + 16.0f, L.widthDip - pad * 2.0f, 52.0f };
    L.ctrlBtnRescan = { L.widthDip - pad - 110.0f, bodyY + 24.0f, 110.0f, 30.0f };
    L.ctrlBtnReset  = { L.ctrlBtnRescan.x - 134.0f, bodyY + 24.0f, 126.0f, 30.0f };

    float cy0 = L.ctrlHeader.bottom() + 12.0f;
    float ch = std::max(200.0f, L.statusBar.y - cy0 - 20.0f);
    float stickH = ch * 0.62f;
    float stickW = (L.widthDip - pad * 4.0f) * 0.34f;
    L.ctrlLeftStick  = { pad, cy0, stickW, stickH };
    L.ctrlRightStick = { L.ctrlLeftStick.right() + pad, cy0, stickW, stickH };
    L.ctrlTriggers   = { L.ctrlRightStick.right() + pad, cy0, std::max(120.0f, L.widthDip - pad - (L.ctrlRightStick.right() + pad)), stickH };
    L.ctrlHistogram  = { pad, L.ctrlLeftStick.bottom() + 14.0f, L.widthDip - pad * 2.0f, std::max(80.0f, L.statusBar.y - (L.ctrlLeftStick.bottom() + 30.0f)) };

    // ===== VIEW 3: SESSION COMPARE =====
    L.cmpHeader = { pad, bodyY + 16.0f, L.widthDip - pad * 2.0f, 52.0f };
    L.cmpBtnRecord    = { L.widthDip - pad - 116.0f, bodyY + 24.0f, 116.0f, 30.0f };
    L.cmpBtnExportCsv = { L.cmpBtnRecord.x - 102.0f, bodyY + 24.0f, 94.0f, 30.0f };
    L.cmpBtnExportPng = { L.cmpBtnExportCsv.x - 102.0f, bodyY + 24.0f, 94.0f, 30.0f };
    L.cmpBtnDelete    = { L.cmpBtnExportPng.x - 90.0f, bodyY + 24.0f, 82.0f, 30.0f };

    float py0 = L.cmpHeader.bottom() + 12.0f;
    float ph = std::max(180.0f, L.statusBar.y - py0 - 20.0f);
    float listW = std::clamp(L.widthDip * 0.30f, 240.0f, 390.0f);
    L.cmpListArea   = { pad, py0, listW, ph };
    L.cmpDetailArea = { L.cmpListArea.right() + pad, py0, L.widthDip - pad * 3.0f - listW, ph * 0.50f };
    L.cmpHistArea   = { L.cmpDetailArea.x, L.cmpDetailArea.bottom() + 14.0f, L.cmpDetailArea.w, std::max(80.0f, L.statusBar.y - (L.cmpDetailArea.bottom() + 30.0f)) };
    L.cmpSlotBtnA   = { L.cmpListArea.x + 12.0f, L.cmpListArea.bottom() - 40.0f, (listW - 32.0f) * 0.5f, 28.0f };
    L.cmpSlotBtnB   = { L.cmpSlotBtnA.right() + 8.0f, L.cmpListArea.bottom() - 40.0f, (listW - 32.0f) * 0.5f, 28.0f };

    return L;
}

} // namespace ps
