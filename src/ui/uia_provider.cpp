#include "ui/uia_provider.h"
#include <algorithm>

namespace ps {

namespace {

class UiaChildProvider : public IRawElementProviderSimple,
                         public IRawElementProviderFragment,
                         public IInvokeProvider {
public:
    UiaChildProvider(UiaRootProvider* root, ControlItem item, int index)
        : root_(root), item_(std::move(item)), index_(index) {
        if (root_) root_->AddRef();
    }
    ~UiaChildProvider() {
        if (root_) root_->Release();
    }

    IFACEMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IRawElementProviderSimple)) {
            *ppv = static_cast<IRawElementProviderSimple*>(this);
        } else if (riid == __uuidof(IRawElementProviderFragment)) {
            *ppv = static_cast<IRawElementProviderFragment*>(this);
        } else if (riid == __uuidof(IInvokeProvider)) {
            *ppv = static_cast<IInvokeProvider*>(this);
        } else {
            return E_NOINTERFACE;
        }
        AddRef();
        return S_OK;
    }
    IFACEMETHODIMP_(ULONG) AddRef() override { return refCount_.fetch_add(1) + 1; }
    IFACEMETHODIMP_(ULONG) Release() override {
        ULONG r = refCount_.fetch_sub(1) - 1;
        if (r == 0) delete this;
        return r;
    }

    IFACEMETHODIMP get_ProviderOptions(ProviderOptions* p) override {
        if (!p) return E_POINTER;
        *p = ProviderOptions_ServerSideProvider;
        return S_OK;
    }
    IFACEMETHODIMP GetPatternProvider(PATTERNID pid, IUnknown** p) override {
        if (!p) return E_POINTER;
        *p = nullptr;
        if (pid == UIA_InvokePatternId) {
            *p = static_cast<IInvokeProvider*>(this);
            AddRef();
        }
        return S_OK;
    }
    IFACEMETHODIMP GetPropertyValue(PROPERTYID prop, VARIANT* p) override {
        if (!p) return E_POINTER;
        VariantInit(p);
        if (prop == UIA_NamePropertyId) {
            p->vt = VT_BSTR;
            p->bstrVal = SysAllocString(item_.name.c_str());
        } else if (prop == UIA_AutomationIdPropertyId) {
            p->vt = VT_BSTR;
            p->bstrVal = SysAllocString(item_.automationId.c_str());
        } else if (prop == UIA_ControlTypePropertyId) {
            p->vt = VT_I4;
            p->lVal = item_.isTab ? UIA_TabItemControlTypeId : UIA_ButtonControlTypeId;
        } else if (prop == UIA_IsControlElementPropertyId || prop == UIA_IsContentElementPropertyId || prop == UIA_IsEnabledPropertyId) {
            p->vt = VT_BOOL;
            p->boolVal = VARIANT_TRUE;
        }
        return S_OK;
    }
    IFACEMETHODIMP get_HostRawElementProvider(IRawElementProviderSimple** p) override {
        if (!p) return E_POINTER;
        *p = nullptr;
        return S_OK;
    }

    IFACEMETHODIMP Navigate(NavigateDirection dir, IRawElementProviderFragment** p) override {
        if (!p) return E_POINTER;
        *p = nullptr;
        if (!root_) return S_OK;
        if (dir == NavigateDirection_Parent) {
            *p = static_cast<IRawElementProviderFragment*>(root_);
            root_->AddRef();
            return S_OK;
        }
        auto items = root_->GetItems();
        if (dir == NavigateDirection_NextSibling && index_ + 1 < static_cast<int>(items.size())) {
            *p = new UiaChildProvider(root_, items[index_ + 1], index_ + 1);
        } else if (dir == NavigateDirection_PreviousSibling && index_ > 0 && index_ - 1 < static_cast<int>(items.size())) {
            *p = new UiaChildProvider(root_, items[index_ - 1], index_ - 1);
        }
        return S_OK;
    }
    IFACEMETHODIMP GetRuntimeId(SAFEARRAY** p) override {
        if (!p) return E_POINTER;
        SAFEARRAY* sa = SafeArrayCreateVector(VT_I4, 0, 2);
        if (!sa) return E_OUTOFMEMORY;
        int ids[2] = { UiaAppendRuntimeId, static_cast<int>(item_.id) + 100 };
        LONG idx0 = 0, idx1 = 1;
        HRESULT hr = SafeArrayPutElement(sa, &idx0, &ids[0]);
        if (SUCCEEDED(hr)) hr = SafeArrayPutElement(sa, &idx1, &ids[1]);
        if (FAILED(hr)) {
            SafeArrayDestroy(sa);
            *p = nullptr;
            return hr;
        }
        *p = sa;
        return S_OK;
    }
    IFACEMETHODIMP get_BoundingRectangle(UiaRect* p) override {
        if (!p) return E_POINTER;
        double scale = static_cast<double>(GetDpiForWindow(root_->Hwnd())) / 96.0;
        if (scale <= 0.1) scale = 1.0;
        POINT pt{ static_cast<LONG>(static_cast<double>(item_.rect.x) * scale),
                  static_cast<LONG>(static_cast<double>(item_.rect.y) * scale) };
        ClientToScreen(root_->Hwnd(), &pt);
        p->left = static_cast<double>(pt.x);
        p->top = static_cast<double>(pt.y);
        p->width = static_cast<double>(item_.rect.w) * scale;
        p->height = static_cast<double>(item_.rect.h) * scale;
        return S_OK;
    }
    IFACEMETHODIMP GetEmbeddedFragmentRoots(SAFEARRAY** p) override {
        if (!p) return E_POINTER;
        *p = nullptr;
        return S_OK;
    }
    IFACEMETHODIMP SetFocus() override { return S_OK; }
    IFACEMETHODIMP get_FragmentRoot(IRawElementProviderFragmentRoot** p) override {
        if (!p) return E_POINTER;
        *p = static_cast<IRawElementProviderFragmentRoot*>(root_);
        if (root_) root_->AddRef();
        return S_OK;
    }
    IFACEMETHODIMP Invoke() override {
        if (root_) root_->TriggerInvoke(item_.id);
        return S_OK;
    }

private:
    std::atomic<ULONG> refCount_{ 1 };
    UiaRootProvider* root_ = nullptr;
    ControlItem item_;
    int index_ = 0;
};

} // namespace

UiaRootProvider::UiaRootProvider(HWND hwnd, SnapshotFn snapFn, InvokeFn invokeFn)
    : hwnd_(hwnd), snapFn_(std::move(snapFn)), invokeFn_(std::move(invokeFn)) {}

IFACEMETHODIMP UiaRootProvider::QueryInterface(REFIID riid, void** ppv) {
    if (!ppv) return E_POINTER;
    *ppv = nullptr;
    if (riid == __uuidof(IUnknown) || riid == __uuidof(IRawElementProviderSimple)) {
        *ppv = static_cast<IRawElementProviderSimple*>(this);
    } else if (riid == __uuidof(IRawElementProviderFragment)) {
        *ppv = static_cast<IRawElementProviderFragment*>(this);
    } else if (riid == __uuidof(IRawElementProviderFragmentRoot)) {
        *ppv = static_cast<IRawElementProviderFragmentRoot*>(this);
    } else {
        return E_NOINTERFACE;
    }
    AddRef();
    return S_OK;
}

IFACEMETHODIMP_(ULONG) UiaRootProvider::AddRef() { return refCount_.fetch_add(1) + 1; }
IFACEMETHODIMP_(ULONG) UiaRootProvider::Release() {
    ULONG r = refCount_.fetch_sub(1) - 1;
    if (r == 0) delete this;
    return r;
}

IFACEMETHODIMP UiaRootProvider::get_ProviderOptions(ProviderOptions* p) {
    if (!p) return E_POINTER;
    *p = ProviderOptions_ServerSideProvider;
    return S_OK;
}

IFACEMETHODIMP UiaRootProvider::GetPatternProvider(PATTERNID, IUnknown** p) {
    if (!p) return E_POINTER;
    *p = nullptr;
    return S_OK;
}

IFACEMETHODIMP UiaRootProvider::GetPropertyValue(PROPERTYID prop, VARIANT* p) {
    if (!p) return E_POINTER;
    VariantInit(p);
    if (prop == UIA_NamePropertyId) {
        p->vt = VT_BSTR;
        p->bstrVal = SysAllocString(L"PhaseScope — Input-to-Scanout Optical Phase Bench");
    } else if (prop == UIA_AutomationIdPropertyId) {
        p->vt = VT_BSTR;
        p->bstrVal = SysAllocString(L"phasescope_root");
    } else if (prop == UIA_ControlTypePropertyId) {
        p->vt = VT_I4;
        p->lVal = UIA_WindowControlTypeId;
    }
    return S_OK;
}

IFACEMETHODIMP UiaRootProvider::get_HostRawElementProvider(IRawElementProviderSimple** p) {
    return UiaHostProviderFromHwnd(hwnd_, p);
}

IFACEMETHODIMP UiaRootProvider::Navigate(NavigateDirection dir, IRawElementProviderFragment** p) {
    if (!p) return E_POINTER;
    *p = nullptr;
    auto items = GetItems();
    if (items.empty()) return S_OK;
    if (dir == NavigateDirection_FirstChild) {
        *p = new UiaChildProvider(this, items.front(), 0);
    } else if (dir == NavigateDirection_LastChild) {
        int idx = static_cast<int>(items.size()) - 1;
        *p = new UiaChildProvider(this, items[idx], idx);
    }
    return S_OK;
}

IFACEMETHODIMP UiaRootProvider::GetRuntimeId(SAFEARRAY** p) {
    if (!p) return E_POINTER;
    *p = nullptr;
    return S_OK;
}

IFACEMETHODIMP UiaRootProvider::get_BoundingRectangle(UiaRect* p) {
    if (!p) return E_POINTER;
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    POINT tl{ rc.left, rc.top };
    ClientToScreen(hwnd_, &tl);
    p->left = tl.x; p->top = tl.y;
    p->width = rc.right - rc.left;
    p->height = rc.bottom - rc.top;
    return S_OK;
}

IFACEMETHODIMP UiaRootProvider::GetEmbeddedFragmentRoots(SAFEARRAY** p) {
    if (!p) return E_POINTER;
    *p = nullptr;
    return S_OK;
}

IFACEMETHODIMP UiaRootProvider::SetFocus() { return S_OK; }

IFACEMETHODIMP UiaRootProvider::get_FragmentRoot(IRawElementProviderFragmentRoot** p) {
    if (!p) return E_POINTER;
    *p = static_cast<IRawElementProviderFragmentRoot*>(this);
    AddRef();
    return S_OK;
}

IFACEMETHODIMP UiaRootProvider::ElementProviderFromPoint(double x, double y, IRawElementProviderFragment** p) {
    if (!p) return E_POINTER;
    *p = nullptr;
    POINT pt{ static_cast<LONG>(x), static_cast<LONG>(y) };
    ScreenToClient(hwnd_, &pt);
    float scale = static_cast<float>(GetDpiForWindow(hwnd_)) / 96.0f;
    if (scale <= 0.1f) scale = 1.0f;
    float xd = pt.x / scale;
    float yd = pt.y / scale;
    auto items = GetItems();
    for (int i = static_cast<int>(items.size()) - 1; i >= 0; --i) {
        if (items[i].rect.w > 0 && items[i].rect.Contains(xd, yd)) {
            *p = new UiaChildProvider(this, items[i], i);
            return S_OK;
        }
    }
    return S_OK;
}

IFACEMETHODIMP UiaRootProvider::GetFocus(IRawElementProviderFragment** p) {
    if (!p) return E_POINTER;
    *p = nullptr;
    return S_OK;
}

} // namespace ps
