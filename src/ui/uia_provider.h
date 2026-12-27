#pragma once
#include "ui/controls.h"
#include <windows.h>
#include <objbase.h>
#include <ole2.h>
#include <uiautomation.h>
#include <functional>
#include <atomic>
#include <vector>

namespace ps {

class UiaRootProvider : public IRawElementProviderSimple,
                        public IRawElementProviderFragment,
                        public IRawElementProviderFragmentRoot {
public:
    using SnapshotFn = std::function<std::vector<ControlItem>()>;
    using InvokeFn = std::function<void(ControlId)>;

    UiaRootProvider(HWND hwnd, SnapshotFn snapFn, InvokeFn invokeFn);
    ~UiaRootProvider() = default;

    // IUnknown
    IFACEMETHODIMP QueryInterface(REFIID riid, void** ppv) override;
    IFACEMETHODIMP_(ULONG) AddRef() override;
    IFACEMETHODIMP_(ULONG) Release() override;

    // IRawElementProviderSimple
    IFACEMETHODIMP get_ProviderOptions(ProviderOptions* pRetVal) override;
    IFACEMETHODIMP GetPatternProvider(PATTERNID patternId, IUnknown** pRetVal) override;
    IFACEMETHODIMP GetPropertyValue(PROPERTYID propertyId, VARIANT* pRetVal) override;
    IFACEMETHODIMP get_HostRawElementProvider(IRawElementProviderSimple** pRetVal) override;

    // IRawElementProviderFragment
    IFACEMETHODIMP Navigate(NavigateDirection direction, IRawElementProviderFragment** pRetVal) override;
    IFACEMETHODIMP GetRuntimeId(SAFEARRAY** pRetVal) override;
    IFACEMETHODIMP get_BoundingRectangle(UiaRect* pRetVal) override;
    IFACEMETHODIMP GetEmbeddedFragmentRoots(SAFEARRAY** pRetVal) override;
    IFACEMETHODIMP SetFocus() override;
    IFACEMETHODIMP get_FragmentRoot(IRawElementProviderFragmentRoot** pRetVal) override;

    // IRawElementProviderFragmentRoot
    IFACEMETHODIMP ElementProviderFromPoint(double x, double y, IRawElementProviderFragment** pRetVal) override;
    IFACEMETHODIMP GetFocus(IRawElementProviderFragment** pRetVal) override;

    HWND Hwnd() const { return hwnd_; }
    void TriggerInvoke(ControlId id) { if (invokeFn_) invokeFn_(id); }
    std::vector<ControlItem> GetItems() const { return snapFn_ ? snapFn_() : std::vector<ControlItem>{}; }

private:
    std::atomic<ULONG> refCount_{ 1 };
    HWND hwnd_ = nullptr;
    SnapshotFn snapFn_;
    InvokeFn invokeFn_;
};

} // namespace ps
