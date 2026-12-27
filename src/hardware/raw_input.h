#pragma once
#include "core/phase_math.h"
#include "core/timing.h"
#include <windows.h>
#include <vector>
#include <string>
#include <deque>
#include <cstdint>

namespace ps {

struct RawDeviceInfo {
    HANDLE handle = nullptr;
    std::wstring name;
    uint16_t vid = 0;
    uint16_t pid = 0;
};

class RawInputCapture {
public:
    bool Initialize(HWND hwnd);
    void Shutdown();

    // Call from WM_INPUT handler; uses GetRawInputData safely (uncoalesced deltas).
    bool HandleWmInput(LPARAM lParam, const HighResClock& clock, InputSample& outSample);

    // Poll recent packet rate and jitter without mutating history.
    double LastPacketTimeMs() const { return lastPacketMs_; }
    double MeasuredPollHz() const { return measuredHz_; }
    double JitterP99Ms() const { return jitterP99Ms_; }
    int DroppedPackets() const { return droppedPackets_; }
    uint64_t TotalPackets() const { return totalPackets_; }
    const std::wstring& ActiveDeviceName() const { return activeDeviceName_; }
    void ResetStats();

    const std::deque<InputSample>& RecentSamples() const { return samples_; }

private:
    void IdentifyDevice(HANDLE hDev);

    bool initialized_ = false;
    std::deque<InputSample> samples_;
    std::deque<double> dtsMs_;
    double lastPacketMs_ = -1.0;
    double measuredHz_ = 0.0;
    double jitterP99Ms_ = 0.0;
    int droppedPackets_ = 0;
    uint64_t totalPackets_ = 0;
    HANDLE lastDevice_ = nullptr;
    std::wstring activeDeviceName_ = L"Mouse (Raw Input)";
    static constexpr size_t kMaxSamples = 4096;
    static constexpr size_t kMaxDts = 512;
};

} // namespace ps
