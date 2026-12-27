#include "hardware/raw_input.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace ps {

bool RawInputCapture::Initialize(HWND hwnd) {
    if (initialized_) return true;
    RAWINPUTDEVICE rid{};
    rid.usUsagePage = 0x01; // Generic Desktop Controls
    rid.usUsage = 0x02;     // Mouse
    rid.dwFlags = 0; // Foreground-only raw mouse deltas (never monitors background apps)
    rid.hwndTarget = hwnd;
    initialized_ = RegisterRawInputDevices(&rid, 1, sizeof(rid)) != FALSE;
    return initialized_;
}

void RawInputCapture::Shutdown() {
    if (!initialized_) return;
    RAWINPUTDEVICE rid{};
    rid.usUsagePage = 0x01;
    rid.usUsage = 0x02;
    rid.dwFlags = RIDEV_REMOVE;
    rid.hwndTarget = nullptr;
    RegisterRawInputDevices(&rid, 1, sizeof(rid));
    initialized_ = false;
}

void RawInputCapture::ResetStats() {
    samples_.clear();
    dtsMs_.clear();
    lastPacketMs_ = -1.0;
    measuredHz_ = 0.0;
    jitterP99Ms_ = 0.0;
    droppedPackets_ = 0;
    totalPackets_ = 0;
}

void RawInputCapture::IdentifyDevice(HANDLE hDev) {
    if (!hDev || hDev == lastDevice_) return;
    lastDevice_ = hDev;
    UINT sz = 0;
    if (GetRawInputDeviceInfoW(hDev, RIDI_DEVICENAME, nullptr, &sz) == 0 && sz > 0 && sz < 1024) {
        std::wstring path(sz, L'\0');
        if (GetRawInputDeviceInfoW(hDev, RIDI_DEVICENAME, path.data(), &sz) > 0) {
            // Extract VID/PID concisely if present
            auto vidPos = path.find(L"VID_");
            auto pidPos = path.find(L"PID_");
            if (vidPos != std::wstring::npos && pidPos != std::wstring::npos) {
                activeDeviceName_ = L"USB Mouse (" + path.substr(vidPos, 8) + L" " + path.substr(pidPos, 8) + L")";
                return;
            }
        }
    }
    activeDeviceName_ = L"Mouse (Raw Input)";
}

bool RawInputCapture::HandleWmInput(LPARAM lParam, const HighResClock& clock, InputSample& outSample) {
    UINT size = 0;
    GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam), RID_INPUT, nullptr, &size, sizeof(RAWINPUTHEADER));
    if (size == 0 || size > 256) return false;

    BYTE stackBuf[256]{};
    if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam), RID_INPUT, stackBuf, &size, sizeof(RAWINPUTHEADER)) != size) {
        return false;
    }

    const auto* ri = reinterpret_cast<const RAWINPUT*>(stackBuf);
    if (ri->header.dwType != RIM_TYPEMOUSE) return false;
    if ((ri->data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) != 0) return false;
    if (ri->data.mouse.lLastX == 0 && ri->data.mouse.lLastY == 0) return false;

    const double nowMs = clock.NowMs();
    IdentifyDevice(ri->header.hDevice);

    outSample.timeMs = nowMs;
    outSample.dx = static_cast<double>(ri->data.mouse.lLastX);
    outSample.dy = static_cast<double>(ri->data.mouse.lLastY);

    if (lastPacketMs_ > 0.0 && nowMs > lastPacketMs_) {
        double dt = nowMs - lastPacketMs_;
        // Only treat gaps <= 35ms as continuous motion for polling rate estimation
        if (dt <= 35.0) {
            dtsMs_.push_back(dt);
            while (dtsMs_.size() > kMaxDts) dtsMs_.pop_front();
        }
    }
    lastPacketMs_ = nowMs;
    ++totalPackets_;

    samples_.push_back(outSample);
    while (samples_.size() > kMaxSamples) samples_.pop_front();

    // Update polling metrics efficiently every 8 packets (or first few)
    if (dtsMs_.size() >= 4 && (totalPackets_ % 8 == 0 || dtsMs_.size() < 24)) {
        std::vector<double> tmp(dtsMs_.begin(), dtsMs_.end());
        std::sort(tmp.begin(), tmp.end());
        double med = tmp[tmp.size() / 2];
        size_t p99i = std::min(tmp.size() - 1, static_cast<size_t>(tmp.size() * 0.99));
        jitterP99Ms_ = std::max(0.0, tmp[p99i] - med);
        measuredHz_ = med > 0.05 ? std::clamp(1000.0 / med, 10.0, 10000.0) : 0.0;
        int drops = 0;
        for (double dt : tmp) {
            if (med > 0.08 && dt > med * 1.9 && dt < 20.0) {
                int m = static_cast<int>(std::llround(dt / med)) - 1;
                if (m > 0) drops += m;
            }
        }
        droppedPackets_ = drops;
    }

    return true;
}

} // namespace ps
