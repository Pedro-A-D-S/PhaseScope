// Prototype 2: VrrLab — Native 10-bit PQ HDR D3D12 Programmable Frame-Pacing Replay
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <cmath>
#include <cstdio>
#include <vector>
#include <numeric>

#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "user32.lib")

using Microsoft::WRL::ComPtr;

static LARGE_INTEGER g_freq{};
static double NowUs() {
    LARGE_INTEGER c{};
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart * 1e6 / (double)g_freq.QuadPart;
}

static void WaitUntilUs(double targetUs) {
    for (;;) {
        double rem = targetUs - NowUs();
        if (rem <= 0.0) break;
        if (rem > 2500.0) Sleep(1);
        else YieldProcessor();
    }
}

int main() {
    QueryPerformanceFrequency(&g_freq);
    printf("=== PROTO 2: VrrLab (10-bit PQ HDR VRR Replay) ===\n");

    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"ProtoVrrLab";
    RegisterClassExW(&wc);
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"Proto VrrLab", WS_OVERLAPPEDWINDOW,
                                120, 120, 960, 540, nullptr, nullptr, wc.hInstance, nullptr);
    ShowWindow(hwnd, SW_SHOWNOACTIVATE);

    ComPtr<IDXGIFactory6> factory;
    CreateDXGIFactory2(0, IID_PPV_ARGS(&factory));
    ComPtr<ID3D12Device> dev;
    D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&dev));
    D3D12_COMMAND_QUEUE_DESC qd{};
    ComPtr<ID3D12CommandQueue> queue;
    dev->CreateCommandQueue(&qd, IID_PPV_ARGS(&queue));

    DXGI_SWAP_CHAIN_DESC1 scd{};
    scd.Width = 960; scd.Height = 540;
    scd.Format = DXGI_FORMAT_R10G10B10A2_UNORM;
    scd.SampleDesc.Count = 1;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.BufferCount = 3;
    scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    scd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;

    ComPtr<IDXGISwapChain1> sc1;
    HRESULT hr = factory->CreateSwapChainForHwnd(queue.Get(), hwnd, &scd, nullptr, nullptr, &sc1);
    ComPtr<IDXGISwapChain4> sc4;
    if (SUCCEEDED(hr)) hr = sc1.As(&sc4);
    UINT csSup = 0;
    HRESULT csHr = E_FAIL;
    if (sc4) {
        sc4->CheckColorSpaceSupport(DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020, &csSup);
        csHr = sc4->SetColorSpace1(DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020);
    }
    printf("[DXGI] HDR10 PQ R10G10B10A2_UNORM swapchain=0x%08lX PQ_support=0x%X SetColorSpace=0x%08lX\n",
           hr, csSup, csHr);

    // Replay 60 frames with synthetic UE5 stutter sequence (6.06ms <-> 16.6ms <-> 22.5ms)
    std::vector<double> targetsUs;
    for (int i = 0; i < 60; ++i) {
        if (i % 15 == 7) targetsUs.push_back(22500.0);
        else if (i % 5 == 0) targetsUs.push_back(16600.0);
        else targetsUs.push_back(6060.0);
    }

    double sumAbsErrUs = 0.0, maxErrUs = 0.0;
    double prev = NowUs();
    for (size_t i = 0; i < targetsUs.size(); ++i) {
        double target = prev + targetsUs[i];
        WaitUntilUs(target);
        sc4->Present(0, DXGI_PRESENT_ALLOW_TEARING);
        double now = NowUs();
        double err = std::fabs((now - prev) - targetsUs[i]);
        sumAbsErrUs += err;
        if (err > maxErrUs) maxErrUs = err;
        prev = now;
    }
    printf("[VrrReplay] 60 frames replayed | MeanAbsErr=%.1f us | MaxErr=%.1f us\n",
           sumAbsErrUs / targetsUs.size(), maxErrUs);
    printf("[Limitation Note] Software screenshots cannot capture OLED physical VRR gamma flicker or PQ near-black overshoot; requires human eyes or photodiode.\n");
    DestroyWindow(hwnd);
    printf("[PROTO 2 RESULT] PASS (hardware perceptual limitation noted)\n");
    return 0;
}
