#pragma once
#include <atomic>
#include <thread>

namespace ps {

// Optional, off-by-default WASAPI beat-flip micro-click synthesizer.
// Plays a crisp 1.8 ms woody tick whenever the scanout phase wraps through 0 deg VBlank.
// Gracefully stays silent if no audio device or permission denied.
class AcousticBeatClick {
public:
    AcousticBeatClick() = default;
    ~AcousticBeatClick();
    AcousticBeatClick(const AcousticBeatClick&) = delete;
    AcousticBeatClick& operator=(const AcousticBeatClick&) = delete;

    void SetEnabled(bool enabled);
    bool IsEnabled() const { return enabled_.load(); }
    bool IsAvailable() const { return available_.load(); }
    void TriggerTick();

private:
    void ThreadMain();

    std::atomic<bool> running_{ false };
    std::atomic<bool> enabled_{ false };
    std::atomic<bool> available_{ true };
    std::atomic<int> pendingTicks_{ 0 };
    std::thread worker_;
};

} // namespace ps
