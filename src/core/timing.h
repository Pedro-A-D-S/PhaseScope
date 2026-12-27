#pragma once
#include <cstdint>
#include <windows.h>

namespace ps {

class HighResClock {
public:
    HighResClock();
    double NowMs() const;
    double NowUs() const;
    int64_t NowTicks() const;
    double TicksToMs(int64_t ticks) const;
private:
    int64_t freq_ = 1;
    int64_t origin_ = 0;
};

// Standard-user precision frame pacer using CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
// with a short QPC spin tail to keep error well under 100 us without changing global timer resolution.
class PrecisionPacer {
public:
    PrecisionPacer();
    ~PrecisionPacer();
    PrecisionPacer(const PrecisionPacer&) = delete;
    PrecisionPacer& operator=(const PrecisionPacer&) = delete;

    void Reset();
    // Waits until next period boundary for targetHz. Returns measured frame delta ms.
    double WaitNextFrame(double targetHz, const HighResClock& clock);
private:
    HANDLE timer_ = nullptr;
    double nextTargetUs_ = 0.0;
    double lastWakeUs_ = 0.0;
};

} // namespace ps
