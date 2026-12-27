#include "core/phase_math.h"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <sstream>

namespace ps {

double FiniteOr(double v, double fallback) {
    return std::isfinite(v) ? v : fallback;
}

HarmonicCell ComputeHarmonic(double pollHz, double refreshHz) {
    HarmonicCell c{};
    pollHz = FiniteOr(pollHz, 0.0);
    refreshHz = FiniteOr(refreshHz, 0.0);
    if (pollHz <= 0.1 || refreshHz <= 0.1) return c;

    c.pollHz = pollHz;
    c.refreshHz = refreshHz;
    const double ratio = pollHz / refreshHz;
    c.pktsPerFrame = ratio;

    const double floorR = std::floor(ratio);
    const double frac = ratio - floorR;
    constexpr double kEps = 1e-4;

    if (frac < kEps || frac > 1.0 - kEps) {
        int exact = static_cast<int>(std::llround(ratio));
        c.bucketLow = exact;
        c.bucketHigh = exact;
        c.beatHz = 0.0;
        c.rawRipplePct = 0.0;
        c.resampledRipplePct = 0.0;
    } else if (ratio >= 1.0) {
        c.bucketLow = static_cast<int>(floorR);
        c.bucketHigh = c.bucketLow + 1;
        // Distance to nearest integer harmonic determines beat frequency
        double nearest = std::round(ratio);
        c.beatHz = std::fabs(pollHz - nearest * refreshHz);
        // Peak-to-peak step between bucketLow and bucketHigh relative to average ratio
        c.rawRipplePct = (1.0 / ratio) * 100.0;
        // Sub-frame linear interpolation suppresses quantization ripple strongly
        c.resampledRipplePct = std::min(0.65, c.rawRipplePct * 0.025);
    } else {
        // Polling rate lower than refresh rate (e.g. 125 Hz on 165 Hz) -> 0/1 frames!
        c.bucketLow = 0;
        c.bucketHigh = 1;
        c.beatHz = std::fabs(refreshHz - pollHz);
        c.rawRipplePct = 100.0;
        c.resampledRipplePct = std::min(8.5, (1.0 - ratio) * 12.0);
    }

    c.score = c.rawRipplePct + c.beatHz * 0.05;
    return c;
}

std::vector<SweetSpot> FindSweetSpots(double pollHz, double nativeRefreshHz, double minVrrHz, size_t maxResults) {
    std::vector<SweetSpot> out;
    if (pollHz <= 1.0 || nativeRefreshHz <= 1.0) return out;

    double hi = std::floor(nativeRefreshHz);
    double lo = std::max(30.0, std::ceil(minVrrHz));
    if (lo > hi) lo = hi;

    // Collect integer candidates that are >= minVrrHz and <= nativeRefreshHz (prefer exact divisors)
    std::vector<HarmonicCell> candidates;
    for (int cap = static_cast<int>(hi); cap >= static_cast<int>(lo); --cap) {
        candidates.push_back(ComputeHarmonic(pollHz, static_cast<double>(cap)));
    }

    // Also evaluate exact rational divisors like 1000/6 = 166.67 (only if <= native)
    int nMin = std::max(1, static_cast<int>(std::ceil(pollHz / nativeRefreshHz)));
    int nMax = std::max(nMin, static_cast<int>(std::floor(pollHz / lo)));
    for (int k = nMin; k <= nMax && k < nMin + 24; ++k) {
        double exact = pollHz / static_cast<double>(k);
        if (exact <= nativeRefreshHz && exact >= lo) {
            candidates.push_back(ComputeHarmonic(pollHz, exact));
        }
    }

    std::sort(candidates.begin(), candidates.end(), [](const HarmonicCell& a, const HarmonicCell& b) {
        if (std::fabs(a.beatHz - b.beatHz) > 0.05) return a.beatHz < b.beatHz;
        if (std::fabs(a.rawRipplePct - b.rawRipplePct) > 0.1) return a.rawRipplePct < b.rawRipplePct;
        return a.refreshHz > b.refreshHz; // Prefer highest refresh rate among ties!
    });

    for (const auto& c : candidates) {
        if (out.size() >= maxResults) break;
        bool duplicate = false;
        for (const auto& ex : out) {
            if (std::fabs(ex.capHz - c.refreshHz) < 1.5) { duplicate = true; break; }
        }
        if (duplicate) continue;

        SweetSpot s{};
        s.capHz = c.refreshHz;
        s.rawRipplePct = c.rawRipplePct;
        s.beatHz = c.beatHz;
        s.pktsPerFrame = c.pktsPerFrame;
        std::ostringstream oss;
        int nearest = static_cast<int>(std::llround(c.pktsPerFrame));
        if (c.beatHz < 0.15) {
            oss << "Exact " << nearest << ":1 harmonic lock";
        } else {
            oss.precision(2);
            oss << std::fixed << "Near " << nearest << ":1 (" << c.beatHz << " Hz beat)";
        }
        s.reason = oss.str();
        out.push_back(s);
    }
    return out;
}

double ResampleStreamAt(const std::vector<InputSample>& sortedSamples, double targetMs) {
    if (sortedSamples.empty() || !std::isfinite(targetMs)) return 0.0;
    if (sortedSamples.size() == 1) {
        return targetMs >= sortedSamples.front().timeMs ? FiniteOr(sortedSamples.front().dx) : 0.0;
    }

    // Compute cumulative displacement up to targetMs using piecewise linear interpolation between packet timestamps.
    // Note: for real-time large streams callers pass a compact sliding window (< 2048 samples).
    double total = 0.0;
    if (targetMs <= sortedSamples.front().timeMs) return 0.0;

    for (size_t i = 0; i < sortedSamples.size(); ++i) {
        const auto& s = sortedSamples[i];
        if (!std::isfinite(s.timeMs) || !std::isfinite(s.dx)) continue;
        if (i == 0) {
            if (targetMs >= s.timeMs) total += s.dx;
            continue;
        }
        double prevT = sortedSamples[i - 1].timeMs;
        if (!std::isfinite(prevT)) prevT = s.timeMs;
        if (targetMs >= s.timeMs) {
            total += s.dx;
        } else if (targetMs > prevT && s.timeMs > prevT) {
            double alpha = (targetMs - prevT) / (s.timeMs - prevT);
            total += s.dx * std::clamp(alpha, 0.0, 1.0);
            break;
        } else {
            break;
        }
    }
    return total;
}

StreamMetrics AnalyzeStream(const std::vector<InputSample>& samples, const std::vector<double>& frameTimesMs) {
    StreamMetrics m{};
    if (samples.size() < 2 || frameTimesMs.size() < 2) return m;

    // Filter out non-finite or backward timestamps safely
    std::vector<InputSample> clean;
    clean.reserve(samples.size());
    double lastT = -1e18;
    std::vector<double> dts;
    dts.reserve(samples.size());
    for (const auto& s : samples) {
        if (!std::isfinite(s.timeMs) || !std::isfinite(s.dx)) continue;
        if (s.timeMs < lastT) continue;
        if (lastT > -1e17 && s.timeMs > lastT) {
            dts.push_back(s.timeMs - lastT);
        }
        lastT = s.timeMs;
        clean.push_back(s);
    }
    if (clean.size() < 2 || dts.empty()) return m;

    double medianDt = 1.0;
    {
        std::vector<double> sortedDt = dts;
        std::sort(sortedDt.begin(), sortedDt.end());
        medianDt = sortedDt[sortedDt.size() / 2];
        size_t p99Idx = std::min(sortedDt.size() - 1, (size_t)std::floor(sortedDt.size() * 0.99));
        m.jitterP99Ms = sortedDt[p99Idx] - medianDt;
        if (m.jitterP99Ms < 0.0) m.jitterP99Ms = 0.0;
        m.measuredPollHz = medianDt > 0.001 ? 1000.0 / medianDt : 0.0;
        for (double dt : dts) {
            if (dt > medianDt * 1.85 && medianDt > 0.05) {
                int missed = static_cast<int>(std::llround(dt / medianDt)) - 1;
                if (missed > 0) m.droppedPackets += missed;
            }
        }
    }

    // Build prefix sums of dx for O(N + F) analysis (handles 1,000,000 packets instantaneously!)
    std::vector<double> prefix(clean.size(), 0.0);
    double acc = 0.0;
    for (size_t i = 0; i < clean.size(); ++i) {
        acc += clean[i].dx;
        prefix[i] = acc;
    }

    auto interpCum = [&](double t) -> double {
        if (t <= clean.front().timeMs) return 0.0;
        if (t >= clean.back().timeMs) return prefix.back();
        auto it = std::upper_bound(clean.begin(), clean.end(), t,
            [](double val, const InputSample& s) { return val < s.timeMs; });
        if (it == clean.begin()) return 0.0;
        size_t idx = static_cast<size_t>(std::distance(clean.begin(), it));
        double t0 = clean[idx - 1].timeMs;
        double t1 = clean[idx].timeMs;
        double p0 = prefix[idx - 1];
        double p1 = prefix[idx];
        double span = t1 - t0;
        if (span <= 1e-9) return p1;
        return p0 + (p1 - p0) * std::clamp((t - t0) / span, 0.0, 1.0);
    };

    size_t firstFrame = 0;
    while (firstFrame + 1 < frameTimesMs.size() && frameTimesMs[firstFrame] < clean.front().timeMs) ++firstFrame;
    size_t lastFrame = frameTimesMs.size();
    while (lastFrame > firstFrame + 2 && frameTimesMs[lastFrame - 1] > clean.back().timeMs) --lastFrame;

    size_t sampleIdx = 0;
    double tPrevFrame = frameTimesMs[firstFrame];
    while (sampleIdx < clean.size() && clean[sampleIdx].timeMs <= tPrevFrame) ++sampleIdx;

    double prevRawCum = (sampleIdx > 0) ? prefix[sampleIdx - 1] : 0.0;
    double prevResCum = interpCum(tPrevFrame);

    std::vector<double> rawVel;
    std::vector<double> resVel;
    rawVel.reserve(lastFrame - firstFrame);
    resVel.reserve(lastFrame - firstFrame);

    m.bucketMin = 1 << 30;
    m.bucketMax = 0;

    for (size_t f = firstFrame + 1; f < lastFrame; ++f) {
        double tCurr = frameTimesMs[f];
        double dtFrame = tCurr - tPrevFrame;
        if (!std::isfinite(tCurr) || dtFrame <= 0.05) {
            tPrevFrame = tCurr;
            continue;
        }
        int cnt = 0;
        double lastPktInFrame = -1.0;
        while (sampleIdx < clean.size() && clean[sampleIdx].timeMs <= tCurr) {
            lastPktInFrame = clean[sampleIdx].timeMs;
            ++cnt;
            ++sampleIdx;
        }
        double currRawCum = (sampleIdx > 0) ? prefix[sampleIdx - 1] : 0.0;
        double currResCum = interpCum(tCurr);

        double rDelta = currRawCum - prevRawCum;
        double sDelta = currResCum - prevResCum;
        rawVel.push_back(rDelta / dtFrame);
        resVel.push_back(sDelta / dtFrame);

        m.bucketCounts.push_back(cnt);
        m.bucketMin = std::min(m.bucketMin, cnt);
        m.bucketMax = std::max(m.bucketMax, cnt);

        if (lastPktInFrame >= tPrevFrame) {
            double frac = std::clamp((lastPktInFrame - tPrevFrame) / dtFrame, 0.0, 1.0);
            m.packetPhasesDeg.push_back(frac * 360.0);
        } else {
            m.packetPhasesDeg.push_back(0.0);
        }

        prevRawCum = currRawCum;
        prevResCum = currResCum;
        tPrevFrame = tCurr;
    }

    if (m.bucketCounts.empty()) {
        m.bucketMin = 0;
        return m;
    }

    double sumB = std::accumulate(m.bucketCounts.begin(), m.bucketCounts.end(), 0.0);
    m.meanPktsPerFrame = sumB / static_cast<double>(m.bucketCounts.size());

    double meanRaw = std::accumulate(rawVel.begin(), rawVel.end(), 0.0) / static_cast<double>(rawVel.size());
    double meanRes = std::accumulate(resVel.begin(), resVel.end(), 0.0) / static_cast<double>(resVel.size());

    if (std::fabs(meanRaw) > 1e-6) {
        double minV = *std::min_element(rawVel.begin(), rawVel.end());
        double maxV = *std::max_element(rawVel.begin(), rawVel.end());
        m.rawRipplePct = ((maxV - minV) / std::fabs(meanRaw)) * 100.0;
        for (double v : rawVel) m.rawVelPct.push_back(((v - meanRaw) / std::fabs(meanRaw)) * 100.0);
    }
    if (std::fabs(meanRes) > 1e-6) {
        double minV = *std::min_element(resVel.begin(), resVel.end());
        double maxV = *std::max_element(resVel.begin(), resVel.end());
        m.resampledRipplePct = ((maxV - minV) / std::fabs(meanRes)) * 100.0;
        for (double v : resVel) m.resampledVelPct.push_back(((v - meanRes) / std::fabs(meanRes)) * 100.0);
    }

    double avgFrameMs = (frameTimesMs.back() - frameTimesMs.front()) / static_cast<double>(frameTimesMs.size() - 1);
    double frameHz = avgFrameMs > 0.1 ? 1000.0 / avgFrameMs : 0.0;
    if (frameHz > 1.0 && m.measuredPollHz > 1.0) {
        m.beatHz = ComputeHarmonic(m.measuredPollHz, frameHz).beatHz;
    }

    return m;
}

std::vector<InputSample> GenerateConstantVelocityStream(double startMs, double endMs, double simulatedPollHz, double unitsPerSec, double phaseOffsetMs) {
    std::vector<InputSample> out;
    if (simulatedPollHz <= 0.1 || endMs <= startMs) return out;
    const double dtMs = 1000.0 / simulatedPollHz;
    const double stepDx = unitsPerSec * (dtMs / 1000.0);
    size_t est = static_cast<size_t>((endMs - startMs) / dtMs) + 4;
    out.reserve(std::min<size_t>(est, 2000000));
    for (double t = startMs + phaseOffsetMs; t <= endMs; t += dtMs) {
        out.push_back({ t, stepDx, 0.0 });
    }
    return out;
}

DualSenseReport ParseDualSenseUsbReport(const uint8_t* data, size_t len) {
    DualSenseReport r{};
    if (!data || len < 10) return r;
    if (data[0] != 0x01) return r;
    r.valid = true;
    r.reportId = data[0];
    r.lx = data[1];
    r.ly = data[2];
    r.rx = data[3];
    r.ry = data[4];
    r.l2 = data[5];
    r.r2 = data[6];
    // Bytes 8, 9, 10 carry buttons & dpad in USB HID report 0x01
    uint32_t b0 = data[8];
    uint32_t b1 = data[9];
    uint32_t b2 = (len > 10) ? data[10] : 0;
    r.buttons = b0 | (b1 << 8) | (b2 << 16);
    if (len > 54) {
        uint8_t bat = data[53];
        uint8_t level = bat & 0x0F;
        uint8_t state = (bat >> 4) & 0x0F;
        r.batteryPct = static_cast<uint8_t>(std::min<int>(100, level * 10 + 5));
        r.charging = (state == 0x01);
    }
    r.usb = true;
    return r;
}

StickStats ComputeStickStats(const float sectorMaxR[36], float centerMeanX, float centerMeanY, const uint8_t stepHistogram[256]) {
    StickStats s{};
    s.driftX = FiniteOr(centerMeanX);
    s.driftY = FiniteOr(centerMeanY);
    double sumR = 0.0;
    double sumSqErr = 0.0;
    int filled = 0;
    for (int i = 0; i < 36; ++i) {
        float r = std::isfinite(sectorMaxR[i]) ? sectorMaxR[i] : 0.0f;
        if (r > 0.72f) {
            ++filled;
            sumR += r;
            double e = static_cast<double>(r) - 1.0;
            sumSqErr += e * e;
        }
    }
    s.rimSectorsFilled = filled;
    if (filled > 0) {
        s.meanRadius = sumR / filled;
        s.circularityErrorPct = std::sqrt(sumSqErr / filled) * 100.0;
    }
    int uniq = 0;
    for (int i = 0; i < 256; ++i) {
        if (stepHistogram[i] > 0) ++uniq;
    }
    s.uniqueSteps = uniq;
    return s;
}

std::string FormatBucketPattern(const std::vector<int>& counts, size_t maxItems) {
    if (counts.empty()) return "—";
    size_t start = counts.size() > maxItems ? counts.size() - maxItems : 0;
    std::ostringstream oss;
    for (size_t i = start; i < counts.size(); ++i) {
        if (i > start) oss << " · ";
        oss << counts[i];
    }
    return oss.str();
}

} // namespace ps
