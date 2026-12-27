#include "app.h"
#include <windows.h>
#include <shellapi.h>
#include <algorithm>
#include <string>

static ps::LaunchOptions ParseCommandLine() {
    ps::LaunchOptions opts{};
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return opts;

    for (int i = 1; i < argc; ++i) {
        std::wstring arg = argv[i];
        if (arg == L"--capture" && i + 1 < argc) { opts.capturePath = argv[++i]; }
        else if (arg == L"--portable" && i + 1 < argc) { opts.portableDir = argv[++i]; }
        else if (arg == L"--view" && i + 1 < argc) { opts.initialView = std::clamp(_wtoi(argv[++i]), 0, 3); }
        else if (arg == L"--scene" && i + 1 < argc) { opts.initialScene = std::clamp(_wtoi(argv[++i]), 0, 2); }
        else if (arg == L"--poll" && i + 1 < argc) {
            int hz = _wtoi(argv[++i]);
            constexpr int kValidPolls[] = { 0, 125, 250, 500, 1000, 2000, 4000, 8000 };
            for (int v : kValidPolls) {
                if (v == hz) { opts.forcePollHz = hz; break; }
            }
        }
        else if (arg == L"--frames" && i + 1 < argc) { opts.captureFrames = std::clamp(_wtoi(argv[++i]), 1, 600); }
        else if (arg == L"--width" && i + 1 < argc) { opts.width = std::clamp(_wtoi(argv[++i]), 640, 7680); }
        else if (arg == L"--height" && i + 1 < argc) { opts.height = std::clamp(_wtoi(argv[++i]), 480, 4320); }
        else if (arg == L"--theme" && i + 1 < argc) {
            std::wstring t = argv[++i];
            if (t == L"dark") opts.forceTheme = 0;
            else if (t == L"light") opts.forceTheme = 1;
        }
        else if (arg == L"--sweep") { opts.startSweep = true; }
        else if (arg == L"--self-test") { opts.selfTest = true; }
    }
    LocalFree(argv);
    return opts;
}

int WINAPI wWinMain(_In_ HINSTANCE hInst, _In_opt_ HINSTANCE, _In_ LPWSTR, _In_ int) {
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    ps::LaunchOptions opts = ParseCommandLine();
    ps::PhaseScopeApp app;
    int rc = app.Run(hInst, opts);

    if (SUCCEEDED(hr)) CoUninitialize();
    return rc;
}
