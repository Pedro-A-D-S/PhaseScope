#include "core/phase_math.h"
#include "core/session_store.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

static int g_passed = 0;
static int g_failed = 0;

#define CHECK(cond, msg) do { \
    if (cond) { ++g_passed; } \
    else { ++g_failed; std::printf("FAIL: %s (line %d)\n", msg, __LINE__); } \
} while (0)

#define CHECK_NEAR(a, b, tol, msg) CHECK(std::fabs((a) - (b)) <= (tol), msg)

int main() {
    std::printf("=== PhaseScope Core Unit Tests ===\n");

    // 1. Harmonic math exact cases
    {
        auto h = ps::ComputeHarmonic(1000.0, 165.06);
        CHECK_NEAR(h.pktsPerFrame, 6.0584, 0.01, "1000Hz @ 165.06Hz ratio");
        CHECK(h.bucketLow == 6 && h.bucketHigh == 7, "1000Hz @ 165.06Hz buckets 6/7");
        CHECK_NEAR(h.rawRipplePct, 16.506, 0.05, "1000Hz @ 165.06Hz raw ripple ~16.51%");
        CHECK_NEAR(h.beatHz, 9.64, 0.05, "1000Hz @ 165.06Hz beat Hz ~9.64Hz");
        CHECK(h.resampledRipplePct < 1.0, "Resampled ripple < 1%");
    }
    {
        auto h = ps::ComputeHarmonic(500.0, 165.06);
        CHECK(h.bucketLow == 3 && h.bucketHigh == 4, "500Hz @ 165.06Hz buckets 3/4");
        CHECK_NEAR(h.rawRipplePct, 33.01, 0.1, "500Hz @ 165.06Hz raw ripple ~33%");
    }
    {
        auto h = ps::ComputeHarmonic(4000.0, 165.06);
        CHECK(h.bucketLow == 24 && h.bucketHigh == 25, "4000Hz @ 165.06Hz buckets 24/25");
        CHECK(h.rawRipplePct < 4.5, "4000Hz @ 165.06Hz ripple < 4.5%");
    }
    {
        auto h = ps::ComputeHarmonic(1000.0, 160.0);
        CHECK(h.bucketLow == 6 && h.bucketHigh == 7, "1000Hz @ 160Hz buckets 6/7");
        CHECK_NEAR(h.beatHz, 40.0, 0.1, "1000Hz @ 160Hz beat 40Hz");
    }
    {
        auto h = ps::ComputeHarmonic(1000.0, 125.0);
        CHECK(h.bucketLow == 8 && h.bucketHigh == 8, "1000Hz @ 125Hz exact 8:1 lock");
        CHECK_NEAR(h.beatHz, 0.0, 0.001, "1000Hz @ 125Hz beat 0Hz");
        CHECK_NEAR(h.rawRipplePct, 0.0, 0.001, "1000Hz @ 125Hz ripple 0%");
    }
    {
        auto h = ps::ComputeHarmonic(125.0, 165.06);
        CHECK(h.bucketLow == 0 && h.bucketHigh == 1, "Low poll < refresh yields 0/1 buckets");
        CHECK_NEAR(h.rawRipplePct, 100.0, 0.1, "Low poll yields 100% raw ripple");
    }

    // 2. Non-finite / zero safety
    {
        auto h0 = ps::ComputeHarmonic(0.0, 165.06);
        CHECK(h0.rawRipplePct == 0.0 && h0.beatHz == 0.0, "Zero poll safe");
        auto hNan = ps::ComputeHarmonic(std::numeric_limits<double>::quiet_NaN(), 165.06);
        CHECK(std::isfinite(hNan.rawRipplePct), "NaN poll safe");
    }

    // 3. Sweet spot rankings
    {
        auto spots = ps::FindSweetSpots(1000.0, 165.06, 60.0, 3);
        CHECK(spots.size() == 3, "Found 3 sweet spots for 1000Hz");
        CHECK(spots[0].capHz <= 165.06 && spots[0].capHz >= 60.0, "Sweet spot #1 within VRR range");
        CHECK(spots[0].beatHz <= 0.2, "Sweet spot #1 has near-zero beat frequency");
        CHECK(spots[0].capHz > 100.0, "Sweet spot #1 prefers highest exact divisor (142.86 / 125 Hz)");
    }

    // 4. Stream analysis & sub-frame resampling ripple suppression
    {
        auto samples = ps::GenerateConstantVelocityStream(0.0, 1500.0, 1000.0, 600.0, 0.13);
        std::vector<double> frames;
        for (double t = 0.0; t <= 1500.0; t += 1000.0 / 165.06) frames.push_back(t);
        auto m = ps::AnalyzeStream(samples, frames);
        CHECK_NEAR(m.measuredPollHz, 1000.0, 5.0, "AnalyzeStream recovers ~1000Hz poll");
        CHECK(m.bucketMin == 6 && m.bucketMax == 7, "AnalyzeStream sees 6/7 buckets");
        CHECK(m.rawRipplePct > 14.0, "Raw ripple > 14% on 1000Hz @ 165Hz");
        CHECK(m.resampledRipplePct < 0.8, "Sub-frame resampled ripple < 0.8%");
        CHECK(m.droppedPackets == 0, "Clean synthetic stream has 0 dropped packets");
        std::string pat = ps::FormatBucketPattern(m.bucketCounts, 6);
        CHECK(!pat.empty() && pat != "—", "FormatBucketPattern non-empty");
    }

    // 5. Empty, zero-dt, backward timestamps, NaN, and HUGE 1,000,000 packet burst resilience
    {
        auto emptyM = ps::AnalyzeStream({}, {});
        CHECK(emptyM.bucketCounts.empty() && emptyM.measuredPollHz == 0.0, "Empty stream safe");

        std::vector<ps::InputSample> dirty = {
            { 10.0, 1.0, 0.0 },
            { 10.0, 2.0, 0.0 }, // zero dt
            { 5.0, 3.0, 0.0 },  // backward timestamp
            { std::numeric_limits<double>::quiet_NaN(), 1.0, 0.0 },
            { 12.0, 1.0, 0.0 },
            { 14.0, std::numeric_limits<double>::infinity(), 0.0 },
            { 16.0, 1.0, 0.0 }
        };
        std::vector<double> ft = { 0.0, 6.0, 12.0, 18.0 };
        auto dm = ps::AnalyzeStream(dirty, ft);
        CHECK(std::isfinite(dm.rawRipplePct) && std::isfinite(dm.resampledRipplePct), "Dirty stream finite");

        std::vector<ps::InputSample> huge;
        huge.reserve(1000000);
        for (int i = 0; i < 1000000; ++i) huge.push_back({ i * 0.125, 0.5, 0.0 });
        std::vector<double> hFrames;
        for (double t = 0.0; t <= 1000.0; t += 4.1667) hFrames.push_back(t);
        auto hm = ps::AnalyzeStream(huge, hFrames);
        CHECK(hm.bucketCounts.size() > 100, "1M packet burst processed cleanly");
    }

    // 6. DualSense USB HID report parsing
    {
        uint8_t bad[4] = { 0x01, 128, 128, 128 };
        CHECK(!ps::ParseDualSenseUsbReport(bad, sizeof(bad)).valid, "Truncated DualSense report rejected");
        CHECK(!ps::ParseDualSenseUsbReport(nullptr, 64).valid, "Null report rejected");

        uint8_t good[64]{};
        good[0] = 0x01;
        good[1] = 128; good[2] = 0; good[3] = 255; good[4] = 127;
        good[5] = 200; good[6] = 50;
        good[53] = 0x18; // charging + level 8
        auto rep = ps::ParseDualSenseUsbReport(good, sizeof(good));
        CHECK(rep.valid && rep.lx == 128 && rep.ly == 0 && rep.rx == 255, "Valid DualSense sticks parsed");
        CHECK(rep.l2 == 200 && rep.r2 == 50, "Valid DualSense triggers parsed");
        CHECK(rep.charging && rep.batteryPct == 85, "DualSense battery & charge parsed");
    }

    // 7. Stick circularity computation
    {
        float sec[36]{};
        for (int i = 0; i < 36; ++i) sec[i] = 1.0f;
        uint8_t hist[256]{};
        hist[10] = 1; hist[128] = 5; hist[240] = 2;
        auto st = ps::ComputeStickStats(sec, 0.01f, -0.02f, hist);
        CHECK(st.rimSectorsFilled == 36, "All 36 sectors filled");
        CHECK_NEAR(st.circularityErrorPct, 0.0, 0.001, "Perfect circle has 0% error");
        CHECK(st.uniqueSteps == 3, "Unique ADC step count matches");
    }

    // 8. Settings JSON save/load + corrupt recovery + Undo/Redo
    {
        std::wstring cfgPath = L"test_phasescope_cfg.json";
        ps::AppSettings s{};
        s.lightTheme = true;
        s.activeView = 2;
        s.sceneIndex = 1;
        s.curtainFrac = 0.72f;
        s.simPollHz = 4000;
        s.targetCapHz = 144.0;
        CHECK(ps::SaveSettings(cfgPath, s), "SaveSettings succeeds");

        ps::AppSettings loaded{};
        bool corrupt = false;
        CHECK(ps::LoadSettings(cfgPath, loaded, &corrupt) && !corrupt, "LoadSettings succeeds");
        CHECK(loaded.lightTheme && loaded.activeView == 2 && loaded.simPollHz == 4000, "Settings roundtrip exact");
        CHECK_NEAR(loaded.curtainFrac, 0.72, 0.001, "Curtain frac roundtrip");
        CHECK_NEAR(loaded.targetCapHz, 144.0, 0.01, "Cap Hz roundtrip");

        {
            std::ofstream badF(cfgPath, std::ios::binary | std::ios::trunc);
            badF << "{not valid json!!";
        }
        ps::AppSettings rec{};
        bool wasCorrupt = false;
        CHECK(!ps::LoadSettings(cfgPath, rec, &wasCorrupt) && wasCorrupt, "Corrupt config flagged safely");
        _wremove(cfgPath.c_str());

        ps::UndoStack undo;
        ps::AppSettings cur{};
        cur.simPollHz = 1000;
        undo.Push(cur);
        cur.simPollHz = 4000;
        CHECK(undo.Undo(cur) && cur.simPollHz == 1000, "Undo restores previous state");
        CHECK(undo.Redo(cur) && cur.simPollHz == 4000, "Redo reapplies state");
        CHECK(!undo.Redo(cur), "Redo empty returns false");
    }

    // 9. Sessions JSON save/load + CSV export
    {
        std::wstring sp = L"test_phasescope_sessions.json";
        std::wstring cp = L"test_phasescope_export.csv";
        ps::SessionRecord r{};
        r.id = "r1"; r.label = "Test \"Quoted\" Run"; r.timestamp = "2026-12-26 20:00:00";
        r.source = "AUTO SWEEP"; r.pollHz = 1000.0; r.refreshHz = 165.06;
        r.rawRipplePct = 16.51; r.resampledRipplePct = 0.41; r.phaseHist24.assign(24, 5);
        std::vector<ps::SessionRecord> list = { r };
        CHECK(ps::SaveSessions(sp, list), "SaveSessions succeeds");
        std::vector<ps::SessionRecord> out;
        bool corrupt = false;
        CHECK(ps::LoadSessions(sp, out, &corrupt) && !corrupt && out.size() == 1, "LoadSessions roundtrip");
        CHECK(out[0].label == r.label && out[0].phaseHist24.size() == 24, "Session fields preserved");
        CHECK(ps::ExportSessionsCsv(cp, list), "ExportSessionsCsv succeeds");
        _wremove(sp.c_str());
        _wremove(cp.c_str());
    }

    // 10. Security hardening: CSV formula-injection neutralization & bounded JSON parsing
    {
        std::wstring cp = L"test_phasescope_csv_inj.csv";
        std::wstring sp = L"test_phasescope_bounded.json";
        ps::SessionRecord r1{}; r1.id = "=CMD|'/C calc'!A0"; r1.label = "+1+1"; r1.source = "-2+3"; r1.timestamp = "@SUM(A1)";
        r1.phaseHist24.assign(24, 1);
        CHECK(ps::ExportSessionsCsv(cp, { r1 }), "CSV injection export succeeds");
        {
            std::ifstream cf(cp, std::ios::binary);
            std::string csv((std::istreambuf_iterator<char>(cf)), std::istreambuf_iterator<char>());
            CHECK(csv.find("\"'=CMD") != std::string::npos, "CSV neutralizes leading '=' formula");
            CHECK(csv.find("\"'+1+1\"") != std::string::npos, "CSV neutralizes leading '+' formula");
            CHECK(csv.find("\"'-2+3\"") != std::string::npos, "CSV neutralizes leading '-' formula");
            CHECK(csv.find("\"'@SUM(A1)\"") != std::string::npos, "CSV neutralizes leading '@' formula");
        }
        _wremove(cp.c_str());

        {
            std::ofstream sf(sp, std::ios::binary | std::ios::trunc);
            sf << "{\"version\":1,\"sessions\":[{\"id\":\"b1\",\"label\":\"bounded\",\"phaseHist24\":[";
            for (int i = 0; i < 200; ++i) {
                if (i > 0) sf << ",";
                sf << i;
            }
            sf << "]}]}";
        }
        std::vector<ps::SessionRecord> bounded;
        bool corrupt = false;
        CHECK(ps::LoadSessions(sp, bounded, &corrupt) && !corrupt && bounded.size() == 1, "Bounded JSON loads cleanly");
        CHECK(bounded[0].phaseHist24.size() == 24, "Oversized phaseHist24 safely normalized to 24 bins");
        _wremove(sp.c_str());

        {
            std::ofstream badS(sp, std::ios::binary | std::ios::trunc);
            badS << "{\"version\":1,\"sessions\":[{\"id\":\"trunc\"";
        }
        std::vector<ps::SessionRecord> badOut;
        bool badFlag = false;
        CHECK(!ps::LoadSessions(sp, badOut, &badFlag) && badFlag, "Truncated sessions JSON rejected cleanly");
        _wremove(sp.c_str());
    }

    std::printf("Results: %d passed, %d failed\n", g_passed, g_failed);
    return g_failed == 0 ? 0 : 1;
}
