#pragma once
#include "ui/layout.h"
#include <string>
#include <vector>

namespace ps {

enum class ControlId {
    None = 0,
    Tab0, Tab1, Tab2, Tab3,
    BtnRecord, BtnTheme, BtnExport, BtnFullscreen,
    PanCurtain,
    PollChip0, PollChip1, PollChip2, PollChip3, PollChip4, PollChip5, PollChip6, PollChip7,
    CapChip0, CapChip1, CapChip2, CapChip3, CapChip4, CapChip5,
    SceneChip, ModeChip, SweepChip,
    SweetSpot0, SweetSpot1, SweetSpot2,
    MatrixCellBase = 100, // 100..148 (7x7 = 49 cells)
    CtrlRescan = 160,
    CtrlReset = 161,
    CmpRecord = 162,
    CmpExportCsv = 163,
    CmpExportPng = 164,
    CmpDelete = 165,
    CmpSlotA = 166,
    CmpSlotB = 167,
    CmpRowBase = 200      // 200..231
};

static_assert(static_cast<int>(ControlId::CtrlRescan) >= static_cast<int>(ControlId::MatrixCellBase) + 49,
              "ControlId range overlap with 7x7 harmonic matrix!");

struct ControlItem {
    ControlId id = ControlId::None;
    RectF rect;
    std::wstring name;
    std::wstring automationId;
    bool isTab = false;
    bool selected = false;
};

std::vector<ControlItem> BuildInteractiveControls(const LayoutMetrics& L, int activeView, int simPollHz, double targetCapHz, int sessionCount);
ControlId HitTestControls(const std::vector<ControlItem>& items, float xDip, float yDip);

} // namespace ps
