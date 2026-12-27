// Tiny DPI-aware V2 window screenshot tool using PrintWindow(PW_RENDERFULLCONTENT)
// Captures the exact framed OS window (including titlebar and borders) to PNG via WIC.
#include <windows.h>
#include <dwmapi.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <cstdio>
#include <cstdlib>
#include <vector>

#ifndef PW_RENDERFULLCONTENT
#define PW_RENDERFULLCONTENT 0x00000002
#endif

using Microsoft::WRL::ComPtr;

int wmain(int argc, wchar_t** argv) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (argc < 3) {
        wprintf(L"Usage: win_capture.exe <pid> <output.png>\n");
        return 1;
    }
    DWORD targetPid = static_cast<DWORD>(_wtoi(argv[1]));
    const wchar_t* outPath = argv[2];

    struct FindCtx { DWORD pid; HWND hwnd; } ctx{ targetPid, nullptr };
    EnumWindows([](HWND h, LPARAM lp) -> BOOL {
        auto* c = reinterpret_cast<FindCtx*>(lp);
        DWORD p = 0;
        GetWindowThreadProcessId(h, &p);
        if (p == c->pid && IsWindowVisible(h) && GetWindowTextLengthW(h) > 0) {
            c->hwnd = h;
            return FALSE;
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&ctx));

    if (!ctx.hwnd) {
        wprintf(L"Window not found for PID %lu\n", targetPid);
        return 2;
    }

    RECT rc{};
    if (FAILED(DwmGetWindowAttribute(ctx.hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &rc, sizeof(rc)))) {
        GetWindowRect(ctx.hwnd, &rc);
    }
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return 3;

    HDC hdcScreen = GetDC(nullptr);
    HDC hdcMem = CreateCompatibleDC(hdcScreen);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h; // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP hbm = CreateDIBSection(hdcMem, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ old = SelectObject(hdcMem, hbm);

    BOOL ok = PrintWindow(ctx.hwnd, hdcMem, PW_RENDERFULLCONTENT);
    if (!ok) {
        ok = PrintWindow(ctx.hwnd, hdcMem, 0);
    }

    bool saved = false;
    if (ok && bits) {
        HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        ComPtr<IWICImagingFactory> wic;
        if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)))) {
            ComPtr<IWICStream> stream;
            ComPtr<IWICBitmapEncoder> enc;
            ComPtr<IWICBitmapFrameEncode> frame;
            if (SUCCEEDED(wic->CreateStream(&stream)) &&
                SUCCEEDED(stream->InitializeFromFilename(outPath, GENERIC_WRITE)) &&
                SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) &&
                SUCCEEDED(enc->Initialize(stream.Get(), WICBitmapEncoderNoCache)) &&
                SUCCEEDED(enc->CreateNewFrame(&frame, nullptr)) &&
                SUCCEEDED(frame->Initialize(nullptr)) &&
                SUCCEEDED(frame->SetSize(w, h))) {
                WICPixelFormatGUID pf = GUID_WICPixelFormat32bppBGRA;
                frame->SetPixelFormat(&pf);
                frame->WritePixels(h, w * 4, w * h * 4, reinterpret_cast<BYTE*>(bits));
                frame->Commit();
                enc->Commit();
                saved = true;
            }
        }
        if (SUCCEEDED(hr)) CoUninitialize();
    }

    SelectObject(hdcMem, old);
    DeleteObject(hbm);
    DeleteDC(hdcMem);
    ReleaseDC(nullptr, hdcScreen);
    if (!saved) {
        wprintf(L"Failed to capture window %p (%dx%d)\n", ctx.hwnd, w, h);
        return 4;
    }
    wprintf(L"Captured %dx%d to %ls\n", w, h, outPath);
    return 0;
}
