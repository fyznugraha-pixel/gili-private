#pragma once

#include <Windows.h>
#include <d2d1_3.h>
#include <dwrite.h>
#include <oleidl.h>

#include <atomic>
#include <functional>
#include <string>
#include <vector>

namespace gili {

struct NotchDropTargetCallbacks {
    std::function<bool()> can_accept;
    std::function<void()> on_drag_enter;
    std::function<void()> on_drag_leave;
    std::function<void(std::vector<std::string>)> on_drop;
};

// Native Win32 OLE IDropTarget for NotchWindow (enables DragEnter/DragOver/DragLeave expand + CF_HDROP drop).
class NotchOleDropTarget final : public IDropTarget {
public:
    explicit NotchOleDropTarget(NotchDropTargetCallbacks callbacks);
    ~NotchOleDropTarget() = default;

    void detach();

    // IUnknown
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override;
    ULONG STDMETHODCALLTYPE AddRef() override;
    ULONG STDMETHODCALLTYPE Release() override;

    // IDropTarget
    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* data_obj, DWORD key_state, POINTL pt, DWORD* effect) override;
    HRESULT STDMETHODCALLTYPE DragOver(DWORD key_state, POINTL pt, DWORD* effect) override;
    HRESULT STDMETHODCALLTYPE DragLeave() override;
    HRESULT STDMETHODCALLTYPE Drop(IDataObject* data_obj, DWORD key_state, POINTL pt, DWORD* effect) override;

private:
    static bool has_hdrop_format(IDataObject* data_obj);
    static std::vector<std::string> extract_hdrop_paths(IDataObject* data_obj);
    static DWORD pick_allowed_effect(DWORD allowed);

    std::atomic<ULONG> ref_count_{ 1 };
    NotchDropTargetCallbacks callbacks_;
    bool accepting_ = false;
    bool detached_ = false;
};

// Starts a native Win32 OLE DoDragDrop operation for one or more UTF-8 file paths (CF_HDROP).
// Returns the resulting DROPEFFECT (DROPEFFECT_NONE if cancelled or failed).
DWORD start_native_file_drag_out(const std::vector<std::string>& utf8_paths);

// Draws the 1:1 main cyan dashed drag-over drop zone overlay on top of the expanded Notch body.
void draw_notch_drag_over_overlay(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    ID2D1PathGeometry* clip_geo,
    const D2D1_RECT_F& body_rect,
    bool is_light,
    float alpha,
    float bounce_phase_sec
);

} // namespace gili
