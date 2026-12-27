#include "core/timing.h"
#include <algorithm>

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

namespace ps {

HighResClock::HighResClock() {
    LARGE_INTEGER f{}, c{};
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    freq_ = f.QuadPart > 0 ? f.QuadPart : 1;
    origin_ = c.QuadPart;
}

int64_t HighResClock::NowTicks() const {
    LARGE_INTEGER c{};
    QueryPerformanceCounter(&c);
    return c.QuadPart - origin_;
}

double HighResClock::NowMs() const {
    return (double)NowTicks() * 1000.0 / (double)freq_;
}

double HighResClock::NowUs() const {
    return (double)NowTicks() * 1000000.0 / (double)freq_;
}

double HighResClock::TicksToMs(int64_t ticks) const {
    return (double)ticks * 1000.0 / (double)freq_;
}

PrecisionPacer::PrecisionPacer() {
    timer_ = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!timer_) {
        timer_ = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    }
}

PrecisionPacer::~PrecisionPacer() {
    if (timer_) CloseHandle(timer_);
}

void PrecisionPacer::Reset() {
    nextTargetUs_ = 0.0;
    lastWakeUs_ = 0.0;
}

double PrecisionPacer::WaitNextFrame(double targetHz, const HighResClock& clock) {
    if (targetHz <= 1.0) {
        double now = clock.NowUs();
        double dt = lastWakeUs_ > 0.0 ? (now - lastWakeUs_) / 1000.0 : 0.0;
        lastWakeUs_ = now;
        return dt;
    }
    const double periodUs = 1000000.0 / targetHz;
    double now = clock.NowUs();
    if (nextTargetUs_ <= 0.0 || now - nextTargetUs_ > periodUs * 2.5) {
        nextTargetUs_ = now + periodUs;
    } else {
        nextTargetUs_ += periodUs;
    }

    for (;;) {
        double remUs = nextTargetUs_ - clock.NowUs();
        if (remUs <= 0.0) break;
        if (timer_ && remUs > 450.0) {
            // Sleep until ~0.25ms before target using high-res waitable timer (very low CPU!)
            double sleepUs = remUs - 250.0;
            LARGE_INTEGER due{};
            due.QuadPart = -static_cast<LONGLONG>(sleepUs * 10.0);
            SetWaitableTimer(timer_, &due, 0, nullptr, nullptr, FALSE);
            WaitForSingleObject(timer_, 50);
        } else {
            YieldProcessor();
        }
    }

    double wake = clock.NowUs();
    double dt = lastWakeUs_ > 0.0 ? (wake - lastWakeUs_) / 1000.0 : (periodUs / 1000.0);
    lastWakeUs_ = wake;
    return dt;
}

} // namespace ps
