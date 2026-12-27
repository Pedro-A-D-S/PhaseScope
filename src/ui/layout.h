#pragma once
#include <windows.h>
#include <vector>

namespace ps {

struct RectF {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
    float right() const { return x + w; }
    float bottom() const { return y + h; }
    float cx() const { return x + w * 0.5f; }
    float cy() const { return y + h * 0.5f; }
    bool Contains(float px, float py) const { return px >= x && px <= right() && py >= y && py <= bottom(); }
};

struct MatrixCellLayout {
    RectF rect;
    int pollHz = 0;
    double capHz = 0.0;
};

struct LayoutMetrics {
    float widthDip = 1440.0f;
    float heightDip = 900.0f;
    float dpiScale = 1.0f;
    bool compact = false;
    bool ultrawide = false;

    RectF topBar;
    RectF brandRect;
    RectF tabRects[4];
    RectF hwPillRect;
    RectF btnRecord;
    RectF btnTheme;
    RectF btnExport;
    RectF btnFullscreen;

    RectF statusBar;

    // View 0: Phase Bench
    RectF panStage;
    RectF controlRibbon;
    RectF pollChips[8];   // LIVE, 125, 250, 500, 1000, 2000, 4000, 8000
    RectF capChips[6];    // Native, 160, 144, 120, 90, 60
    RectF sceneChip;
    RectF modeChip;
    RectF sweepChip;

    RectF benchLeft;
    RectF polarClockArea;
    RectF benchRight;
    RectF kpiRects[4];
    RectF bucketStrip;
    RectF velocityTrace;

    // View 1: Harmonic Matrix
    RectF matrixHeader;
    RectF matrixGridArea;
    RectF matrixSweetSpots;
    RectF sweetSpotBtn[3];
    std::vector<MatrixCellLayout> matrixCells;

    // View 2: Controller Microscope
    RectF ctrlHeader;
    RectF ctrlLeftStick;
    RectF ctrlRightStick;
    RectF ctrlTriggers;
    RectF ctrlHistogram;
    RectF ctrlBtnRescan;
    RectF ctrlBtnReset;

    // View 3: Session Compare
    RectF cmpHeader;
    RectF cmpBtnRecord;
    RectF cmpBtnExportCsv;
    RectF cmpBtnExportPng;
    RectF cmpBtnDelete;
    RectF cmpListArea;
    RectF cmpDetailArea;
    RectF cmpHistArea;
    RectF cmpSlotBtnA;
    RectF cmpSlotBtnB;
};

constexpr int kPollOptions[8] = { 0, 125, 250, 500, 1000, 2000, 4000, 8000 };
constexpr double kCapOptions[6] = { 0.0, 160.0, 144.0, 120.0, 90.0, 60.0 };
constexpr int kMatrixPolls[7] = { 125, 250, 500, 1000, 2000, 4000, 8000 };

LayoutMetrics ComputeLayout(float widthDip, float heightDip, float dpiScale, double nativeRefreshHz);

} // namespace ps
