#pragma once
#include <string>
#include <windows.h>

namespace ps {

struct GpuTelemetry {
    bool available = false;
    std::wstring gpuName = L"GPU";
    unsigned int coreClockMhz = 0;
    unsigned int memClockMhz = 0;
    double powerWatts = 0.0;
    unsigned int tempC = 0;
    unsigned int utilPct = 0;
};

class NvmlProbe {
public:
    NvmlProbe() = default;
    ~NvmlProbe();
    NvmlProbe(const NvmlProbe&) = delete;
    NvmlProbe& operator=(const NvmlProbe&) = delete;

    bool Initialize();
    void Shutdown();
    void Poll();
    const GpuTelemetry& Data() const { return data_; }

private:
    HMODULE mod_ = nullptr;
    void* device_ = nullptr;
    bool initialized_ = false;
    GpuTelemetry data_{};

    using FnInit = int(*)();
    using FnShutdown = int(*)();
    using FnGetHandle = int(*)(unsigned int, void**);
    using FnGetName = int(*)(void*, char*, unsigned int);
    using FnGetPower = int(*)(void*, unsigned int*);
    using FnGetTemp = int(*)(void*, int, unsigned int*);
    using FnGetClock = int(*)(void*, int, unsigned int*);
    struct UtilRates { unsigned int gpu; unsigned int memory; };
    using FnGetUtil = int(*)(void*, UtilRates*);

    FnShutdown fnShutdown_ = nullptr;
    FnGetPower fnPower_ = nullptr;
    FnGetTemp fnTemp_ = nullptr;
    FnGetClock fnClock_ = nullptr;
    FnGetUtil fnUtil_ = nullptr;
};

} // namespace ps
