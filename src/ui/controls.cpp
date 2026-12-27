#include "ui/controls.h"
#include <cmath>
#include <algorithm>

namespace ps {

std::vector<ControlItem> BuildInteractiveControls(const LayoutMetrics& L, int activeView, int simPollHz, double targetCapHz, int sessionCount) {
    std::vector<ControlItem> v;
    v.reserve(64);

    const wchar_t* tabNames[4] = { L"Phase Bench", L"Harmonic Matrix", L"Controller Microscope", L"Session Compare" };
    const wchar_t* tabIds[4]   = { L"tab_phase_bench", L"tab_harmonic_matrix", L"tab_controller", L"tab_compare" };
    for (int i = 0; i < 4; ++i) {
        v.push_back({ static_cast<ControlId>(static_cast<int>(ControlId::Tab0) + i),
                      L.tabRects[i], tabNames[i], tabIds[i], true, activeView == i });
    }

    v.push_back({ ControlId::BtnRecord,     L.btnRecord,     L.btnRecord.w > 0 ? L"Record 5 Second Run" : L"", L"btn_record", false, false });
    v.push_back({ ControlId::BtnTheme,      L.btnTheme,      L"Toggle OLED Dark / Studio Light Theme", L"btn_theme", false, false });
    v.push_back({ ControlId::BtnExport,     L.btnExport,     L"Export PNG Snapshot", L"btn_export_png", false, false });
    v.push_back({ ControlId::BtnFullscreen, L.btnFullscreen, L"Toggle Fullscreen", L"btn_fullscreen", false, false });

    if (activeView == 0) {
        v.push_back({ ControlId::PanCurtain, L.panStage, L"Optical Split-Screen Pan Stage", L"stage_pan_curtain", false, false });
        const wchar_t* pLabels[8] = { L"Live Input", L"125 Hz", L"250 Hz", L"500 Hz", L"1000 Hz", L"2000 Hz", L"4000 Hz", L"8000 Hz" };
        for (int i = 0; i < 8; ++i) {
            v.push_back({ static_cast<ControlId>(static_cast<int>(ControlId::PollChip0) + i),
                          L.pollChips[i], pLabels[i], L"poll_chip_" + std::to_wstring(i), false, simPollHz == kPollOptions[i] });
        }
        const wchar_t* cLabels[6] = { L"Native Refresh", L"160 Hz Cap", L"144 Hz Cap", L"120 Hz Cap", L"90 Hz Cap", L"60 Hz Cap" };
        for (int i = 0; i < 6; ++i) {
            bool sel = (i == 0 && targetCapHz <= 0.0) || (i > 0 && std::fabs(targetCapHz - kCapOptions[i]) < 0.5);
            v.push_back({ static_cast<ControlId>(static_cast<int>(ControlId::CapChip0) + i),
                          L.capChips[i], cLabels[i], L"cap_chip_" + std::to_wstring(i), false, sel });
        }
        if (L.sceneChip.w > 0) v.push_back({ ControlId::SceneChip, L.sceneChip, L"Cycle Optical Scene", L"btn_scene", false, false });
        if (L.modeChip.w > 0)  v.push_back({ ControlId::ModeChip,  L.modeChip,  L"Cycle Split / Raw / Resampled Mode", L"btn_view_mode", false, false });
        if (L.sweepChip.w > 0) v.push_back({ ControlId::SweepChip, L.sweepChip, L"Toggle Auto Calibration Sweep", L"btn_auto_sweep", false, false });
    } else if (activeView == 1) {
        for (int i = 0; i < 3; ++i) {
            v.push_back({ static_cast<ControlId>(static_cast<int>(ControlId::SweetSpot0) + i),
                          L.sweetSpotBtn[i], L"Apply Sweet Spot Cap #" + std::to_wstring(i + 1), L"sweet_spot_" + std::to_wstring(i), false, false });
        }
        for (size_t i = 0; i < L.matrixCells.size(); ++i) {
            const auto& mc = L.matrixCells[i];
            std::wstring lbl = std::to_wstring(mc.pollHz) + L" Hz at " + std::to_wstring(static_cast<int>(std::llround(mc.capHz))) + L" Hz";
            v.push_back({ static_cast<ControlId>(static_cast<int>(ControlId::MatrixCellBase) + static_cast<int>(i)),
                          mc.rect, lbl, L"matrix_cell_" + std::to_wstring(i), false, false });
        }
    } else if (activeView == 2) {
        v.push_back({ ControlId::CtrlRescan, L.ctrlBtnRescan, L"Rescan HID Devices", L"btn_ctrl_rescan", false, false });
        v.push_back({ ControlId::CtrlReset,  L.ctrlBtnReset,  L"Reset Circularity", L"btn_ctrl_reset", false, false });
    } else if (activeView == 3) {
        v.push_back({ ControlId::CmpRecord,    L.cmpBtnRecord,    L"Record 5s Run", L"btn_cmp_record", false, false });
        v.push_back({ ControlId::CmpExportCsv, L.cmpBtnExportCsv, L"Export CSV", L"btn_cmp_export_csv", false, false });
        v.push_back({ ControlId::CmpExportPng, L.cmpBtnExportPng, L"Export PNG", L"btn_cmp_export_png", false, false });
        v.push_back({ ControlId::CmpDelete,    L.cmpBtnDelete,    L"Delete Run", L"btn_cmp_delete", false, false });
        v.push_back({ ControlId::CmpSlotA,     L.cmpSlotBtnA,     L"Assign Selected to Slot A", L"btn_cmp_slot_a", false, false });
        v.push_back({ ControlId::CmpSlotB,     L.cmpSlotBtnB,     L"Assign Selected to Slot B", L"btn_cmp_slot_b", false, false });

        int visible = std::min(sessionCount, 8);
        for (int i = 0; i < visible; ++i) {
            RectF rr = { L.cmpListArea.x + 8.0f, L.cmpListArea.y + 42.0f + i * 48.0f, L.cmpListArea.w - 16.0f, 44.0f };
            if (rr.bottom() < L.cmpSlotBtnA.y - 6.0f) {
                v.push_back({ static_cast<ControlId>(static_cast<int>(ControlId::CmpRowBase) + i),
                              rr, L"Session Row " + std::to_wstring(i + 1), L"cmp_row_" + std::to_wstring(i), false, false });
            }
        }
    }

    return v;
}

ControlId HitTestControls(const std::vector<ControlItem>& items, float xDip, float yDip) {
    // Check specific buttons before broad stage region
    for (auto it = items.rbegin(); it != items.rend(); ++it) {
        if (it->rect.w > 0.0f && it->rect.h > 0.0f && it->rect.Contains(xDip, yDip)) {
            return it->id;
        }
    }
    return ControlId::None;
}

} // namespace ps
