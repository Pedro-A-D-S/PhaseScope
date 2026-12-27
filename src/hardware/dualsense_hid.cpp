#include "hardware/dualsense_hid.h"
#include <setupapi.h>
#include <hidsdi.h>
#include <xinput.h>
#include <algorithm>
#include <cmath>
#include <deque>
#include <numeric>

namespace ps {

DualSenseReader::~DualSenseReader() {
    Stop();
}

void DualSenseReader::Start() {
    if (running_.exchange(true)) return;
    worker_ = std::thread(&DualSenseReader::ThreadMain, this);
}

void DualSenseReader::Stop() {
    if (!running_.exchange(false)) return;
    if (worker_.joinable()) worker_.join();
}

void DualSenseReader::SetHighRate(bool highRate) {
    highRate_.store(highRate);
}

void DualSenseReader::RequestRescan() {
    rescanRequested_.store(true);
}

void DualSenseReader::ResetCircularity() {
    resetRequested_.store(true);
}

ControllerSnapshot DualSenseReader::Snapshot() const {
    std::lock_guard<std::mutex> lk(mtx_);
    return snap_;
}

HANDLE DualSenseReader::OpenDualSenseHid(uint16_t& outVid, uint16_t& outPid, std::wstring& outName, uint16_t& outInLen) {
    GUID hidGuid{};
    HidD_GetHidGuid(&hidGuid);
    HDEVINFO info = SetupDiGetClassDevsW(&hidGuid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (info == INVALID_HANDLE_VALUE) return INVALID_HANDLE_VALUE;

    SP_DEVICE_INTERFACE_DATA did{};
    did.cbSize = sizeof(did);
    HANDLE result = INVALID_HANDLE_VALUE;

    for (DWORD i = 0; SetupDiEnumDeviceInterfaces(info, nullptr, &hidGuid, i, &did); ++i) {
        DWORD req = 0;
        SetupDiGetDeviceInterfaceDetailW(info, &did, nullptr, 0, &req, nullptr);
        if (req == 0) continue;
        std::vector<BYTE> buf(req);
        auto* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(buf.data());
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
        if (!SetupDiGetDeviceInterfaceDetailW(info, &did, detail, req, nullptr, nullptr)) continue;

        HANDLE h = CreateFileW(detail->DevicePath, GENERIC_READ,
                               FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                               OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
        if (h == INVALID_HANDLE_VALUE) continue;

        HIDD_ATTRIBUTES attr{};
        attr.Size = sizeof(attr);
        if (HidD_GetAttributes(h, &attr) && attr.VendorID == 0x054C &&
            (attr.ProductID == 0x0DF2 || attr.ProductID == 0x0CE6 || attr.ProductID == 0x0E5F)) {
            PHIDP_PREPARSED_DATA pp = nullptr;
            HIDP_CAPS caps{};
            bool gotCaps = false;
            if (HidD_GetPreparsedData(h, &pp)) {
                gotCaps = (HidP_GetCaps(pp, &caps) == HIDP_STATUS_SUCCESS);
                HidD_FreePreparsedData(pp);
            }
            if (gotCaps && caps.InputReportByteLength >= 10) {
                outVid = attr.VendorID;
                outPid = attr.ProductID;
                outInLen = caps.InputReportByteLength;
                if (attr.ProductID == 0x0DF2) outName = L"Sony DualSense Edge";
                else if (attr.ProductID == 0x0CE6) outName = L"Sony DualSense";
                else outName = L"Sony DualSense Access";
                result = h;
                break;
            }
        }
        CloseHandle(h);
    }
    SetupDiDestroyDeviceInfoList(info);
    return result;
}

bool DualSenseReader::PollXInput(ControllerSnapshot& snap, double nowMs, double& lastXInputMs) {
    XINPUT_STATE st{};
    for (DWORD idx = 0; idx < 4; ++idx) {
        if (XInputGetState(idx, &st) == ERROR_SUCCESS) {
            snap.connected = true;
            snap.isDualSense = false;
            snap.name = L"XInput Gamepad #" + std::to_wstring(idx + 1);
            snap.vid = 0x045E;
            snap.pid = 0x028E;
            snap.transport = L"XInput";
            snap.lx = std::clamp(st.Gamepad.sThumbLX / 32767.0f, -1.0f, 1.0f);
            snap.ly = std::clamp(-st.Gamepad.sThumbLY / 32767.0f, -1.0f, 1.0f);
            snap.rx = std::clamp(st.Gamepad.sThumbRX / 32767.0f, -1.0f, 1.0f);
            snap.ry = std::clamp(-st.Gamepad.sThumbRY / 32767.0f, -1.0f, 1.0f);
            snap.rawLx = static_cast<uint8_t>(std::clamp(static_cast<int>(std::lround((snap.lx + 1.0f) * 127.5f)), 0, 255));
            snap.rawLy = static_cast<uint8_t>(std::clamp(static_cast<int>(std::lround((snap.ly + 1.0f) * 127.5f)), 0, 255));
            snap.rawRx = static_cast<uint8_t>(std::clamp(static_cast<int>(std::lround((snap.rx + 1.0f) * 127.5f)), 0, 255));
            snap.rawRy = static_cast<uint8_t>(std::clamp(static_cast<int>(std::lround((snap.ry + 1.0f) * 127.5f)), 0, 255));
            snap.l2 = st.Gamepad.bLeftTrigger / 255.0f;
            snap.r2 = st.Gamepad.bRightTrigger / 255.0f;
            if (lastXInputMs > 0.0 && nowMs > lastXInputMs) {
                double dt = nowMs - lastXInputMs;
                snap.recentIntervalsMs.push_back(static_cast<float>(dt));
                if (snap.recentIntervalsMs.size() > 120) snap.recentIntervalsMs.erase(snap.recentIntervalsMs.begin());
                snap.meanIntervalMs = dt;
                snap.pollHz = dt > 0.1 ? 1000.0 / dt : 0.0;
            }
            lastXInputMs = nowMs;
            snap.totalReports++;
            return true;
        }
    }
    return false;
}

void DualSenseReader::ThreadMain() {
    HANDLE hDev = INVALID_HANDLE_VALUE;
    OVERLAPPED ov{};
    ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!ov.hEvent) return;
    uint16_t vid = 0, pid = 0, inLen = 64;
    std::wstring devName;
    std::vector<uint8_t> reportBuf(128, 0);

    std::deque<double> dts;
    std::deque<Vec2f> lTrail, rTrail;
    float lSector[36]{}, rSector[36]{};
    uint8_t lHist[256]{}, rHist[256]{};
    double lastRepMs = -1.0;
    double lastXInputMs = -1.0;
    double lastScanMs = -10000.0;
    int skipBuffered = 0;
    uint64_t total = 0;
    double lCxSum = 0.0, lCySum = 0.0, rCxSum = 0.0, rCySum = 0.0;
    int lCxN = 0, rCxN = 0;

    auto resetMetrics = [&]() {
        std::fill(std::begin(lSector), std::end(lSector), 0.0f);
        std::fill(std::begin(rSector), std::end(rSector), 0.0f);
        std::fill(std::begin(lHist), std::end(lHist), uint8_t{ 0 });
        std::fill(std::begin(rHist), std::end(rHist), uint8_t{ 0 });
        lTrail.clear();
        rTrail.clear();
        lCxSum = lCySum = rCxSum = rCySum = 0.0;
        lCxN = rCxN = 0;
    };

    while (running_.load()) {
        if (resetRequested_.exchange(false)) {
            resetMetrics();
        }
        if (rescanRequested_.exchange(false)) {
            if (hDev != INVALID_HANDLE_VALUE) {
                CloseHandle(hDev);
                hDev = INVALID_HANDLE_VALUE;
            }
            dts.clear();
            lastRepMs = -1.0;
            lastScanMs = -10000.0;
        }

        const double now = clock_.NowMs();
        if (hDev == INVALID_HANDLE_VALUE) {
            if (now - lastScanMs > 2000.0) {
                lastScanMs = now;
                hDev = OpenDualSenseHid(vid, pid, devName, inLen);
                if (hDev != INVALID_HANDLE_VALUE) {
                    reportBuf.assign(std::max<size_t>(inLen, 64), 0);
                    dts.clear();
                    lastRepMs = -1.0;
                    total = 0;
                    resetMetrics();
                }
            }
            if (hDev == INVALID_HANDLE_VALUE) {
                ControllerSnapshot xsnap{};
                if (PollXInput(xsnap, now, lastXInputMs)) {
                    std::lock_guard<std::mutex> lk(mtx_);
                    snap_ = std::move(xsnap);
                } else {
                    std::lock_guard<std::mutex> lk(mtx_);
                    snap_.connected = false;
                    snap_.isDualSense = false;
                    snap_.name = L"No Controller Detected";
                    snap_.pollHz = 0.0;
                    snap_.transport = L"—";
                }
                Sleep(30);
                continue;
            }
        }

        ResetEvent(ov.hEvent);
        DWORD readBytes = 0;
        BOOL ok = ReadFile(hDev, reportBuf.data(), static_cast<DWORD>(reportBuf.size()), &readBytes, &ov);
        if (!ok && GetLastError() == ERROR_IO_PENDING) {
            DWORD wr = WaitForSingleObject(ov.hEvent, 40);
            if (wr == WAIT_OBJECT_0) {
                ok = GetOverlappedResult(hDev, &ov, &readBytes, FALSE);
            } else {
                CancelIoEx(hDev, &ov);
                GetOverlappedResult(hDev, &ov, &readBytes, TRUE);
                continue;
            }
        }

        if (!ok) {
            CloseHandle(hDev);
            hDev = INVALID_HANDLE_VALUE;
            continue;
        }

        // Low-power idle governor: when Controller Microscope tab is not active,
        // burst-sample 36 fresh reports every 250ms while discarding buffered stale packets
        // so idle CPU stays near 0.0% AND measured USB polling rate stays rock-solid ~1000 Hz!
        if (!highRate_.load() && total >= 40 && (total % 40 == 0)) {
            Sleep(250);
            lastRepMs = -1.0;
            dts.clear();
            skipBuffered = 8;
        }
        if (skipBuffered > 0) {
            --skipBuffered;
            lastRepMs = -1.0;
            continue;
        }

        const double tMs = clock_.NowMs();
        DualSenseReport rep = ParseDualSenseUsbReport(reportBuf.data(), readBytes);
        if (!rep.valid) continue;

        if (lastRepMs > 0.0 && tMs > lastRepMs) {
            double dt = tMs - lastRepMs;
            if (dt >= 0.08 && dt < 50.0) {
                dts.push_back(dt);
                while (dts.size() > 240) dts.pop_front();
            }
        }
        lastRepMs = tMs;
        ++total;

        auto normAxis = [](uint8_t v) { return (static_cast<float>(v) - 127.5f) / 127.5f; };
        float lx = normAxis(rep.lx), ly = normAxis(rep.ly);
        float rx = normAxis(rep.rx), ry = normAxis(rep.ry);

        auto updateStick = [&](float x, float y, uint8_t rawX, float sector[36], uint8_t hist[256],
                               std::deque<Vec2f>& trail, double& cxSum, double& cySum, int& cxN) {
            float r = std::sqrt(x * x + y * y);
            if (r < 0.14f) {
                cxSum += x; cySum += y; ++cxN;
            } else if (r > 0.70f) {
                double ang = std::atan2(y, x);
                if (ang < 0.0) ang += 6.283185307179586;
                int sIdx = std::clamp(static_cast<int>(ang / 6.283185307179586 * 36.0), 0, 35);
                if (r > sector[sIdx]) sector[sIdx] = std::min(r, 1.35f);
            }
            if (hist[rawX] < 255) ++hist[rawX];
            if (total % 6 == 0) {
                trail.push_back(Vec2f{ x, y });
                while (trail.size() > 160) trail.pop_front();
            }
        };

        updateStick(lx, ly, rep.lx, lSector, lHist, lTrail, lCxSum, lCySum, lCxN);
        updateStick(rx, ry, rep.rx, rSector, rHist, rTrail, rCxSum, rCySum, rCxN);

        // Publish snapshot every ~8ms or on first reports so UI stays snappy with negligible lock contention
        if (total < 16 || total % 8 == 0) {
            ControllerSnapshot s{};
            s.connected = true;
            s.isDualSense = true;
            s.name = devName;
            s.vid = vid;
            s.pid = pid;
            s.transport = (inLen == 64) ? L"USB HID" : L"Bluetooth HID";
            s.lx = lx; s.ly = ly; s.rx = rx; s.ry = ry;
            s.rawLx = rep.lx; s.rawLy = rep.ly; s.rawRx = rep.rx; s.rawRy = rep.ry;
            s.l2 = rep.l2 / 255.0f; s.r2 = rep.r2 / 255.0f;
            s.batteryPct = rep.batteryPct;
            s.charging = rep.charging;
            s.totalReports = total;

            if (dts.size() >= 4) {
                std::vector<double> tmp(dts.begin(), dts.end());
                std::sort(tmp.begin(), tmp.end());
                double med = tmp[tmp.size() / 2];
                s.meanIntervalMs = med;
                size_t p99 = std::min(tmp.size() - 1, static_cast<size_t>(tmp.size() * 0.99));
                s.jitterP99Ms = std::max(0.0, tmp[p99] - med);
                s.pollHz = med > 0.1 ? std::clamp(1000.0 / med, 10.0, 8000.0) : 0.0;
                for (double dt : dts) {
                    if (s.recentIntervalsMs.size() >= 120) s.recentIntervalsMs.erase(s.recentIntervalsMs.begin());
                    s.recentIntervalsMs.push_back(static_cast<float>(dt));
                }
            }

            std::copy(std::begin(lSector), std::end(lSector), std::begin(s.leftSectorMax));
            std::copy(std::begin(rSector), std::end(rSector), std::begin(s.rightSectorMax));
            float lMx = lCxN ? static_cast<float>(lCxSum / lCxN) : 0.0f;
            float lMy = lCxN ? static_cast<float>(lCySum / lCxN) : 0.0f;
            float rMx = rCxN ? static_cast<float>(rCxSum / rCxN) : 0.0f;
            float rMy = rCxN ? static_cast<float>(rCySum / rCxN) : 0.0f;
            s.leftStats = ComputeStickStats(lSector, lMx, lMy, lHist);
            s.rightStats = ComputeStickStats(rSector, rMx, rMy, rHist);
            s.leftTrail.assign(lTrail.begin(), lTrail.end());
            s.rightTrail.assign(rTrail.begin(), rTrail.end());

            std::lock_guard<std::mutex> lk(mtx_);
            snap_ = std::move(s);
        }
    }

    if (hDev != INVALID_HANDLE_VALUE) CloseHandle(hDev);
    CloseHandle(ov.hEvent);
}

} // namespace ps
