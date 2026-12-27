#include "hardware/nvml_probe.h"

namespace ps {

NvmlProbe::~NvmlProbe() {
    Shutdown();
}

bool NvmlProbe::Initialize() {
    if (initialized_) return true;
    mod_ = LoadLibraryExW(L"nvml.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!mod_) {
        data_.available = false;
        data_.gpuName = L"Non-NVIDIA GPU";
        return false;
    }

    auto fnInit = reinterpret_cast<FnInit>(GetProcAddress(mod_, "nvmlInit_v2"));
    auto fnGetHandle = reinterpret_cast<FnGetHandle>(GetProcAddress(mod_, "nvmlDeviceGetHandleByIndex_v2"));
    auto fnGetName = reinterpret_cast<FnGetName>(GetProcAddress(mod_, "nvmlDeviceGetName"));
    fnShutdown_ = reinterpret_cast<FnShutdown>(GetProcAddress(mod_, "nvmlShutdown"));
    fnPower_ = reinterpret_cast<FnGetPower>(GetProcAddress(mod_, "nvmlDeviceGetPowerUsage"));
    fnTemp_ = reinterpret_cast<FnGetTemp>(GetProcAddress(mod_, "nvmlDeviceGetTemperature"));
    fnClock_ = reinterpret_cast<FnGetClock>(GetProcAddress(mod_, "nvmlDeviceGetClockInfo"));
    fnUtil_ = reinterpret_cast<FnGetUtil>(GetProcAddress(mod_, "nvmlDeviceGetUtilizationRates"));

    if (!fnInit || !fnGetHandle || fnInit() != 0 || fnGetHandle(0, &device_) != 0) {
        FreeLibrary(mod_);
        mod_ = nullptr;
        data_.available = false;
        return false;
    }

    char name[128]{};
    if (fnGetName && fnGetName(device_, name, sizeof(name)) == 0) {
        int len = MultiByteToWideChar(CP_UTF8, 0, name, -1, nullptr, 0);
        if (len > 1) {
            std::wstring wn(static_cast<size_t>(len - 1), L'\0');
            MultiByteToWideChar(CP_UTF8, 0, name, -1, wn.data(), len - 1);
            // Compact "NVIDIA GeForce RTX 5080" -> "RTX 5080" for clean header pill
            auto p = wn.find(L"RTX ");
            if (p == std::wstring::npos) p = wn.find(L"GTX ");
            data_.gpuName = (p != std::wstring::npos) ? wn.substr(p) : wn;
        }
    }
    data_.available = true;
    initialized_ = true;
    Poll();
    return true;
}

void NvmlProbe::Poll() {
    if (!initialized_ || !device_) return;
    unsigned int val = 0;
    if (fnClock_ && fnClock_(device_, 0 /*GRAPHICS*/, &val) == 0) data_.coreClockMhz = val;
    if (fnClock_ && fnClock_(device_, 2 /*MEM*/, &val) == 0) data_.memClockMhz = val;
    if (fnPower_ && fnPower_(device_, &val) == 0) data_.powerWatts = val / 1000.0;
    if (fnTemp_ && fnTemp_(device_, 0 /*GPU*/, &val) == 0) data_.tempC = val;
    UtilRates ur{};
    if (fnUtil_ && fnUtil_(device_, &ur) == 0) data_.utilPct = ur.gpu;
}

void NvmlProbe::Shutdown() {
    if (initialized_ && fnShutdown_) fnShutdown_();
    if (mod_) FreeLibrary(mod_);
    mod_ = nullptr;
    device_ = nullptr;
    initialized_ = false;
}

} // namespace ps
