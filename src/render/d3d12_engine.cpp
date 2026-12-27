#include "render/d3d12_engine.h"
#include "pan_stage_vs.h"
#include "pan_stage_ps.h"
#include <wincodec.h>
#include <algorithm>
#include <cmath>
#include <vector>
#include <cstring>

using Microsoft::WRL::ComPtr;

namespace ps {

namespace {

struct PanCBData {
    float resolution[2];
    float rawOffset;
    float smoothOffset;
    float prevRawOffset;
    float prevSmoothOffset;
    float curtainX;
    float viewMode;
    float scene;
    float sdrScale;
    float isHdr;
    float timeSec;
    float rawRipple;
    float isLightTheme;
    float dpiScale;
    float pad;
};
static_assert(sizeof(PanCBData) == 64, "PanCBData must be 16 floats");

float HalfToFloat(uint16_t h) {
    uint32_t sign = (h >> 15) & 0x1;
    uint32_t exp  = (h >> 10) & 0x1F;
    uint32_t mant = h & 0x3FF;
    uint32_t f;
    if (exp == 0) {
        if (mant == 0) f = sign << 31;
        else {
            exp = 1;
            while ((mant & 0x400) == 0) { mant <<= 1; --exp; }
            mant &= 0x3FF;
            f = (sign << 31) | ((exp + 112) << 23) | (mant << 13);
        }
    } else if (exp == 31) {
        f = (sign << 31) | 0x7F800000 | (mant << 13);
    } else {
        f = (sign << 31) | ((exp + 112) << 23) | (mant << 13);
    }
    float out;
    std::memcpy(&out, &f, sizeof(out));
    return out;
}

uint8_t LinearToSrgb8(float v) {
    v = std::clamp(v, 0.0f, 1.0f);
    float s = (v <= 0.0031308f) ? (v * 12.92f) : (1.055f * std::pow(v, 1.0f / 2.4f) - 0.055f);
    return static_cast<uint8_t>(std::clamp(static_cast<int>(std::lround(s * 255.0f)), 0, 255));
}

} // namespace

D3D12Engine::~D3D12Engine() {
    Shutdown();
}

void D3D12Engine::SetDpi(float dpiScale) {
    dpiScale_ = std::max(0.5f, dpiScale);
    if (d2dCtx_) {
        float dpi = dpiScale_ * 96.0f;
        d2dCtx_->SetDpi(dpi, dpi);
    }
}

void D3D12Engine::SetSdrWhiteNits(double nits) {
    // OLED-safe SDR cap: never let UI white sear above ~160 nits in HDR!
    double safeNits = std::clamp(nits > 1.0 ? nits : 80.0, 80.0, 160.0);
    sdrScale_ = isHdr_ ? static_cast<float>(safeNits / 80.0) : 1.0f;
}

bool D3D12Engine::Initialize(HWND hwnd, uint32_t width, uint32_t height, bool preferHdr, double sdrWhiteNits) {
    if (initialized_) return true;
    hwnd_ = hwnd;
    width_ = std::max<uint32_t>(width, 64);
    height_ = std::max<uint32_t>(height, 64);
    QueryPerformanceFrequency(&qpcFreq_);

    HRESULT hr = CreateDXGIFactory2(0, IID_PPV_ARGS(&factory_));
    if (FAILED(hr)) return false;

    BOOL allowTear = FALSE;
    if (SUCCEEDED(factory_->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &allowTear, sizeof(allowTear)))) {
        tearingSupported_ = (allowTear == TRUE);
    }

    ComPtr<IDXGIAdapter1> adapter;
    factory_->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter));
    hr = D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&dev12_));
    if (FAILED(hr)) {
        hr = D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&dev12_));
        if (FAILED(hr)) return false;
    }

    D3D12_COMMAND_QUEUE_DESC qd{};
    qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    hr = dev12_->CreateCommandQueue(&qd, IID_PPV_ARGS(&queue_));
    if (FAILED(hr)) return false;

    D3D12_DESCRIPTOR_HEAP_DESC hd{};
    hd.NumDescriptors = kBufferCount;
    hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    hr = dev12_->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&rtvHeap_));
    if (FAILED(hr)) return false;
    rtvDescSize_ = dev12_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

    for (UINT i = 0; i < kBufferCount; ++i) {
        hr = dev12_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&cmdAllocs_[i]));
        if (FAILED(hr)) return false;
    }
    hr = dev12_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, cmdAllocs_[0].Get(), nullptr, IID_PPV_ARGS(&cmdList_));
    if (FAILED(hr)) return false;
    cmdList_->Close();

    hr = dev12_->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence_));
    if (FAILED(hr)) return false;
    fenceEvent_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);

    // D3D11On12 + D2D 1.3 + DirectWrite
    IUnknown* queues[] = { queue_.Get() };
    hr = D3D11On12CreateDevice(dev12_.Get(), D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0,
                               queues, 1, 0, &dev11_, &ctx11_, nullptr);
    if (FAILED(hr)) return false;
    dev11_.As(&on12_);

    hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, IID_PPV_ARGS(&d2dFactory_));
    if (FAILED(hr)) return false;
    ComPtr<IDXGIDevice> dxgiDev11;
    dev11_.As(&dxgiDev11);
    hr = d2dFactory_->CreateDevice(dxgiDev11.Get(), &d2dDevice_);
    if (FAILED(hr)) return false;
    hr = d2dDevice_->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &d2dCtx_);
    if (FAILED(hr)) return false;
    d2dCtx_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    SetDpi(dpiScale_);

    hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(dwrite_.GetAddressOf()));
    if (FAILED(hr)) return false;

    if (!CreatePanPipeline()) return false;
    if (!CreateSwapChainAndTargets(preferHdr)) return false;
    SetSdrWhiteNits(sdrWhiteNits);

    initialized_ = true;
    return true;
}

bool D3D12Engine::CreatePanPipeline() {
    D3D12_ROOT_PARAMETER param{};
    param.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    param.Constants.ShaderRegister = 0;
    param.Constants.RegisterSpace = 0;
    param.Constants.Num32BitValues = sizeof(PanCBData) / 4;
    param.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    D3D12_ROOT_SIGNATURE_DESC rsd{};
    rsd.NumParameters = 1;
    rsd.pParameters = &param;
    rsd.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

    ComPtr<ID3DBlob> sigBlob, errBlob;
    HRESULT hr = D3D12SerializeRootSignature(&rsd, D3D_ROOT_SIGNATURE_VERSION_1, &sigBlob, &errBlob);
    if (FAILED(hr)) return false;
    hr = dev12_->CreateRootSignature(0, sigBlob->GetBufferPointer(), sigBlob->GetBufferSize(), IID_PPV_ARGS(&panRootSig_));
    if (FAILED(hr)) return false;

    auto makePso = [&](DXGI_FORMAT fmt, ComPtr<ID3D12PipelineState>& outPso) -> bool {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC pd{};
        pd.pRootSignature = panRootSig_.Get();
        pd.VS = { g_panStageVS, sizeof(g_panStageVS) };
        pd.PS = { g_panStagePS, sizeof(g_panStagePS) };
        pd.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        pd.SampleMask = UINT_MAX;
        pd.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
        pd.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        pd.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        pd.NumRenderTargets = 1;
        pd.RTVFormats[0] = fmt;
        pd.SampleDesc.Count = 1;
        return SUCCEEDED(dev12_->CreateGraphicsPipelineState(&pd, IID_PPV_ARGS(&outPso)));
    };

    return makePso(DXGI_FORMAT_R16G16B16A16_FLOAT, panPsoHdr_) &&
           makePso(DXGI_FORMAT_R8G8B8A8_UNORM, panPsoSdr_);
}

bool D3D12Engine::CreateSwapChainAndTargets(bool preferHdr) {
    ReleaseBackBuffers();
    if (swapChain_) {
        if (waitableObject_) { CloseHandle(waitableObject_); waitableObject_ = nullptr; }
        swapChain_.Reset();
    }

    auto tryCreate = [&](bool hdr) -> bool {
        DXGI_SWAP_CHAIN_DESC1 scd{};
        scd.Width = width_;
        scd.Height = height_;
        scd.Format = hdr ? DXGI_FORMAT_R16G16B16A16_FLOAT : DXGI_FORMAT_R8G8B8A8_UNORM;
        scd.SampleDesc.Count = 1;
        scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        scd.BufferCount = kBufferCount;
        scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        scd.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT |
                    (tearingSupported_ ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0);

        ComPtr<IDXGISwapChain1> sc1;
        HRESULT hr = factory_->CreateSwapChainForHwnd(queue_.Get(), hwnd_, &scd, nullptr, nullptr, &sc1);
        if (FAILED(hr)) return false;
        factory_->MakeWindowAssociation(hwnd_, DXGI_MWA_NO_ALT_ENTER);
        if (FAILED(sc1.As(&swapChain_))) return false;
        swapChain_->SetMaximumFrameLatency(2);
        waitableObject_ = swapChain_->GetFrameLatencyWaitableObject();

        if (hdr) {
            UINT support = 0;
            if (FAILED(swapChain_->CheckColorSpaceSupport(DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709, &support)) ||
                (support & DXGI_SWAP_CHAIN_COLOR_SPACE_SUPPORT_FLAG_PRESENT) == 0 ||
                FAILED(swapChain_->SetColorSpace1(DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709))) {
                if (waitableObject_) { CloseHandle(waitableObject_); waitableObject_ = nullptr; }
                swapChain_.Reset();
                return false;
            }
        }
        isHdr_ = hdr;
        return true;
    };

    if (!(preferHdr && tryCreate(true))) {
        if (!tryCreate(false)) return false;
    }

    D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = rtvHeap_->GetCPUDescriptorHandleForHeapStart();
    for (UINT i = 0; i < kBufferCount; ++i) {
        if (FAILED(swapChain_->GetBuffer(i, IID_PPV_ARGS(&backBuffers_[i])))) return false;
        dev12_->CreateRenderTargetView(backBuffers_[i].Get(), nullptr, rtvHandle);
        rtvHandle.ptr += rtvDescSize_;

        D3D11_RESOURCE_FLAGS rf{};
        rf.BindFlags = D3D11_BIND_RENDER_TARGET;
        HRESULT hr = on12_->CreateWrappedResource(
            backBuffers_[i].Get(), &rf,
            D3D12_RESOURCE_STATE_RENDER_TARGET,
            D3D12_RESOURCE_STATE_PRESENT,
            IID_PPV_ARGS(&wrappedBB_[i]));
        if (FAILED(hr)) return false;

        ComPtr<IDXGISurface> surf;
        if (FAILED(wrappedBB_[i].As(&surf))) return false;

        DXGI_FORMAT fmt = isHdr_ ? DXGI_FORMAT_R16G16B16A16_FLOAT : DXGI_FORMAT_R8G8B8A8_UNORM;
        D2D1_BITMAP_PROPERTIES1 bp = D2D1::BitmapProperties1(
            D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
            D2D1::PixelFormat(fmt, D2D1_ALPHA_MODE_PREMULTIPLIED),
            dpiScale_ * 96.0f, dpiScale_ * 96.0f);
        if (FAILED(d2dCtx_->CreateBitmapFromDxgiSurface(surf.Get(), &bp, &d2dTargets_[i]))) return false;
    }
    return true;
}

void D3D12Engine::ReleaseBackBuffers() {
    if (d2dCtx_) d2dCtx_->SetTarget(nullptr);
    for (UINT i = 0; i < kBufferCount; ++i) {
        d2dTargets_[i].Reset();
        wrappedBB_[i].Reset();
        backBuffers_[i].Reset();
    }
    if (ctx11_) ctx11_->Flush();
}

bool D3D12Engine::Resize(uint32_t width, uint32_t height, bool preferHdr, double sdrWhiteNits) {
    if (!initialized_) return false;
    width = std::max<uint32_t>(width, 64);
    height = std::max<uint32_t>(height, 64);
    bool hdrChanged = (preferHdr != isHdr_);
    if (!hdrChanged && width == width_ && height == height_) {
        SetSdrWhiteNits(sdrWhiteNits);
        return true;
    }

    WaitForGpu();
    width_ = width;
    height_ = height;

    if (hdrChanged) {
        bool ok = CreateSwapChainAndTargets(preferHdr);
        SetSdrWhiteNits(sdrWhiteNits);
        return ok;
    }

    ReleaseBackBuffers();
    UINT flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT |
                 (tearingSupported_ ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0);
    DXGI_FORMAT fmt = isHdr_ ? DXGI_FORMAT_R16G16B16A16_FLOAT : DXGI_FORMAT_R8G8B8A8_UNORM;
    HRESULT hr = swapChain_->ResizeBuffers(kBufferCount, width_, height_, fmt, flags);
    if (FAILED(hr)) return CreateSwapChainAndTargets(preferHdr);

    D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = rtvHeap_->GetCPUDescriptorHandleForHeapStart();
    for (UINT i = 0; i < kBufferCount; ++i) {
        if (FAILED(swapChain_->GetBuffer(i, IID_PPV_ARGS(&backBuffers_[i])))) return false;
        dev12_->CreateRenderTargetView(backBuffers_[i].Get(), nullptr, rtvHandle);
        rtvHandle.ptr += rtvDescSize_;

        D3D11_RESOURCE_FLAGS rf{};
        rf.BindFlags = D3D11_BIND_RENDER_TARGET;
        if (FAILED(on12_->CreateWrappedResource(backBuffers_[i].Get(), &rf,
                                                D3D12_RESOURCE_STATE_RENDER_TARGET,
                                                D3D12_RESOURCE_STATE_PRESENT,
                                                IID_PPV_ARGS(&wrappedBB_[i])))) return false;
        ComPtr<IDXGISurface> surf;
        if (FAILED(wrappedBB_[i].As(&surf))) return false;
        D2D1_BITMAP_PROPERTIES1 bp = D2D1::BitmapProperties1(
            D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
            D2D1::PixelFormat(fmt, D2D1_ALPHA_MODE_PREMULTIPLIED),
            dpiScale_ * 96.0f, dpiScale_ * 96.0f);
        if (FAILED(d2dCtx_->CreateBitmapFromDxgiSurface(surf.Get(), &bp, &d2dTargets_[i]))) return false;
    }
    SetSdrWhiteNits(sdrWhiteNits);
    return true;
}

void D3D12Engine::WaitForGpu() {
    if (!queue_ || !fence_ || !fenceEvent_) return;
    UINT64 fv = nextFenceValue_++;
    queue_->Signal(fence_.Get(), fv);
    if (fence_->GetCompletedValue() < fv) {
        fence_->SetEventOnCompletion(fv, fenceEvent_);
        WaitForSingleObject(fenceEvent_, 5000);
    }
}

void D3D12Engine::Shutdown() {
    if (!initialized_) return;
    WaitForGpu();
    ReleaseBackBuffers();
    if (waitableObject_) { CloseHandle(waitableObject_); waitableObject_ = nullptr; }
    if (fenceEvent_) { CloseHandle(fenceEvent_); fenceEvent_ = nullptr; }
    swapChain_.Reset();
    d2dCtx_.Reset();
    d2dDevice_.Reset();
    d2dFactory_.Reset();
    dwrite_.Reset();
    on12_.Reset();
    ctx11_.Reset();
    dev11_.Reset();
    panPsoHdr_.Reset();
    panPsoSdr_.Reset();
    panRootSig_.Reset();
    cmdList_.Reset();
    for (auto& a : cmdAllocs_) a.Reset();
    rtvHeap_.Reset();
    fence_.Reset();
    queue_.Reset();
    dev12_.Reset();
    factory_.Reset();
    initialized_ = false;
}

bool D3D12Engine::RenderFrame(bool drawPanStage, const PanStageParams& pan, const DrawUiFn& drawUi,
                              bool allowTearing, const std::wstring* capturePngPath) {
    if (!initialized_ || !swapChain_) return false;
    UINT idx = swapChain_->GetCurrentBackBufferIndex();

    if (fence_->GetCompletedValue() < fenceValues_[idx]) {
        fence_->SetEventOnCompletion(fenceValues_[idx], fenceEvent_);
        WaitForSingleObject(fenceEvent_, 1000);
    }

    cmdAllocs_[idx]->Reset();
    cmdList_->Reset(cmdAllocs_[idx].Get(), nullptr);

    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = backBuffers_[idx].Get();
    b.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
    b.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    cmdList_->ResourceBarrier(1, &b);

    D3D12_CPU_DESCRIPTOR_HANDLE rtv = rtvHeap_->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += static_cast<SIZE_T>(idx) * rtvDescSize_;

    const float clearCol[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    cmdList_->ClearRenderTargetView(rtv, clearCol, 0, nullptr);

    if (drawPanStage && pan.stageRectDip.w > 4.0f && pan.stageRectDip.h > 4.0f) {
        D3D12_VIEWPORT vp{};
        vp.TopLeftX = pan.stageRectDip.x * dpiScale_;
        vp.TopLeftY = pan.stageRectDip.y * dpiScale_;
        vp.Width = pan.stageRectDip.w * dpiScale_;
        vp.Height = pan.stageRectDip.h * dpiScale_;
        vp.MinDepth = 0.0f;
        vp.MaxDepth = 1.0f;

        D3D12_RECT sc{};
        sc.left = std::max<LONG>(0, static_cast<LONG>(std::floor(vp.TopLeftX)));
        sc.top = std::max<LONG>(0, static_cast<LONG>(std::floor(vp.TopLeftY)));
        sc.right = std::min(static_cast<LONG>(width_), static_cast<LONG>(std::ceil(vp.TopLeftX + vp.Width)));
        sc.bottom = std::min(static_cast<LONG>(height_), static_cast<LONG>(std::ceil(vp.TopLeftY + vp.Height)));

        if (sc.right > sc.left && sc.bottom > sc.top) {
            cmdList_->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
            cmdList_->RSSetViewports(1, &vp);
            cmdList_->RSSetScissorRects(1, &sc);
            cmdList_->SetGraphicsRootSignature(panRootSig_.Get());
            cmdList_->SetPipelineState(isHdr_ ? panPsoHdr_.Get() : panPsoSdr_.Get());

            PanCBData cb{};
            cb.resolution[0] = vp.Width;
            cb.resolution[1] = vp.Height;
            cb.rawOffset = pan.rawOffset;
            cb.smoothOffset = pan.smoothOffset;
            cb.prevRawOffset = pan.prevRawOffset;
            cb.prevSmoothOffset = pan.prevSmoothOffset;
            cb.curtainX = pan.curtainX;
            cb.viewMode = static_cast<float>(pan.viewMode);
            cb.scene = static_cast<float>(pan.scene);
            cb.sdrScale = sdrScale_;
            cb.isHdr = isHdr_ ? 1.0f : 0.0f;
            cb.timeSec = pan.timeSec;
            cb.rawRipple = pan.rawRippleNorm;
            cb.isLightTheme = pan.lightTheme ? 1.0f : 0.0f;
            cb.dpiScale = dpiScale_;
            cmdList_->SetGraphicsRoot32BitConstants(0, sizeof(cb) / 4, &cb, 0);
            cmdList_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            cmdList_->DrawInstanced(3, 1, 0, 0);
        }
    }

    cmdList_->Close();
    ID3D12CommandList* lists[] = { cmdList_.Get() };
    queue_->ExecuteCommandLists(1, lists);

    // D3D11On12 + Direct2D UI pass (auto transitions back buffer RENDER_TARGET -> PRESENT on release)
    ID3D11Resource* resArr[] = { wrappedBB_[idx].Get() };
    on12_->AcquireWrappedResources(resArr, 1);

    d2dCtx_->SetTarget(d2dTargets_[idx].Get());
    d2dCtx_->BeginDraw();
    if (drawUi) drawUi(d2dCtx_.Get(), dwrite_.Get(), isHdr_, sdrScale_);
    d2dCtx_->EndDraw();
    d2dCtx_->SetTarget(nullptr);

    on12_->ReleaseWrappedResources(resArr, 1);
    ctx11_->Flush();

    if (capturePngPath && !capturePngPath->empty()) {
        WaitForGpu();
        SaveBackBufferToPng(backBuffers_[idx].Get(), *capturePngPath);
    }

    UINT syncInterval = allowTearing ? 0 : 1;
    UINT presentFlags = (allowTearing && tearingSupported_) ? DXGI_PRESENT_ALLOW_TEARING : 0;
    HRESULT hr = swapChain_->Present(syncInterval, presentFlags);

    UINT64 fv = nextFenceValue_++;
    queue_->Signal(fence_.Get(), fv);
    fenceValues_[idx] = fv;

    return SUCCEEDED(hr);
}

bool D3D12Engine::SaveBackBufferToPng(ID3D12Resource* backBuffer, const std::wstring& path) {
    if (!backBuffer) return false;
    D3D12_RESOURCE_DESC desc = backBuffer->GetDesc();
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp{};
    UINT numRows = 0;
    UINT64 rowBytes = 0, totalBytes = 0;
    dev12_->GetCopyableFootprints(&desc, 0, 1, 0, &fp, &numRows, &rowBytes, &totalBytes);

    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_READBACK;
    D3D12_RESOURCE_DESC bd{};
    bd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    bd.Width = totalBytes;
    bd.Height = 1;
    bd.DepthOrArraySize = 1;
    bd.MipLevels = 1;
    bd.SampleDesc.Count = 1;
    bd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    ComPtr<ID3D12Resource> readback;
    if (FAILED(dev12_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &bd,
                                               D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&readback)))) {
        return false;
    }

    ComPtr<ID3D12CommandAllocator> ca;
    ComPtr<ID3D12GraphicsCommandList> cl;
    if (FAILED(dev12_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&ca)))) return false;
    if (FAILED(dev12_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, ca.Get(), nullptr, IID_PPV_ARGS(&cl)))) return false;

    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = backBuffer;
    b.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
    b.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    cl->ResourceBarrier(1, &b);

    D3D12_TEXTURE_COPY_LOCATION src{};
    src.pResource = backBuffer;
    src.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    src.SubresourceIndex = 0;

    D3D12_TEXTURE_COPY_LOCATION dst{};
    dst.pResource = readback.Get();
    dst.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    dst.PlacedFootprint = fp;
    cl->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);

    std::swap(b.Transition.StateBefore, b.Transition.StateAfter);
    cl->ResourceBarrier(1, &b);
    cl->Close();

    ID3D12CommandList* lists[] = { cl.Get() };
    queue_->ExecuteCommandLists(1, lists);
    WaitForGpu();

    void* mapped = nullptr;
    D3D12_RANGE rng{ 0, static_cast<SIZE_T>(totalBytes) };
    if (FAILED(readback->Map(0, &rng, &mapped)) || !mapped) return false;

    const UINT w = static_cast<UINT>(desc.Width);
    const UINT h = desc.Height;
    std::vector<uint8_t> bgra(static_cast<size_t>(w) * h * 4);
    const float invScale = isHdr_ ? (1.0f / std::max(sdrScale_, 0.5f)) : 1.0f;

    for (UINT y = 0; y < h; ++y) {
        const uint8_t* srcRow = reinterpret_cast<const uint8_t*>(mapped) + fp.Offset + static_cast<size_t>(y) * fp.Footprint.RowPitch;
        uint8_t* dstRow = bgra.data() + static_cast<size_t>(y) * w * 4;
        if (desc.Format == DXGI_FORMAT_R16G16B16A16_FLOAT) {
            const uint16_t* hf = reinterpret_cast<const uint16_t*>(srcRow);
            for (UINT x = 0; x < w; ++x) {
                float r = HalfToFloat(hf[x * 4 + 0]) * invScale;
                float g = HalfToFloat(hf[x * 4 + 1]) * invScale;
                float bl = HalfToFloat(hf[x * 4 + 2]) * invScale;
                dstRow[x * 4 + 0] = LinearToSrgb8(bl);
                dstRow[x * 4 + 1] = LinearToSrgb8(g);
                dstRow[x * 4 + 2] = LinearToSrgb8(r);
                dstRow[x * 4 + 3] = 255;
            }
        } else {
            for (UINT x = 0; x < w; ++x) {
                dstRow[x * 4 + 0] = srcRow[x * 4 + 2];
                dstRow[x * 4 + 1] = srcRow[x * 4 + 1];
                dstRow[x * 4 + 2] = srcRow[x * 4 + 0];
                dstRow[x * 4 + 3] = 255;
            }
        }
    }
    D3D12_RANGE wr{ 0, 0 };
    readback->Unmap(0, &wr);

    // Encode PNG via WIC
    HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ComPtr<IWICImagingFactory> wic;
    bool ok = false;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)))) {
        ComPtr<IWICStream> stream;
        ComPtr<IWICBitmapEncoder> enc;
        ComPtr<IWICBitmapFrameEncode> frame;
        if (SUCCEEDED(wic->CreateStream(&stream)) &&
            SUCCEEDED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) &&
            SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) &&
            SUCCEEDED(enc->Initialize(stream.Get(), WICBitmapEncoderNoCache)) &&
            SUCCEEDED(enc->CreateNewFrame(&frame, nullptr)) &&
            SUCCEEDED(frame->Initialize(nullptr)) &&
            SUCCEEDED(frame->SetSize(w, h))) {
            WICPixelFormatGUID pf = GUID_WICPixelFormat32bppBGRA;
            frame->SetPixelFormat(&pf);
            frame->WritePixels(h, w * 4, static_cast<UINT>(bgra.size()), bgra.data());
            frame->Commit();
            enc->Commit();
            ok = true;
        }
    }
    if (SUCCEEDED(co)) CoUninitialize();
    return ok;
}

FrameStatsInfo D3D12Engine::QueryFrameStats() {
    FrameStatsInfo info{};
    if (!swapChain_) return info;
    DXGI_FRAME_STATISTICS fs{};
    if (SUCCEEDED(swapChain_->GetFrameStatistics(&fs)) && fs.SyncRefreshCount > 0) {
        info.valid = true;
        info.refreshCount = fs.SyncRefreshCount;
        if (qpcFreq_.QuadPart > 0) {
            info.syncQpcMs = static_cast<double>(fs.SyncQPCTime.QuadPart) * 1000.0 / static_cast<double>(qpcFreq_.QuadPart);
        }
    }
    return info;
}

} // namespace ps
