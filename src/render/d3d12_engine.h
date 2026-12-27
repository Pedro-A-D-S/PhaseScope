#pragma once
#include "ui/layout.h"
#include <windows.h>
#include <d3d12.h>
#include <d3d11.h>
#include <d3d11on12.h>
#include <d2d1_3.h>
#include <dwrite_3.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <functional>
#include <string>
#include <cstdint>

namespace ps {

struct PanStageParams {
    RectF stageRectDip;
    float rawOffset = 0.0f;
    float smoothOffset = 0.0f;
    float prevRawOffset = 0.0f;
    float prevSmoothOffset = 0.0f;
    float curtainX = 0.5f;
    int viewMode = 0;        // 0=Split, 1=Raw, 2=Smooth
    int scene = 0;           // 0=Vernier, 1=Space, 2=Sightline
    float timeSec = 0.0f;
    float rawRippleNorm = 0.0f;
    bool lightTheme = false;
};

struct FrameStatsInfo {
    UINT refreshCount = 0;
    double syncQpcMs = 0.0;
    bool valid = false;
};

class D3D12Engine {
public:
    D3D12Engine() = default;
    ~D3D12Engine();
    D3D12Engine(const D3D12Engine&) = delete;
    D3D12Engine& operator=(const D3D12Engine&) = delete;

    bool Initialize(HWND hwnd, uint32_t width, uint32_t height, bool preferHdr, double sdrWhiteNits);
    void Shutdown();
    bool Resize(uint32_t width, uint32_t height, bool preferHdr, double sdrWhiteNits);

    void SetDpi(float dpiScale);
    void SetSdrWhiteNits(double nits);

    bool IsHdr() const { return isHdr_; }
    float SdrScale() const { return sdrScale_; }
    uint32_t WidthPx() const { return width_; }
    uint32_t HeightPx() const { return height_; }
    HANDLE FrameWaitableObject() const { return waitableObject_; }
    bool IsReady() const { return initialized_; }

    using DrawUiFn = std::function<void(ID2D1DeviceContext2* ctx, IDWriteFactory* dw, bool isHdr, float sdrScale)>;

    // Renders optional HLSL pan stage pass (when drawPanStage=true) followed by D2D/DWrite UI pass.
    // Optionally saves the rendered backbuffer cleanly to a tone-mapped sRGB PNG file!
    bool RenderFrame(bool drawPanStage, const PanStageParams& pan, const DrawUiFn& drawUi,
                     bool allowTearing, const std::wstring* capturePngPath = nullptr);

    FrameStatsInfo QueryFrameStats();

private:
    bool CreateSwapChainAndTargets(bool preferHdr);
    void ReleaseBackBuffers();
    bool CreatePanPipeline();
    void WaitForGpu();
    bool SaveBackBufferToPng(ID3D12Resource* backBuffer, const std::wstring& path);

    static constexpr UINT kBufferCount = 3;

    HWND hwnd_ = nullptr;
    uint32_t width_ = 1280;
    uint32_t height_ = 720;
    float dpiScale_ = 1.0f;
    bool isHdr_ = false;
    float sdrScale_ = 1.0f;
    bool tearingSupported_ = false;
    bool initialized_ = false;

    Microsoft::WRL::ComPtr<IDXGIFactory6> factory_;
    Microsoft::WRL::ComPtr<ID3D12Device> dev12_;
    Microsoft::WRL::ComPtr<ID3D12CommandQueue> queue_;
    Microsoft::WRL::ComPtr<IDXGISwapChain4> swapChain_;
    HANDLE waitableObject_ = nullptr;

    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> rtvHeap_;
    UINT rtvDescSize_ = 0;
    Microsoft::WRL::ComPtr<ID3D12Resource> backBuffers_[kBufferCount];
    Microsoft::WRL::ComPtr<ID3D12CommandAllocator> cmdAllocs_[kBufferCount];
    Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> cmdList_;
    UINT64 fenceValues_[kBufferCount]{};
    Microsoft::WRL::ComPtr<ID3D12Fence> fence_;
    HANDLE fenceEvent_ = nullptr;
    UINT64 nextFenceValue_ = 1;

    // HLSL Pan Stage PSO
    Microsoft::WRL::ComPtr<ID3D12RootSignature> panRootSig_;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> panPsoHdr_;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> panPsoSdr_;

    // D3D11On12 + D2D 1.3 + DirectWrite
    Microsoft::WRL::ComPtr<ID3D11Device> dev11_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> ctx11_;
    Microsoft::WRL::ComPtr<ID3D11On12Device> on12_;
    Microsoft::WRL::ComPtr<ID2D1Factory3> d2dFactory_;
    Microsoft::WRL::ComPtr<ID2D1Device2> d2dDevice_;
    Microsoft::WRL::ComPtr<ID2D1DeviceContext2> d2dCtx_;
    Microsoft::WRL::ComPtr<IDWriteFactory> dwrite_;

    Microsoft::WRL::ComPtr<ID3D11Resource> wrappedBB_[kBufferCount];
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> d2dTargets_[kBufferCount];

    LARGE_INTEGER qpcFreq_{};
};

} // namespace ps
