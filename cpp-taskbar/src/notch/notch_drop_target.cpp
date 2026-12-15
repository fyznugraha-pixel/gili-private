#include "notch/notch_drop_target.h"
#include "core/i18n.h"

#include <shellapi.h>
#include <shlobj.h>
#include <winrt/base.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace gili {

namespace {

std::wstring utf8_to_wide_drop(const std::string& utf8) {
    if (utf8.empty()) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), out.data(), needed);
    return out;
}

std::string wide_to_utf8_drop(const wchar_t* wide) {
    if (!wide || !*wide) return {};
    int wlen = static_cast<int>(std::wcslen(wide));
    int needed = WideCharToMultiByte(CP_UTF8, 0, wide, wlen, nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    int written = WideCharToMultiByte(CP_UTF8, 0, wide, wlen, out.data(), needed, nullptr, nullptr);
    if (written <= 0) return {};
    out.resize(static_cast<size_t>(written));
    return out;
}

HGLOBAL build_hdrop_global(const std::vector<std::wstring>& paths) {
    if (paths.empty()) return nullptr;
    size_t total_chars = 1; // final double-NUL terminator
    for (const auto& p : paths) {
        total_chars += p.size() + 1;
    }
    const size_t bytes = sizeof(DROPFILES) + total_chars * sizeof(wchar_t);
    HGLOBAL hmem = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, bytes);
    if (!hmem) return nullptr;

    void* ptr = GlobalLock(hmem);
    if (!ptr) {
        GlobalFree(hmem);
        return nullptr;
    }
    auto* df = static_cast<DROPFILES*>(ptr);
    df->pFiles = sizeof(DROPFILES);
    df->fWide = TRUE;
    auto* dst = reinterpret_cast<wchar_t*>(static_cast<BYTE*>(ptr) + sizeof(DROPFILES));
    for (const auto& p : paths) {
        std::memcpy(dst, p.data(), p.size() * sizeof(wchar_t));
        dst += p.size();
        *dst++ = L'\0';
    }
    *dst = L'\0';
    GlobalUnlock(hmem);
    return hmem;
}

class FileDropSource final : public IDropSource {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IDropSource)) {
            *ppv = static_cast<IDropSource*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return ref_count_.fetch_add(1, std::memory_order_relaxed) + 1;
    }

    ULONG STDMETHODCALLTYPE Release() override {
        ULONG next = ref_count_.fetch_sub(1, std::memory_order_acq_rel) - 1;
        if (next == 0) delete this;
        return next;
    }

    HRESULT STDMETHODCALLTYPE QueryContinueDrag(BOOL escape_pressed, DWORD key_state) override {
        if (escape_pressed) return DRAGDROP_S_CANCEL;
        if ((key_state & MK_LBUTTON) == 0) return DRAGDROP_S_DROP;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GiveFeedback(DWORD) override {
        return DRAGDROP_S_USEDEFAULTCURSORS;
    }

private:
    std::atomic<ULONG> ref_count_{ 1 };
};

class FileListDataObject final : public IDataObject {
public:
    explicit FileListDataObject(std::vector<std::wstring> paths) : paths_(std::move(paths)) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IDataObject)) {
            *ppv = static_cast<IDataObject*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return ref_count_.fetch_add(1, std::memory_order_relaxed) + 1;
    }

    ULONG STDMETHODCALLTYPE Release() override {
        ULONG next = ref_count_.fetch_sub(1, std::memory_order_acq_rel) - 1;
        if (next == 0) delete this;
        return next;
    }

    HRESULT STDMETHODCALLTYPE GetData(FORMATETC* fe, STGMEDIUM* medium) override {
        if (!fe || !medium) return E_INVALIDARG;
        std::memset(medium, 0, sizeof(*medium));
        if (!matches_hdrop(fe)) return DV_E_FORMATETC;
        HGLOBAL hmem = build_hdrop_global(paths_);
        if (!hmem) return E_OUTOFMEMORY;
        medium->tymed = TYMED_HGLOBAL;
        medium->hGlobal = hmem;
        medium->pUnkForRelease = nullptr;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetDataHere(FORMATETC*, STGMEDIUM*) override { return E_NOTIMPL; }

    HRESULT STDMETHODCALLTYPE QueryGetData(FORMATETC* fe) override {
        if (!fe) return E_INVALIDARG;
        return matches_hdrop(fe) ? S_OK : DV_E_FORMATETC;
    }

    HRESULT STDMETHODCALLTYPE GetCanonicalFormatEtc(FORMATETC*, FORMATETC* fe_out) override {
        if (!fe_out) return E_INVALIDARG;
        fe_out->ptd = nullptr;
        return E_NOTIMPL;
    }

    HRESULT STDMETHODCALLTYPE SetData(FORMATETC*, STGMEDIUM*, BOOL) override { return E_NOTIMPL; }

    HRESULT STDMETHODCALLTYPE EnumFormatEtc(DWORD direction, IEnumFORMATETC** enum_out) override {
        if (!enum_out) return E_POINTER;
        *enum_out = nullptr;
        if (direction != DATADIR_GET) return E_NOTIMPL;
        FORMATETC fe{};
        fe.cfFormat = CF_HDROP;
        fe.ptd = nullptr;
        fe.dwAspect = DVASPECT_CONTENT;
        fe.lindex = -1;
        fe.tymed = TYMED_HGLOBAL;
        return SHCreateStdEnumFmtEtc(1, &fe, enum_out);
    }

    HRESULT STDMETHODCALLTYPE DAdvise(FORMATETC*, DWORD, IAdviseSink*, DWORD*) override { return OLE_E_ADVISENOTSUPPORTED; }
    HRESULT STDMETHODCALLTYPE DUnadvise(DWORD) override { return OLE_E_ADVISENOTSUPPORTED; }
    HRESULT STDMETHODCALLTYPE EnumDAdvise(IEnumSTATDATA**) override { return OLE_E_ADVISENOTSUPPORTED; }

private:
    static bool matches_hdrop(const FORMATETC* fe) {
        return fe->cfFormat == CF_HDROP &&
               (fe->dwAspect & DVASPECT_CONTENT) != 0 &&
               (fe->tymed & TYMED_HGLOBAL) != 0;
    }

    std::atomic<ULONG> ref_count_{ 1 };
    std::vector<std::wstring> paths_;
};

void draw_upload_cloud_icon(ID2D1DeviceContext* dc, float cx, float cy, float size, D2D1_COLOR_F color) {
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(dc->CreateSolidColorBrush(color, br.put())) || !br) return;

    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    if (!factory) return;

    D2D1_STROKE_STYLE_PROPERTIES props = D2D1::StrokeStyleProperties();
    props.startCap = D2D1_CAP_STYLE_ROUND;
    props.endCap = D2D1_CAP_STYLE_ROUND;
    props.lineJoin = D2D1_LINE_JOIN_ROUND;
    winrt::com_ptr<ID2D1StrokeStyle> stroke;
    factory->CreateStrokeStyle(props, nullptr, 0, stroke.put());

    const float s = size / 24.0f;
    const float ox = cx - size * 0.5f;
    const float oy = cy - size * 0.5f;
    auto pt = [&](float x, float y) { return D2D1::Point2F(ox + x * s, oy + y * s); };
    const float sw = std::max(1.8f, 2.0f * s);

    // Lucide UploadCloud: cloud contour (open at bottom-center for upload arrow)
    winrt::com_ptr<ID2D1PathGeometry> cloud;
    if (SUCCEEDED(factory->CreatePathGeometry(cloud.put())) && cloud) {
        winrt::com_ptr<ID2D1GeometrySink> sink;
        if (SUCCEEDED(cloud->Open(sink.put())) && sink) {
            sink->BeginFigure(pt(4.0f, 14.899f), D2D1_FIGURE_BEGIN_HOLLOW);
            sink->AddArc(D2D1::ArcSegment(
                pt(7.0f, 9.0f), D2D1::SizeF(4.4f * s, 4.4f * s), 0.0f,
                D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL
            ));
            sink->AddArc(D2D1::ArcSegment(
                pt(16.7f, 7.6f), D2D1::SizeF(5.6f * s, 5.6f * s), 0.0f,
                D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL
            ));
            sink->AddArc(D2D1::ArcSegment(
                pt(20.0f, 16.2f), D2D1::SizeF(4.6f * s, 4.6f * s), 0.0f,
                D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL
            ));
            sink->EndFigure(D2D1_FIGURE_END_OPEN);
            sink->Close();
            dc->DrawGeometry(cloud.get(), br.get(), sw, stroke.get());
        }
    }

    // Center upload arrow (shaft + chevron head)
    dc->DrawLine(pt(12.0f, 12.0f), pt(12.0f, 21.0f), br.get(), sw, stroke.get());
    dc->DrawLine(pt(8.5f, 15.5f), pt(12.0f, 12.0f), br.get(), sw, stroke.get());
    dc->DrawLine(pt(15.5f, 15.5f), pt(12.0f, 12.0f), br.get(), sw, stroke.get());
}

} // namespace

NotchOleDropTarget::NotchOleDropTarget(NotchDropTargetCallbacks callbacks)
    : callbacks_(std::move(callbacks)) {}

void NotchOleDropTarget::detach() {
    detached_ = true;
    accepting_ = false;
    callbacks_ = {};
}

HRESULT STDMETHODCALLTYPE NotchOleDropTarget::QueryInterface(REFIID riid, void** ppv) {
    if (!ppv) return E_POINTER;
    if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IDropTarget)) {
        *ppv = static_cast<IDropTarget*>(this);
        AddRef();
        return S_OK;
    }
    *ppv = nullptr;
    return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE NotchOleDropTarget::AddRef() {
    return ref_count_.fetch_add(1, std::memory_order_relaxed) + 1;
}

ULONG STDMETHODCALLTYPE NotchOleDropTarget::Release() {
    ULONG next = ref_count_.fetch_sub(1, std::memory_order_acq_rel) - 1;
    if (next == 0) delete this;
    return next;
}

bool NotchOleDropTarget::has_hdrop_format(IDataObject* data_obj) {
    if (!data_obj) return false;
    FORMATETC fe{};
    fe.cfFormat = CF_HDROP;
    fe.ptd = nullptr;
    fe.dwAspect = DVASPECT_CONTENT;
    fe.lindex = -1;
    fe.tymed = TYMED_HGLOBAL;
    return data_obj->QueryGetData(&fe) == S_OK;
}

std::vector<std::string> NotchOleDropTarget::extract_hdrop_paths(IDataObject* data_obj) {
    std::vector<std::string> paths;
    if (!data_obj) return paths;
    FORMATETC fe{};
    fe.cfFormat = CF_HDROP;
    fe.ptd = nullptr;
    fe.dwAspect = DVASPECT_CONTENT;
    fe.lindex = -1;
    fe.tymed = TYMED_HGLOBAL;

    STGMEDIUM stg{};
    if (FAILED(data_obj->GetData(&fe, &stg))) {
        return paths;
    }
    if (stg.tymed == TYMED_HGLOBAL && stg.hGlobal) {
        auto hdrop = reinterpret_cast<HDROP>(GlobalLock(stg.hGlobal));
        if (hdrop) {
            UINT count = DragQueryFileW(hdrop, 0xFFFFFFFF, nullptr, 0);
            paths.reserve(count);
            for (UINT i = 0; i < count; ++i) {
                UINT len = DragQueryFileW(hdrop, i, nullptr, 0);
                if (len == 0) continue;
                std::wstring buf(static_cast<size_t>(len) + 1, L'\0');
                if (DragQueryFileW(hdrop, i, buf.data(), len + 1) > 0) {
                    std::string u8 = wide_to_utf8_drop(buf.c_str());
                    if (!u8.empty()) paths.push_back(std::move(u8));
                }
            }
            GlobalUnlock(stg.hGlobal);
        }
    }
    ReleaseStgMedium(&stg);
    return paths;
}

DWORD NotchOleDropTarget::pick_allowed_effect(DWORD allowed) {
    if (allowed & DROPEFFECT_COPY) return DROPEFFECT_COPY;
    if (allowed & DROPEFFECT_MOVE) return DROPEFFECT_MOVE;
    if (allowed & DROPEFFECT_LINK) return DROPEFFECT_LINK;
    return DROPEFFECT_NONE;
}

HRESULT STDMETHODCALLTYPE NotchOleDropTarget::DragEnter(IDataObject* data_obj, DWORD, POINTL, DWORD* effect) {
    if (!effect) return E_INVALIDARG;
    if (detached_ || (callbacks_.can_accept && !callbacks_.can_accept()) || !has_hdrop_format(data_obj)) {
        accepting_ = false;
        *effect = DROPEFFECT_NONE;
        return S_OK;
    }
    accepting_ = true;
    *effect = pick_allowed_effect(*effect);
    if (callbacks_.on_drag_enter) {
        callbacks_.on_drag_enter();
    }
    return S_OK;
}

HRESULT STDMETHODCALLTYPE NotchOleDropTarget::DragOver(DWORD, POINTL, DWORD* effect) {
    if (!effect) return E_INVALIDARG;
    if (detached_ || !accepting_ || (callbacks_.can_accept && !callbacks_.can_accept())) {
        *effect = DROPEFFECT_NONE;
        return S_OK;
    }
    *effect = pick_allowed_effect(*effect);
    if (callbacks_.on_drag_enter) {
        callbacks_.on_drag_enter();
    }
    return S_OK;
}

HRESULT STDMETHODCALLTYPE NotchOleDropTarget::DragLeave() {
    bool was_accepting = accepting_;
    accepting_ = false;
    if (!detached_ && was_accepting && callbacks_.on_drag_leave) {
        callbacks_.on_drag_leave();
    }
    return S_OK;
}

HRESULT STDMETHODCALLTYPE NotchOleDropTarget::Drop(IDataObject* data_obj, DWORD, POINTL, DWORD* effect) {
    if (!effect) return E_INVALIDARG;
    accepting_ = false;
    if (detached_ || (callbacks_.can_accept && !callbacks_.can_accept())) {
        *effect = DROPEFFECT_NONE;
        if (!detached_ && callbacks_.on_drag_leave) callbacks_.on_drag_leave();
        return S_OK;
    }

    auto paths = extract_hdrop_paths(data_obj);
    if (paths.empty()) {
        *effect = DROPEFFECT_NONE;
        if (callbacks_.on_drag_leave) callbacks_.on_drag_leave();
        return S_OK;
    }

    *effect = pick_allowed_effect(*effect);
    if (callbacks_.on_drop) {
        callbacks_.on_drop(std::move(paths));
    }
    return S_OK;
}

DWORD start_native_file_drag_out(const std::vector<std::string>& utf8_paths) {
    std::vector<std::wstring> valid_paths;
    valid_paths.reserve(utf8_paths.size());
    for (const auto& p : utf8_paths) {
        if (p.empty()) continue;
        std::wstring wp = utf8_to_wide_drop(p);
        if (!wp.empty() && GetFileAttributesW(wp.c_str()) != INVALID_FILE_ATTRIBUTES) {
            valid_paths.push_back(std::move(wp));
        }
    }
    if (valid_paths.empty()) return DROPEFFECT_NONE;

    auto* data_obj = new FileListDataObject(std::move(valid_paths));
    auto* drop_src = new FileDropSource();
    DWORD result_effect = DROPEFFECT_NONE;
    // Never advertise DROPEFFECT_MOVE so Explorer copies stashed files safely instead of cutting originals.
    HRESULT hr = DoDragDrop(data_obj, drop_src, DROPEFFECT_COPY | DROPEFFECT_LINK, &result_effect);
    data_obj->Release();
    drop_src->Release();
    return (hr == DRAGDROP_S_DROP) ? result_effect : DROPEFFECT_NONE;
}

void draw_notch_drag_over_overlay(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    ID2D1PathGeometry* clip_geo,
    const D2D1_RECT_F& body_rect,
    bool is_light,
    float alpha,
    float bounce_phase_sec
) {
    if (!dc || !dwrite || alpha <= 0.01f) return;
    const float w = body_rect.right - body_rect.left;
    const float h = body_rect.bottom - body_rect.top;
    if (w < 60.0f || h < 60.0f) return;

    const bool pushed_layer = (clip_geo != nullptr);
    if (pushed_layer) {
        D2D1_LAYER_PARAMETERS1 lp = D2D1::LayerParameters1(
            D2D1::InfiniteRect(),
            clip_geo,
            D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
            D2D1::IdentityMatrix(),
            std::clamp(alpha, 0.0f, 1.0f),
            nullptr,
            D2D1_LAYER_OPTIONS1_NONE
        );
        dc->PushLayer(lp, nullptr);
    }

    const float eff_a = pushed_layer ? 1.0f : std::clamp(alpha, 0.0f, 1.0f);

    // 1:1 main App.tsx: bg-black/80 (adapted for light mode)
    winrt::com_ptr<ID2D1SolidColorBrush> backdrop_br;
    D2D1_COLOR_F backdrop_col = is_light
        ? D2D1::ColorF(0.965f, 0.980f, 0.992f, 0.90f * eff_a)
        : D2D1::ColorF(0.012f, 0.016f, 0.024f, 0.84f * eff_a);
    if (SUCCEEDED(dc->CreateSolidColorBrush(backdrop_col, backdrop_br.put())) && backdrop_br) {
        dc->FillRectangle(body_rect, backdrop_br.get());
    }

    // Inner dashed cyan drop box (compact inset proportional to drop-zone size)
    const bool compact_zone = (h < 210.0f);
    const float pad = compact_zone ? 11.0f : 14.0f;
    D2D1_RECT_F inner = D2D1::RectF(
        body_rect.left + pad,
        body_rect.top + pad,
        body_rect.right - pad,
        body_rect.bottom - pad
    );
    const float inner_r = std::min(compact_zone ? 18.0f : 22.0f, std::min(inner.right - inner.left, inner.bottom - inner.top) * 0.25f);

    winrt::com_ptr<ID2D1SolidColorBrush> fill_br;
    winrt::com_ptr<ID2D1SolidColorBrush> dash_br;
    D2D1_COLOR_F fill_col = is_light
        ? D2D1::ColorF(0.024f, 0.714f, 0.831f, 0.10f * eff_a)
        : D2D1::ColorF(0.031f, 0.200f, 0.267f, 0.32f * eff_a);
    D2D1_COLOR_F dash_col = is_light
        ? D2D1::ColorF(0.031f, 0.569f, 0.698f, 0.58f * eff_a)
        : D2D1::ColorF(0.133f, 0.827f, 0.933f, 0.55f * eff_a);
    dc->CreateSolidColorBrush(fill_col, fill_br.put());
    dc->CreateSolidColorBrush(dash_col, dash_br.put());

    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    winrt::com_ptr<ID2D1StrokeStyle> dashed_style;
    if (factory) {
        D2D1_STROKE_STYLE_PROPERTIES sp = D2D1::StrokeStyleProperties();
        sp.dashStyle = D2D1_DASH_STYLE_CUSTOM;
        sp.dashCap = D2D1_CAP_STYLE_ROUND;
        const float dashes[2] = { 4.5f, 3.5f };
        factory->CreateStrokeStyle(sp, dashes, 2, dashed_style.put());
    }

    if (fill_br) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(inner, inner_r, inner_r), fill_br.get());
    }
    if (dash_br) {
        dc->DrawRoundedRectangle(D2D1::RoundedRect(inner, inner_r, inner_r), dash_br.get(), 1.8f, dashed_style.get());
    }

    // Centered stack: cyan glow icon badge + title + subtitle
    const float cx = (inner.left + inner.right) * 0.5f;
    const float cy = (inner.top + inner.bottom) * 0.5f;
    const float badge_sz = compact_zone ? 42.0f : 50.0f;
    const float badge_r = compact_zone ? 13.0f : 16.0f;
    const float title_gap = compact_zone ? 8.0f : 10.0f;
    const float title_h = 20.0f;
    const float desc_gap = 3.0f;
    const float desc_h = 30.0f;
    const float total_content_h = badge_sz + title_gap + title_h + desc_gap + desc_h;
    const float start_y = std::max(inner.top + 8.0f, cy - total_content_h * 0.5f);

    // Soft radial cyan glow behind badge
    D2D1_RECT_F badge_rc = D2D1::RectF(
        cx - badge_sz * 0.5f, start_y,
        cx + badge_sz * 0.5f, start_y + badge_sz
    );
    winrt::com_ptr<ID2D1SolidColorBrush> glow_br;
    if (SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(0.024f, 0.714f, 0.831f, (is_light ? 0.14f : 0.22f) * eff_a), glow_br.put())) && glow_br) {
        D2D1_RECT_F glow_rc = D2D1::RectF(badge_rc.left - 6.0f, badge_rc.top - 6.0f, badge_rc.right + 6.0f, badge_rc.bottom + 6.0f);
        dc->FillRoundedRectangle(D2D1::RoundedRect(glow_rc, badge_r + 4.0f, badge_r + 4.0f), glow_br.get());
    }

    winrt::com_ptr<ID2D1SolidColorBrush> badge_bg;
    winrt::com_ptr<ID2D1SolidColorBrush> badge_brd;
    dc->CreateSolidColorBrush(D2D1::ColorF(0.024f, 0.714f, 0.831f, (is_light ? 0.18f : 0.24f) * eff_a), badge_bg.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.133f, 0.827f, 0.933f, (is_light ? 0.45f : 0.44f) * eff_a), badge_brd.put());
    if (badge_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(badge_rc, badge_r, badge_r), badge_bg.get());
    if (badge_brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(badge_rc, badge_r, badge_r), badge_brd.get(), 1.15f);

    const float bounce_y = -std::abs(std::sin(bounce_phase_sec * 3.8f)) * (compact_zone ? 3.5f : 4.5f);
    D2D1_COLOR_F icon_col = is_light
        ? D2D1::ColorF(0.031f, 0.569f, 0.698f, eff_a)
        : D2D1::ColorF(0.404f, 0.910f, 0.976f, eff_a);
    draw_upload_cloud_icon(dc, cx, (badge_rc.top + badge_rc.bottom) * 0.5f + bounce_y, compact_zone ? 22.0f : 26.0f, icon_col);

    // Localized title & description (1:1 src/services/i18n.ts shelf_drop_title & shelf_drop_desc)
    const wchar_t* title_text = trw(L"Lepas file untuk simpan ke Gili", L"Drop files to stash in Gili");
    const wchar_t* desc_text = trw(
        L"Preview gambar langsung tampil & siap ditarik ke WA, Discord, atau folder lain",
        L"Previews will appear instantly, ready to drag to WhatsApp, Discord, or folders"
    );

    winrt::com_ptr<IDWriteTextFormat> title_fmt;
    if (SUCCEEDED(dwrite->CreateTextFormat(
            L"Segoe UI Variable", nullptr, DWRITE_FONT_WEIGHT_BOLD,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, compact_zone ? 13.5f : 15.0f, L"en-us", title_fmt.put())) && title_fmt) {
        title_fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        title_fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        title_fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        winrt::com_ptr<ID2D1SolidColorBrush> title_br;
        D2D1_COLOR_F title_col = is_light
            ? D2D1::ColorF(0.059f, 0.090f, 0.165f, eff_a)
            : D2D1::ColorF(1.0f, 1.0f, 1.0f, eff_a);
        if (SUCCEEDED(dc->CreateSolidColorBrush(title_col, title_br.put())) && title_br) {
            D2D1_RECT_F trc = D2D1::RectF(inner.left + 14.0f, badge_rc.bottom + title_gap, inner.right - 14.0f, badge_rc.bottom + title_gap + title_h);
            dc->DrawTextW(title_text, static_cast<UINT32>(std::wcslen(title_text)), title_fmt.get(), trc, title_br.get());
        }
    }

    winrt::com_ptr<IDWriteTextFormat> desc_fmt;
    if (SUCCEEDED(dwrite->CreateTextFormat(
            L"Segoe UI Variable", nullptr, DWRITE_FONT_WEIGHT_MEDIUM,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, compact_zone ? 10.5f : 11.5f, L"en-us", desc_fmt.put())) && desc_fmt) {
        desc_fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        desc_fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
        desc_fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
        winrt::com_ptr<ID2D1SolidColorBrush> desc_br;
        D2D1_COLOR_F desc_col = is_light
            ? D2D1::ColorF(0.082f, 0.369f, 0.459f, 0.80f * eff_a)
            : D2D1::ColorF(0.647f, 0.953f, 0.988f, 0.72f * eff_a);
        if (SUCCEEDED(dc->CreateSolidColorBrush(desc_col, desc_br.put())) && desc_br) {
            const float max_desc_w = std::min(320.0f, std::max(120.0f, (inner.right - inner.left) - 28.0f));
            D2D1_RECT_F drc = D2D1::RectF(
                cx - max_desc_w * 0.5f, badge_rc.bottom + title_gap + title_h + desc_gap,
                cx + max_desc_w * 0.5f, inner.bottom - 6.0f
            );
            dc->DrawTextW(desc_text, static_cast<UINT32>(std::wcslen(desc_text)), desc_fmt.get(), drc, desc_br.get());
        }
    }

    if (pushed_layer) {
        dc->PopLayer();
    }
}

} // namespace gili
