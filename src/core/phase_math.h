#pragma once
#include <cstdint>
#include <vector>
#include <string>

namespace ps {

struct InputSample {
    double timeMs = 0.0;
    double dx = 0.0;
    double dy = 0.0;
};

struct FramePhaseResult {
    int packetCount = 0;
    double rawDelta = 0.0;
    double resampledDelta = 0.0;
    double phaseDeg = 0.0;      // 0..360 position of latest packet inside frame window
    double rawVelocityNorm = 0.0;
    double resampledVelocityNorm = 0.0;
};

struct HarmonicCell {
    double pollHz = 0.0;
    double refreshHz = 0.0;
    double pktsPerFrame = 0.0;
    int bucketLow = 0;
    int bucketHigh = 0;
    double beatHz = 0.0;
    double rawRipplePct = 0.0;
    double resampledRipplePct = 0.0;
    double score = 0.0;         // Lower is smoother (0 = exact integer harmonic lock)
};

struct SweetSpot {
    double capHz = 0.0;
    double rawRipplePct = 0.0;
    double beatHz = 0.0;
    double pktsPerFrame = 0.0;
    std::string reason;
};

struct DualSenseReport {
    bool valid = false;
    uint8_t reportId = 0;
    uint8_t lx = 128;
    uint8_t ly = 128;
    uint8_t rx = 128;
    uint8_t ry = 128;
    uint8_t l2 = 0;
    uint8_t r2 = 0;
    uint32_t buttons = 0;
    uint8_t batteryPct = 0;
    bool charging = false;
    bool usb = true;
};

struct StickStats {
    double circularityErrorPct = 0.0;
    double meanRadius = 0.0;
    double driftX = 0.0;
    double driftY = 0.0;
    int uniqueSteps = 0;
    int rimSectorsFilled = 0;
    int totalSectors = 36;
};

// Computes exact analytical packet bucket & beat frequency metrics for (pollHz, refreshHz).
HarmonicCell ComputeHarmonic(double pollHz, double refreshHz);

// Computes Top-N flicker- and ripple-minimizing VRR FPS caps below nativeRefreshHz for a polling rate.
std::vector<SweetSpot> FindSweetSpots(double pollHz, double nativeRefreshHz, double minVrrHz = 60.0, size_t maxResults = 3);

// Given a rolling stream of timestamped input deltas and a frame window [prevFrameMs, currFrameMs],
// computes raw integer-bucket delta vs sub-frame linear QPC resampled delta.
// Maintains continuous phase fraction cleanly across arbitrary bursts and zero-dt inputs.
double ResampleStreamAt(const std::vector<InputSample>& sortedSamples, double targetMs);

// Analyzes a sequence of uniform frame timestamps against a stream of input packets.
// Returns per-frame packet counts, raw velocity ripple %, and resampled velocity ripple %.
struct StreamMetrics {
    double measuredPollHz = 0.0;
    double meanPktsPerFrame = 0.0;
    int bucketMin = 0;
    int bucketMax = 0;
    double beatHz = 0.0;
    double rawRipplePct = 0.0;
    double resampledRipplePct = 0.0;
    double jitterP99Ms = 0.0;
    int droppedPackets = 0;
    std::vector<int> bucketCounts;
    std::vector<double> rawVelPct;
    std::vector<double> resampledVelPct;
    std::vector<double> packetPhasesDeg;
};

StreamMetrics AnalyzeStream(const std::vector<InputSample>& samples, const std::vector<double>& frameTimesMs);

// Generates a deterministic constant-velocity input packet stream at simulatedPollHz
// over [startMs, endMs] for Auto Sweep calibration and automated unit testing.
std::vector<InputSample> GenerateConstantVelocityStream(double startMs, double endMs, double simulatedPollHz, double unitsPerSec, double phaseOffsetMs = 0.0);

// Parses a raw 64-byte USB HID Sony DualSense / DualSense Edge report (report ID 0x01).
// Returns valid=false on truncated or mismatched reports without crashing.
DualSenseReport ParseDualSenseUsbReport(const uint8_t* data, size_t len);

// Computes stick circularity error % across 36 angular sectors from normalized (-1..1) rim maxima.
StickStats ComputeStickStats(const float sectorMaxR[36], float centerMeanX, float centerMeanY, const uint8_t stepHistogram[256]);

// Formats a crisp bucket pattern string like "6 · 6 · 7 · 6" from recent counts.
std::string FormatBucketPattern(const std::vector<int>& counts, size_t maxItems = 6);

// Sanitize floating point value (replaces NaN/Inf with fallback).
double FiniteOr(double v, double fallback = 0.0);

} // namespace ps
