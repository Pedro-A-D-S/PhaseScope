#pragma once
#include <string>
#include <vector>
#include <windows.h>

namespace ps {

struct MonitorInfo {
    std::wstring deviceName;     // \\.\DISPLAY1
    std::wstring friendlyName;   // LG ULTRAGEAR+
    RECT bounds{};
    int widthPx = 0;
    int heightPx = 0;
    double refreshHz = 60.0;
    bool hdrSupported = false;
    bool hdrEnabled = false;
    bool wcgEnabled = false;
    UINT bpc = 8;
    double sdrWhiteNits = 80.0;
    double maxLuminanceNits = 0.0;
    double minLuminanceNits = 0.0;
    UINT dpi = 96;
    bool isPrimary = false;
};

class DisplayProbe {
public:
    void Refresh(HWND hwnd = nullptr);
    const std::vector<MonitorInfo>& Monitors() const { return monitors_; }
    const MonitorInfo& Current() const { return current_; }
    static bool QueryReducedMotionEnabled();
    static bool QuerySystemUsesLightTheme();
private:
    std::vector<MonitorInfo> monitors_;
    MonitorInfo current_{};
};

} // namespace ps
