#pragma once
#include "core/phase_math.h"
#include "core/timing.h"
#include <windows.h>
#include <atomic>
#include <mutex>
#include <thread>
#include <string>
#include <vector>
#include <cstdint>

namespace ps {

struct Vec2f {
    float x = 0.0f;
    float y = 0.0f;
};

struct ControllerSnapshot {
    bool connected = false;
    bool isDualSense = false;
    std::wstring name = L"No Controller Detected";
    uint16_t vid = 0;
    uint16_t pid = 0;
    std::wstring transport = L"—";
    float lx = 0.0f, ly = 0.0f;     // -1..1
    float rx = 0.0f, ry = 0.0f;     // -1..1
    float l2 = 0.0f, r2 = 0.0f;     // 0..1
    uint8_t rawLx = 128, rawLy = 128, rawRx = 128, rawRy = 128;
    uint8_t batteryPct = 0;
    bool charging = false;
    double pollHz = 0.0;
    double meanIntervalMs = 0.0;
    double jitterP99Ms = 0.0;
    uint64_t totalReports = 0;
    float leftSectorMax[36]{};
    float rightSectorMax[36]{};
    StickStats leftStats{};
    StickStats rightStats{};
    std::vector<float> recentIntervalsMs; // Last 120 intervals for histogram
    std::vector<Vec2f> leftTrail;         // Last 180 normalized points
    std::vector<Vec2f> rightTrail;
};

class DualSenseReader {
public:
    DualSenseReader() = default;
    ~DualSenseReader();
    DualSenseReader(const DualSenseReader&) = delete;
    DualSenseReader& operator=(const DualSenseReader&) = delete;

    void Start();
    void Stop();
    void SetHighRate(bool highRate);
    void RequestRescan();
    void ResetCircularity();
    ControllerSnapshot Snapshot() const;

private:
    void ThreadMain();
    HANDLE OpenDualSenseHid(uint16_t& outVid, uint16_t& outPid, std::wstring& outName, uint16_t& outInLen);
    bool PollXInput(ControllerSnapshot& snap, double nowMs, double& lastXInputMs);

    std::atomic<bool> running_{ false };
    std::atomic<bool> highRate_{ false };
    std::atomic<bool> rescanRequested_{ false };
    std::atomic<bool> resetRequested_{ false };
    std::thread worker_;
    mutable std::mutex mtx_;
    ControllerSnapshot snap_{};
    HighResClock clock_;
};

} // namespace ps
