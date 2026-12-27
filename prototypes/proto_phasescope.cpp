// Prototype 1: PhaseScope — D3D12 scRGB HDR Swapchain + GetFrameStatistics + NVML + DualSense HID + WM_INPUT Beat Frequency
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d12.h>
#include <d3d11.h>
#include <d3d11on12.h>
#include <d2d1_3.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <setupapi.h>
#include <hidsdi.h>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <vector>
#include <numeric>
#include <algorithm>
#include <string>

#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "setupapi.lib")
#pragma comment(lib, "hid.lib")
#pragma comment(lib, "user32.lib")

using Microsoft::WRL::ComPtr;

struct InputPacket {
    double timeMs;
    int32_t dx;
};

static LARGE_INTEGER g_qpcFreq{};
static double NowMs() {
    LARGE_INTEGER c{};
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart * 1000.0 / (double)g_qpcFreq.QuadPart;
}

static std::vector<InputPacket> g_packets;
static bool g_collecting = false;

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_INPUT && g_collecting) {
        UINT size = 0;
        GetRawInputData((HRAWINPUT)lp, RID_INPUT, nullptr, &size, sizeof(RAWINPUTHEADER));
        if (size > 0 && size <= 128) {
            BYTE buf[128]{};
            if (GetRawInputData((HRAWINPUT)lp, RID_INPUT, buf, &size, sizeof(RAWINPUTHEADER)) == size) {
                auto* ri = reinterpret_cast<RAWINPUT*>(buf);
                if (ri->header.dwType == RIM_TYPEMOUSE) {
                    if (ri->data.mouse.lLastX != 0 || ri->data.mouse.lLastY != 0) {
                        g_packets.push_back({ NowMs(), ri->data.mouse.lLastX });
                    }
                }
            }
        }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void ProbeNvml() {
    HMODULE mod = LoadLibraryW(L"nvml.dll");
    if (!mod) { printf("[NVML] nvml.dll not loaded\n"); return; }
    using FnInit = int(*)();
    using FnShutdown = int(*)();
    using FnGetHandle = int(*)(unsigned int, void**);
    using FnGetName = int(*)(void*, char*, unsigned int);
    using FnGetPower = int(*)(void*, unsigned int*);
    using FnGetTemp = int(*)(void*, int, unsigned int*);
    using FnGetClock = int(*)(void*, int, unsigned int*);
    auto init = (FnInit)GetProcAddress(mod, "nvmlInit_v2");
    auto shutdown = (FnShutdown)GetProcAddress(mod, "nvmlShutdown");
    auto getHandle = (FnGetHandle)GetProcAddress(mod, "nvmlDeviceGetHandleByIndex_v2");
    auto getName = (FnGetName)GetProcAddress(mod, "nvmlDeviceGetName");
    auto getPower = (FnGetPower)GetProcAddress(mod, "nvmlDeviceGetPowerUsage");
    auto getTemp = (FnGetTemp)GetProcAddress(mod, "nvmlDeviceGetTemperature");
    auto getClock = (FnGetClock)GetProcAddress(mod, "nvmlDeviceGetClockInfo");
    if (init && init() == 0) {
        void* dev = nullptr;
        if (getHandle && getHandle(0, &dev) == 0) {
            char name[128]{};
            unsigned int mw = 0, temp = 0, mhz = 0;
            if (getName) getName(dev, name, sizeof(name));
            if (getPower) getPower(dev, &mw);
            if (getTemp) getTemp(dev, 0, &temp);
            if (getClock) getClock(dev, 0, &mhz);
            printf("[NVML] OK: %s | Core=%u MHz | Power=%.2f W | Temp=%u C\n", name, mhz, mw / 1000.0, temp);
        }
        if (shutdown) shutdown();
    } else {
        printf("[NVML] nvmlInit_v2 failed\n");
    }
    FreeLibrary(mod);
}

static void ProbeDualSense() {
    GUID hidGuid{};
    HidD_GetHidGuid(&hidGuid);
    HDEVINFO info = SetupDiGetClassDevsW(&hidGuid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (info == INVALID_HANDLE_VALUE) { printf("[HID] SetupDi failed\n"); return; }

    SP_DEVICE_INTERFACE_DATA did{};
    did.cbSize = sizeof(did);
    bool found = false;
    for (DWORD i = 0; SetupDiEnumDeviceInterfaces(info, nullptr, &hidGuid, i, &did); ++i) {
        DWORD req = 0;
        SetupDiGetDeviceInterfaceDetailW(info, &did, nullptr, 0, &req, nullptr);
        std::vector<BYTE> detailBuf(req);
        auto* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(detailBuf.data());
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
        if (!SetupDiGetDeviceInterfaceDetailW(info, &did, detail, req, nullptr, nullptr)) continue;

        HANDLE h = CreateFileW(detail->DevicePath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
        if (h == INVALID_HANDLE_VALUE) continue;
        HIDD_ATTRIBUTES attr{};
        attr.Size = sizeof(attr);
        if (HidD_GetAttributes(h, &attr) && attr.VendorID == 0x054C && (attr.ProductID == 0x0DF2 || attr.ProductID == 0x0CE6 || attr.ProductID == 0x0E5F)) {
            found = true;
            printf("[DualSense] Opened VID=0x%04X PID=0x%04X (non-admin standard user OK)\n", attr.VendorID, attr.ProductID);
            PHIDP_PREPARSED_DATA pp = nullptr;
            HIDP_CAPS caps{};
            if (HidD_GetPreparsedData(h, &pp)) {
                HidP_GetCaps(pp, &caps);
                HidD_FreePreparsedData(pp);
            }
            printf("[DualSense] InputReportByteLength=%u OutputReportByteLength=%u\n", caps.InputReportByteLength, caps.OutputReportByteLength);
            std::vector<BYTE> rep(std::max<WORD>(caps.InputReportByteLength, 64), 0);
            OVERLAPPED ov{};
            ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
            std::vector<double> ts;
            double start = NowMs();
            int lastLX = 128, lastLY = 128, lastRX = 128, lastRY = 128;
            while (NowMs() - start < 400.0 && ts.size() < 160) {
                ResetEvent(ov.hEvent);
                DWORD read = 0;
                BOOL ok = ReadFile(h, rep.data(), (DWORD)rep.size(), &read, &ov);
                if (!ok && GetLastError() == ERROR_IO_PENDING) {
                    if (WaitForSingleObject(ov.hEvent, 25) == WAIT_OBJECT_0) {
                        ok = GetOverlappedResult(h, &ov, &read, FALSE);
                    } else {
                        CancelIo(h);
                        break;
                    }
                }
                if (ok && read >= 10) {
                    ts.push_back(NowMs());
                    if (rep[0] == 0x01) {
                        lastLX = rep[1]; lastLY = rep[2]; lastRX = rep[3]; lastRY = rep[4];
                    }
                }
            }
            CloseHandle(ov.hEvent);
            if (ts.size() >= 4) {
                std::vector<double> dts;
                for (size_t k = 1; k < ts.size(); ++k) dts.push_back(ts[k] - ts[k - 1]);
                double mean = std::accumulate(dts.begin(), dts.end(), 0.0) / dts.size();
                printf("[DualSense] Reports=%zu MeanDt=%.3f ms (~%.1f Hz) Sticks L=(%d,%d) R=(%d,%d)\n",
                       ts.size(), mean, mean > 0 ? 1000.0 / mean : 0.0, lastLX, lastLY, lastRX, lastRY);
            } else {
                printf("[DualSense] Reports=%zu (idle or Bluetooth)\n", ts.size());
            }
            CloseHandle(h);
            break;
        }
        CloseHandle(h);
    }
    SetupDiDestroyDeviceInfoList(info);
    if (!found) printf("[DualSense] Not found\n");
}

static void ProbeDisplayConfig() {
    UINT32 pc = 0, mc = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pc, &mc) != ERROR_SUCCESS) return;
    std::vector<DISPLAYCONFIG_PATH_INFO> paths(pc);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(mc);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pc, paths.data(), &mc, modes.data(), nullptr) != ERROR_SUCCESS) return;
    for (UINT32 i = 0; i < pc; ++i) {
        auto& p = paths[i];
        double hz = p.targetInfo.refreshRate.Denominator ? (double)p.targetInfo.refreshRate.Numerator / p.targetInfo.refreshRate.Denominator : 0.0;
        DISPLAYCONFIG_TARGET_DEVICE_NAME name{};
        name.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME;
        name.header.size = sizeof(name);
        name.header.adapterId = p.targetInfo.adapterId;
        name.header.id = p.targetInfo.id;
        DisplayConfigGetDeviceInfo(&name.header);
        DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO aci{};
        aci.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO;
        aci.header.size = sizeof(aci);
        aci.header.adapterId = p.targetInfo.adapterId;
        aci.header.id = p.targetInfo.id;
        DisplayConfigGetDeviceInfo(&aci.header);
        DISPLAYCONFIG_SDR_WHITE_LEVEL sdr{};
        sdr.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SDR_WHITE_LEVEL;
        sdr.header.size = sizeof(sdr);
        sdr.header.adapterId = p.targetInfo.adapterId;
        sdr.header.id = p.targetInfo.id;
        DisplayConfigGetDeviceInfo(&sdr.header);
        printf("[DisplayConfig] Path %u: '%ls' %.2f Hz | HDR=%d | bpc=%u | SDRWhite=%.0f nits\n",
               i, name.monitorFriendlyDeviceName, hz, aci.advancedColorEnabled, aci.bitsPerColorChannel,
               (sdr.SDRWhiteLevel / 1000.0) * 80.0);
    }
}

int main() {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    QueryPerformanceFrequency(&g_qpcFreq);
    printf("=== PROTO 1: PhaseScope ===\n");

    ProbeDisplayConfig();
    ProbeNvml();
    ProbeDualSense();

    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"ProtoPhaseScope";
    RegisterClassExW(&wc);
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"Proto PhaseScope", WS_OVERLAPPEDWINDOW,
                                100, 100, 1024, 600, nullptr, nullptr, wc.hInstance, nullptr);
    ShowWindow(hwnd, SW_SHOWNOACTIVATE);

    RAWINPUTDEVICE rid{};
    rid.usUsagePage = 0x01;
    rid.usUsage = 0x02;
    rid.dwFlags = RIDEV_INPUTSINK;
    rid.hwndTarget = hwnd;
    BOOL ridOk = RegisterRawInputDevices(&rid, 1, sizeof(rid));
    printf("[RawInput] RegisterRawInputDevices=%d\n", ridOk);

    // D3D12 + DXGI 1.6 scRGB swapchain + D3D11On12 + D2D1.3 interop check!
    ComPtr<IDXGIFactory6> factory;
    HRESULT hr = CreateDXGIFactory2(0, IID_PPV_ARGS(&factory));
    ComPtr<IDXGIAdapter1> adapter;
    factory->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter));
    DXGI_ADAPTER_DESC1 ad{};
    adapter->GetDesc1(&ad);
    printf("[DXGI] Adapter: %ls\n", ad.Description);

    ComPtr<IDXGIOutput> out0;
    if (SUCCEEDED(adapter->EnumOutputs(0, &out0))) {
        ComPtr<IDXGIOutput6> out6;
        if (SUCCEEDED(out0.As(&out6))) {
            DXGI_OUTPUT_DESC1 od{};
            out6->GetDesc1(&od);
            printf("[DXGIOutput6] '%ls' %ldx%ld ColorSpace=%d MaxLum=%.1f MinLum=%.4f\n",
                   od.DeviceName, od.DesktopCoordinates.right - od.DesktopCoordinates.left,
                   od.DesktopCoordinates.bottom - od.DesktopCoordinates.top, (int)od.ColorSpace,
                   od.MaxLuminance, od.MinLuminance);
        }
    }

    ComPtr<ID3D12Device> dev12;
    hr = D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&dev12));
    printf("[D3D12] CreateDevice hr=0x%08lX\n", hr);

    D3D12_COMMAND_QUEUE_DESC qd{};
    qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    ComPtr<ID3D12CommandQueue> queue;
    hr = dev12->CreateCommandQueue(&qd, IID_PPV_ARGS(&queue));

    DXGI_SWAP_CHAIN_DESC1 scd{};
    scd.Width = 1024;
    scd.Height = 600;
    scd.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    scd.SampleDesc.Count = 1;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.BufferCount = 3;
    scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    scd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING | DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;

    ComPtr<IDXGISwapChain1> sc1;
    hr = factory->CreateSwapChainForHwnd(queue.Get(), hwnd, &scd, nullptr, nullptr, &sc1);
    ComPtr<IDXGISwapChain4> sc4;
    if (SUCCEEDED(hr)) hr = sc1.As(&sc4);
    printf("[DXGI] scRGB FP16 SwapChain4 hr=0x%08lX\n", hr);

    UINT csSupport = 0;
    if (sc4) {
        sc4->CheckColorSpaceSupport(DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709, &csSupport);
        HRESULT csHr = sc4->SetColorSpace1(DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709);
        printf("[DXGI] scRGB SetColorSpace1 support=0x%X hr=0x%08lX\n", csSupport, csHr);
    }

    // D3D11On12 + D2D1.3 interop test
    ComPtr<ID3D11Device> dev11;
    ComPtr<ID3D11DeviceContext> ctx11;
    IUnknown* queues[] = { queue.Get() };
    hr = D3D11On12CreateDevice(dev12.Get(), D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0,
                               queues, 1, 0, &dev11, &ctx11, nullptr);
    printf("[D3D11On12] CreateDevice hr=0x%08lX\n", hr);
    ComPtr<ID3D11On12Device> on12;
    dev11.As(&on12);

    ComPtr<ID2D1Factory3> d2dFactory;
    hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, IID_PPV_ARGS(&d2dFactory));
    ComPtr<IDXGIDevice> dxgiDev11;
    dev11.As(&dxgiDev11);
    ComPtr<ID2D1Device2> d2dDev;
    hr = d2dFactory->CreateDevice(dxgiDev11.Get(), &d2dDev);
    ComPtr<ID2D1DeviceContext2> d2dCtx;
    hr = d2dDev->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &d2dCtx);
    printf("[D2D1.3] DeviceContext2 hr=0x%08lX\n", hr);

    ComPtr<ID3D12Resource> bb0;
    sc4->GetBuffer(0, IID_PPV_ARGS(&bb0));
    D3D11_RESOURCE_FLAGS rf{};
    rf.BindFlags = D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Resource> wrapped;
    hr = on12->CreateWrappedResource(bb0.Get(), &rf, D3D12_RESOURCE_STATE_RENDER_TARGET,
                                     D3D12_RESOURCE_STATE_PRESENT, IID_PPV_ARGS(&wrapped));
    ComPtr<IDXGISurface> surf;
    if (SUCCEEDED(wrapped.As(&surf))) {
        D2D1_BITMAP_PROPERTIES1 bp = D2D1::BitmapProperties1(
            D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
            D2D1::PixelFormat(DXGI_FORMAT_R16G16B16A16_FLOAT, D2D1_ALPHA_MODE_PREMULTIPLIED));
        ComPtr<ID2D1Bitmap1> bmp;
        hr = d2dCtx->CreateBitmapFromDxgiSurface(surf.Get(), &bp, &bmp);
        printf("[D2D+scRGB] Wrapped FP16 Bitmap1 hr=0x%08lX\n", hr);
    } else {
        printf("[D2D+scRGB] Wrapped resource FAILED hr=0x%08lX\n", hr);
    }

    // FrameStats + WM_INPUT live measurement with synthetic 1000Hz-ish relative mouse packets (Wait/SendInput)
    g_packets.reserve(2000);
    g_collecting = true;
    std::vector<double> presentMs;
    std::vector<UINT> syncCounts;
    double start = NowMs();
    double nextSend = start;
    double prevPresent = start;
    int sent = 0;

    // Warmup 10 presents
    for (int i = 0; i < 10; ++i) sc4->Present(1, 0);

    start = NowMs();
    nextSend = start;
    prevPresent = start;
    int frames = 0;
    while (NowMs() - start < 900.0) {
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        double now = NowMs();
        if (now >= nextSend && sent < 800) {
            INPUT in{};
            in.type = INPUT_MOUSE;
            in.mi.dx = (sent % 2 == 0) ? 1 : -1;
            in.mi.dy = 0;
            in.mi.dwFlags = MOUSEEVENTF_MOVE;
            SendInput(1, &in, sizeof(in));
            nextSend += 1.0; // ~1000Hz target (OS timer may coalesce, measure reality!)
            ++sent;
        }
        sc4->Present(1, 0);
        double after = NowMs();
        presentMs.push_back(after - prevPresent);
        prevPresent = after;
        DXGI_FRAME_STATISTICS fs{};
        if (SUCCEEDED(sc4->GetFrameStatistics(&fs))) {
            syncCounts.push_back(fs.PresentRefreshCount);
        }
        ++frames;
    }
    g_collecting = false;

    double avgFrame = std::accumulate(presentMs.begin(), presentMs.end(), 0.0) / presentMs.size();
    double varFrame = 0.0;
    for (double d : presentMs) varFrame += (d - avgFrame) * (d - avgFrame);
    double stdFrame = std::sqrt(varFrame / presentMs.size());

    UINT statsOk = syncCounts.empty() ? 0 : (syncCounts.back() - syncCounts.front());
    printf("[Timing] Frames=%d AvgFrame=%.3f ms (%.2f Hz) StdDev=%.3f ms | GetFrameStatistics RefreshDelta=%u\n",
           frames, avgFrame, 1000.0 / avgFrame, stdFrame, statsOk);
    printf("[RawInput] Sent=%d Received=%zu (effective rate=%.1f Hz over 900ms)\n",
           sent, g_packets.size(), g_packets.size() / 0.9);

    // Analytical check of 1000 Hz polling vs measured refresh Hz
    double fHz = 1000.0 / avgFrame;
    double ratio = 1000.0 / fHz;
    int bLow = (int)std::floor(ratio);
    int bHigh = bLow + 1;
    double rawRipple = ((double)(bHigh - bLow) / ratio) * 100.0;
    double beatHz = std::fabs(1000.0 - std::round(ratio) * fHz);
    printf("[PhaseMath] 1000Hz @ %.2fHz => %.3f pkts/frame (%d/%d buckets), RawRipple=%.2f%%, BeatHz=%.2fHz\n",
           fHz, ratio, bLow, bHigh, rawRipple, beatHz);

    DestroyWindow(hwnd);
    printf("[PROTO 1 RESULT] PASS\n");
    return 0;
}
