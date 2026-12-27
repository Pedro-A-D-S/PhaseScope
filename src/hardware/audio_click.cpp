#include "hardware/audio_click.h"
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <wrl/client.h>
#include <cmath>
#include <algorithm>

using Microsoft::WRL::ComPtr;

namespace ps {

AcousticBeatClick::~AcousticBeatClick() {
    running_.store(false);
    if (worker_.joinable()) worker_.join();
}

void AcousticBeatClick::SetEnabled(bool enabled) {
    enabled_.store(enabled);
    if (enabled && !running_.exchange(true)) {
        worker_ = std::thread(&AcousticBeatClick::ThreadMain, this);
    }
}

void AcousticBeatClick::TriggerTick() {
    if (!enabled_.load()) return;
    int cur = pendingTicks_.load();
    if (cur < 4) pendingTicks_.fetch_add(1);
}

void AcousticBeatClick::ThreadMain() {
    HRESULT coHr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ComPtr<IMMDeviceEnumerator> en;
    ComPtr<IMMDevice> dev;
    ComPtr<IAudioClient> ac;
    ComPtr<IAudioRenderClient> rc;
    WAVEFORMATEX* pwfx = nullptr;

    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&en));
    if (SUCCEEDED(hr)) hr = en->GetDefaultAudioEndpoint(eRender, eConsole, &dev);
    if (SUCCEEDED(hr)) hr = dev->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(ac.GetAddressOf()));
    if (SUCCEEDED(hr)) hr = ac->GetMixFormat(&pwfx);
    if (SUCCEEDED(hr)) hr = ac->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 500000, 0, pwfx, nullptr);
    UINT32 bufFrames = 0;
    if (SUCCEEDED(hr)) hr = ac->GetBufferSize(&bufFrames);
    if (SUCCEEDED(hr)) hr = ac->GetService(IID_PPV_ARGS(&rc));
    if (SUCCEEDED(hr)) hr = ac->Start();

    if (FAILED(hr) || !pwfx || bufFrames == 0) {
        available_.store(false);
        if (pwfx) CoTaskMemFree(pwfx);
        if (SUCCEEDED(coHr)) CoUninitialize();
        running_.store(false);
        return;
    }

    const double sr = pwfx->nSamplesPerSec;
    const UINT ch = pwfx->nChannels;
    const UINT bps = pwfx->wBitsPerSample;
    int envPos = 100000;
    const int tickLen = static_cast<int>(sr * 0.0025); // 2.5 ms precision click

    while (running_.load()) {
        if (!enabled_.load()) {
            Sleep(25);
            continue;
        }
        if (pendingTicks_.load() > 0) {
            pendingTicks_.fetch_sub(1);
            envPos = 0;
        }

        UINT32 pad = 0;
        if (FAILED(ac->GetCurrentPadding(&pad))) break;
        UINT32 avail = bufFrames > pad ? (bufFrames - pad) : 0;
        if (avail > 0) {
            BYTE* dst = nullptr;
            if (SUCCEEDED(rc->GetBuffer(avail, &dst))) {
                if (bps == 32) {
                    float* f = reinterpret_cast<float*>(dst);
                    for (UINT32 i = 0; i < avail; ++i) {
                        float sample = 0.0f;
                        if (envPos < tickLen) {
                            double t = static_cast<double>(envPos) / sr;
                            double env = std::exp(-envPos / (sr * 0.00055));
                            sample = static_cast<float>(0.14 * env * std::sin(2.0 * 3.14159265358979323846 * 1480.0 * t));
                            ++envPos;
                        }
                        for (UINT c = 0; c < ch; ++c) f[i * ch + c] = sample;
                    }
                } else {
                    std::fill(dst, dst + avail * pwfx->nBlockAlign, static_cast<BYTE>(0));
                }
                rc->ReleaseBuffer(avail, 0);
            }
        }
        Sleep(4);
    }

    ac->Stop();
    CoTaskMemFree(pwfx);
    if (SUCCEEDED(coHr)) CoUninitialize();
}

} // namespace ps
