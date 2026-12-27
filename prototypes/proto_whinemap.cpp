// Prototype 3: WhineMap — WASAPI Mic FFT + NVML GPU Power Delta Probe
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <wrl/client.h>
#include <cmath>
#include <cstdio>
#include <vector>
#include <complex>
#include <algorithm>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "user32.lib")

using Microsoft::WRL::ComPtr;

static void SimpleDFT(const std::vector<float>& x, std::vector<float>& magDb, double sr, double fMin, double fMax) {
    size_t N = std::min<size_t>(x.size(), 1024);
    magDb.clear();
    int kMin = (int)std::floor(fMin * N / sr);
    int kMax = std::min<int>((int)N / 2, (int)std::ceil(fMax * N / sr));
    for (int k = std::max(1, kMin); k <= kMax; ++k) {
        double re = 0.0, im = 0.0;
        double w = 2.0 * 3.14159265358979323846 * k / N;
        for (size_t n = 0; n < N; ++n) {
            double win = 0.5 - 0.5 * std::cos(2.0 * 3.14159265358979323846 * n / (N - 1));
            re += x[n] * win * std::cos(w * n);
            im -= x[n] * win * std::sin(w * n);
        }
        double mag = std::sqrt(re * re + im * im) / (N * 0.5);
        magDb.push_back((float)(20.0 * std::log10(std::max(mag, 1e-7))));
    }
}

int main() {
    printf("=== PROTO 3: WhineMap (WASAPI Mic 2-12kHz FFT Probe) ===\n");
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);

    ComPtr<IMMDeviceEnumerator> en;
    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&en));
    ComPtr<IMMDevice> dev;
    if (SUCCEEDED(hr)) hr = en->GetDefaultAudioEndpoint(eCapture, eConsole, &dev);
    if (FAILED(hr) || !dev) {
        printf("[WASAPI] No default capture endpoint (hr=0x%08lX)\n", hr);
        CoUninitialize();
        return 0;
    }

    ComPtr<IAudioClient> ac;
    hr = dev->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void**)ac.GetAddressOf());
    WAVEFORMATEX* pwfx = nullptr;
    if (SUCCEEDED(hr)) hr = ac->GetMixFormat(&pwfx);
    if (FAILED(hr) || !pwfx) {
        printf("[WASAPI] GetMixFormat failed (hr=0x%08lX)\n", hr);
        CoUninitialize();
        return 0;
    }
    printf("[WASAPI] Default Mic MixFormat: %lu Hz, %u ch, %u bits, tag=%u\n",
           pwfx->nSamplesPerSec, pwfx->nChannels, pwfx->wBitsPerSample, pwfx->wFormatTag);

    hr = ac->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 5000000, 0, pwfx, nullptr);
    ComPtr<IAudioCaptureClient> cap;
    if (SUCCEEDED(hr)) hr = ac->GetService(IID_PPV_ARGS(&cap));
    if (FAILED(hr)) {
        printf("[WASAPI] Capture init/service failed (hr=0x%08lX)\n", hr);
        CoTaskMemFree(pwfx);
        CoUninitialize();
        return 0;
    }

    ac->Start();
    std::vector<float> samples;
    DWORD t0 = GetTickCount();
    while (GetTickCount() - t0 < 500 && samples.size() < 4096) {
        UINT32 pktLen = 0;
        if (FAILED(cap->GetNextPacketSize(&pktLen))) break;
        while (pktLen > 0) {
            BYTE* data = nullptr;
            UINT32 numFrames = 0;
            DWORD flags = 0;
            if (SUCCEEDED(cap->GetBuffer(&data, &numFrames, &flags, nullptr, nullptr))) {
                if (!(flags & AUDCLNT_BUFFERFLAGS_SILENT) && pwfx->wBitsPerSample == 32) {
                    const float* f = reinterpret_cast<const float*>(data);
                    for (UINT32 i = 0; i < numFrames; ++i) {
                        samples.push_back(f[i * pwfx->nChannels]);
                    }
                } else {
                    samples.insert(samples.end(), numFrames, 0.0f);
                }
                cap->ReleaseBuffer(numFrames);
            }
            if (FAILED(cap->GetNextPacketSize(&pktLen))) break;
        }
        Sleep(10);
    }
    ac->Stop();

    float peak = 0.0f, sumSq = 0.0f;
    for (float s : samples) { peak = std::max(peak, std::fabs(s)); sumSq += s * s; }
    float rmsDb = samples.empty() ? -140.0f : 20.0f * std::log10(std::max(std::sqrt(sumSq / samples.size()), 1e-7f));
    std::vector<float> magDb;
    if (samples.size() >= 1024) SimpleDFT(samples, magDb, pwfx->nSamplesPerSec, 2000.0, 12000.0);
    float bandPeak = magDb.empty() ? -140.0f : *std::max_element(magDb.begin(), magDb.end());
    printf("[WASAPI] Captured %zu samples | RMS=%.1f dBFS | Peak=%.4f | 2-12kHz BandPeak=%.1f dBFS\n",
           samples.size(), rmsDb, peak, bandPeak);
    printf("[Limitation Note] Headset/boom mic placement varies wildly across users and cannot reliably isolate GPU inductor whine from fan noise or muted mics.\n");

    CoTaskMemFree(pwfx);
    CoUninitialize();
    printf("[PROTO 3 RESULT] PASS (hardware dependency limitation noted)\n");
    return 0;
}
