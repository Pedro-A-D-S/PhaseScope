#include "hardware/display_probe.h"
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>

using Microsoft::WRL::ComPtr;

namespace ps {

bool DisplayProbe::QueryReducedMotionEnabled() {
    BOOL animEnabled = TRUE;
    if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animEnabled, 0)) {
        return !animEnabled;
    }
    return false;
}

bool DisplayProbe::QuerySystemUsesLightTheme() {
    DWORD val = 0;
    DWORD cb = sizeof(val);
    if (RegGetValueW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &val, &cb) == ERROR_SUCCESS) {
        return val != 0;
    }
    return false;
}

void DisplayProbe::Refresh(HWND hwnd) {
    monitors_.clear();

    // 1. Gather DisplayConfig exact rational refresh rate + friendly name + HDR/SDR white level
    UINT32 pathCount = 0, modeCount = 0;
    std::vector<DISPLAYCONFIG_PATH_INFO> paths;
    std::vector<DISPLAYCONFIG_MODE_INFO> modes;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) == ERROR_SUCCESS && pathCount > 0) {
        paths.resize(pathCount);
        modes.resize(modeCount);
        if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths.data(), &modeCount, modes.data(), nullptr) != ERROR_SUCCESS) {
            paths.clear();
        }
    }

    struct ConfigMeta {
        std::wstring gdiName;
        std::wstring friendly;
        double hz = 60.0;
        bool hdrSup = false;
        bool hdrOn = false;
        bool wcg = false;
        UINT bpc = 8;
        double sdrWhiteNits = 80.0;
    };
    std::vector<ConfigMeta> metas;
    for (const auto& p : paths) {
        ConfigMeta cm{};
        if (p.targetInfo.refreshRate.Denominator > 0) {
            cm.hz = static_cast<double>(p.targetInfo.refreshRate.Numerator) /
                    static_cast<double>(p.targetInfo.refreshRate.Denominator);
        }
        DISPLAYCONFIG_SOURCE_DEVICE_NAME sdn{};
        sdn.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
        sdn.header.size = sizeof(sdn);
        sdn.header.adapterId = p.sourceInfo.adapterId;
        sdn.header.id = p.sourceInfo.id;
        if (DisplayConfigGetDeviceInfo(&sdn.header) == ERROR_SUCCESS) {
            cm.gdiName = sdn.viewGdiDeviceName;
        }
        DISPLAYCONFIG_TARGET_DEVICE_NAME tdn{};
        tdn.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME;
        tdn.header.size = sizeof(tdn);
        tdn.header.adapterId = p.targetInfo.adapterId;
        tdn.header.id = p.targetInfo.id;
        if (DisplayConfigGetDeviceInfo(&tdn.header) == ERROR_SUCCESS) {
            cm.friendly = tdn.monitorFriendlyDeviceName;
        }
        DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO aci{};
        aci.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO;
        aci.header.size = sizeof(aci);
        aci.header.adapterId = p.targetInfo.adapterId;
        aci.header.id = p.targetInfo.id;
        if (DisplayConfigGetDeviceInfo(&aci.header) == ERROR_SUCCESS) {
            cm.hdrSup = aci.advancedColorSupported != 0;
            cm.hdrOn = aci.advancedColorEnabled != 0;
            cm.wcg = aci.wideColorEnforced != 0;
            cm.bpc = aci.bitsPerColorChannel;
        }
        DISPLAYCONFIG_SDR_WHITE_LEVEL sdr{};
        sdr.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SDR_WHITE_LEVEL;
        sdr.header.size = sizeof(sdr);
        sdr.header.adapterId = p.targetInfo.adapterId;
        sdr.header.id = p.targetInfo.id;
        if (DisplayConfigGetDeviceInfo(&sdr.header) == ERROR_SUCCESS && sdr.SDRWhiteLevel > 0) {
            cm.sdrWhiteNits = (static_cast<double>(sdr.SDRWhiteLevel) / 1000.0) * 80.0;
        }
        metas.push_back(std::move(cm));
    }

    // 2. Gather DXGIOutput6 luminance + desktop coordinates
    ComPtr<IDXGIFactory6> factory;
    if (SUCCEEDED(CreateDXGIFactory2(0, IID_PPV_ARGS(&factory)))) {
        ComPtr<IDXGIAdapter1> adapter;
        for (UINT a = 0; factory->EnumAdapters1(a, &adapter) != DXGI_ERROR_NOT_FOUND; ++a) {
            ComPtr<IDXGIOutput> out;
            for (UINT o = 0; adapter->EnumOutputs(o, &out) != DXGI_ERROR_NOT_FOUND; ++o) {
                ComPtr<IDXGIOutput6> out6;
                if (SUCCEEDED(out.As(&out6))) {
                    DXGI_OUTPUT_DESC1 d{};
                    if (SUCCEEDED(out6->GetDesc1(&d))) {
                        MonitorInfo mi{};
                        mi.deviceName = d.DeviceName;
                        mi.bounds = d.DesktopCoordinates;
                        mi.widthPx = d.DesktopCoordinates.right - d.DesktopCoordinates.left;
                        mi.heightPx = d.DesktopCoordinates.bottom - d.DesktopCoordinates.top;
                        mi.isPrimary = (d.DesktopCoordinates.left == 0 && d.DesktopCoordinates.top == 0);
                        mi.maxLuminanceNits = d.MaxLuminance;
                        mi.minLuminanceNits = d.MinLuminance;
                        if (d.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020) {
                            mi.hdrEnabled = true;
                        }
                        for (const auto& cm : metas) {
                            if (cm.gdiName == mi.deviceName) {
                                mi.friendlyName = cm.friendly;
                                mi.refreshHz = cm.hz > 1.0 ? cm.hz : mi.refreshHz;
                                mi.hdrSupported = cm.hdrSup;
                                mi.hdrEnabled = cm.hdrOn;
                                mi.wcgEnabled = cm.wcg;
                                mi.bpc = cm.bpc;
                                mi.sdrWhiteNits = cm.sdrWhiteNits;
                                break;
                            }
                        }
                        if (mi.friendlyName.empty()) mi.friendlyName = mi.deviceName;
                        monitors_.push_back(std::move(mi));
                    }
                }
                out.Reset();
            }
            adapter.Reset();
        }
    }

    if (monitors_.empty()) {
        MonitorInfo fallback{};
        fallback.deviceName = L"DISPLAY";
        fallback.friendlyName = L"Primary Display";
        fallback.widthPx = GetSystemMetrics(SM_CXSCREEN);
        fallback.heightPx = GetSystemMetrics(SM_CYSCREEN);
        DEVMODEW dm{};
        dm.dmSize = sizeof(dm);
        if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency > 0) {
            fallback.refreshHz = dm.dmDisplayFrequency;
        }
        fallback.isPrimary = true;
        monitors_.push_back(fallback);
    }

    // Match hwnd's monitor
    HMONITOR hm = hwnd ? MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY) : MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFOEXW miex{};
    miex.cbSize = sizeof(miex);
    std::wstring targetDev;
    if (hm && GetMonitorInfoW(hm, &miex)) {
        targetDev = miex.szDevice;
    }

    current_ = monitors_.front();
    for (const auto& m : monitors_) {
        if (!targetDev.empty() && m.deviceName == targetDev) {
            current_ = m;
            break;
        }
        if (m.isPrimary) current_ = m;
    }
    current_.dpi = hwnd ? GetDpiForWindow(hwnd) : 96;
    if (current_.dpi == 0) current_.dpi = 96;
}

} // namespace ps
