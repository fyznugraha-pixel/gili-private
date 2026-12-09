#include "popovers/popover_types.h"
#include "core/i18n.h"
#include "render/icon_cache.h"

#include <Windows.h>
#include <shellapi.h>

#include <algorithm>
#include <cstdio>

namespace gili {

namespace {

std::wstring u8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

} // namespace

void popover_copy_to_clipboard(const std::string& utf8_text) {
    std::wstring w = u8_to_wide(utf8_text);
    if (!OpenClipboard(nullptr)) return;
    EmptyClipboard();
    size_t bytes = (w.size() + 1) * sizeof(wchar_t);
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (mem) {
        void* dst = GlobalLock(mem);
        if (dst) {
            std::memcpy(dst, w.c_str(), bytes);
            GlobalUnlock(mem);
            SetClipboardData(CF_UNICODETEXT, mem);
        } else {
            GlobalFree(mem);
        }
    }
    CloseClipboard();
}

std::string popover_read_system_clipboard() {
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT)) return {};
    if (!OpenClipboard(nullptr)) return {};
    std::string result;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    if (h) {
        if (const wchar_t* ws = static_cast<const wchar_t*>(GlobalLock(h))) {
            int wlen = static_cast<int>(wcsnlen(ws, 240));
            if (wlen > 0) {
                int needed = WideCharToMultiByte(CP_UTF8, 0, ws, wlen, nullptr, 0, nullptr, nullptr);
                if (needed > 0) {
                    result.resize(static_cast<size_t>(needed));
                    WideCharToMultiByte(CP_UTF8, 0, ws, wlen, result.data(), needed, nullptr, nullptr);
                }
            }
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    for (char& c : result) {
        if (c == '\r' || c == '\n' || c == '\t') c = ' ';
    }
    return result;
}

void popover_draw_ring_gauge(
    FlyoutDrawCtx& ctx,
    float cx,
    float cy,
    float radius,
    float stroke_w,
    float ratio_0_1,
    D2D1_COLOR_F col
) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> tr, fg;
    ctx.dc->CreateSolidColorBrush(ctx.pal.slider_track, tr.put());
    ctx.dc->CreateSolidColorBrush(col, fg.put());
    if (tr) {
        ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), radius, radius), tr.get(), stroke_w);
    }
    float r = std::clamp(ratio_0_1, 0.0f, 1.0f);
    if (r < 0.01f || !fg) return;
    if (r >= 0.995f) {
        ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), radius, radius), fg.get(), stroke_w);
        return;
    }
    constexpr float kPi = 3.14159265f;
    float a0 = -kPi * 0.5f;
    float a1 = a0 + r * 2.0f * kPi;
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
        sink->BeginFigure(D2D1::Point2F(cx + std::cos(a0) * radius, cy + std::sin(a0) * radius), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddArc(D2D1::ArcSegment(
            D2D1::Point2F(cx + std::cos(a1) * radius, cy + std::sin(a1) * radius),
            D2D1::SizeF(radius, radius), 0.0f, D2D1_SWEEP_DIRECTION_CLOCKWISE,
            (r > 0.5f) ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL
        ));
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();
        ctx.dc->DrawGeometry(geo.get(), fg.get(), stroke_w, ctx.round_stroke);
    }
}

void popover_open_uri(const std::string& uri_or_path) {
    std::wstring w = u8_to_wide(uri_or_path);
    if (!w.empty()) {
        ShellExecuteW(nullptr, L"open", w.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
}

void popover_draw_header(
    FlyoutDrawCtx& ctx,
    const std::string& title,
    const std::string& badge_text,
    D2D1_COLOR_F accent_col
) {
    const float x0 = 16.0f;
    const float x1 = ctx.width - 16.0f;
    const float seg_w = is_id_ui() ? 96.0f : 78.0f;
    const float text_right = std::max(x0 + 60.0f, x1 - seg_w - 8.0f);

    winrt::com_ptr<ID2D1SolidColorBrush> dot_br;
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(accent_col, dot_br.put())) && dot_br) {
        ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x0 + 5.0f, 23.0f), 4.0f, 4.0f), dot_br.get());
    }
    if (!badge_text.empty()) {
        flyout_draw_text(
            ctx,
            title,
            D2D1::RectF(x0 + 16.0f, 7.5f, text_right, 24.5f),
            12.5f,
            DWRITE_FONT_WEIGHT_SEMI_BOLD,
            ctx.pal.text
        );
        flyout_draw_text(
            ctx,
            badge_text,
            D2D1::RectF(x0 + 16.0f, 23.5f, text_right, 38.5f),
            10.0f,
            DWRITE_FONT_WEIGHT_SEMI_BOLD,
            accent_col
        );
    } else {
        flyout_draw_text(
            ctx,
            title,
            D2D1::RectF(x0 + 16.0f, 11.0f, text_right, 35.0f),
            13.0f,
            DWRITE_FONT_WEIGHT_SEMI_BOLD,
            ctx.pal.text
        );
    }
    flyout_draw_separator(ctx, x0, x1, 44.0f);
}

void popover_draw_view_switcher(
    const std::string& canonical_id,
    FlyoutDrawCtx& ctx,
    CatalogPopoverState& st,
    std::vector<FlyoutHitControl>& ctrls,
    const PopoverActionFn& emit_act
) {
    if (!ctx.dc || canonical_id.empty()) return;

    const float x1 = ctx.width - 16.0f;
    const float icon_w = 36.0f;
    const float pill_w = is_id_ui() ? 54.0f : 36.0f;
    const float pad = 2.0f;
    const float gap = 2.0f;
    const float seg_w = pad * 2.0f + icon_w + gap + pill_w;
    const float seg_h = 22.0f;
    const float seg_x = x1 - seg_w;
    const float seg_y = 12.0f;

    const D2D1_RECT_F outer_r = D2D1::RectF(seg_x, seg_y, seg_x + seg_w, seg_y + seg_h);
    winrt::com_ptr<ID2D1SolidColorBrush> bg_br, border_br;
    ctx.dc->CreateSolidColorBrush(
        ctx.pal.is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.07f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.08f),
        bg_br.put()
    );
    ctx.dc->CreateSolidColorBrush(
        ctx.pal.is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.12f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.12f),
        border_br.put()
    );
    if (bg_br) {
        ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(outer_r, 7.0f, 7.0f), bg_br.get());
    }
    if (border_br) {
        ctx.dc->DrawRoundedRectangle(D2D1::RoundedRect(outer_r, 7.0f, 7.0f), border_br.get(), 1.0f);
    }

    const bool is_full = (st.active_module_view == "full");
    struct SegOpt {
        const char* hit_id;
        const char* view_val;
        const char* label;
        float x;
        float w;
        bool active;
    };
    const SegOpt opts[2] = {
        { "pop_view_compact", "compact", tr("Ikon", "Icon"), seg_x + pad, icon_w, !is_full },
        { "pop_view_full", "full", tr("Panjang", "Pill"), seg_x + pad + icon_w + gap, pill_w, is_full },
    };

    for (const auto& opt : opts) {
        const bool hov = (ctx.hovered_id == opt.hit_id);
        const bool prs = (ctx.pressed_id == opt.hit_id);
        const D2D1_RECT_F btn_r = D2D1::RectF(opt.x, seg_y + pad, opt.x + opt.w, seg_y + seg_h - pad);

        if (opt.active) {
            D2D1_COLOR_F fill = ctx.pal.accent;
            if (prs) fill.a *= 0.85f;
            winrt::com_ptr<ID2D1SolidColorBrush> act_br;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(fill, act_br.put())) && act_br) {
                ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(btn_r, 5.0f, 5.0f), act_br.get());
            }
        } else if (hov || prs) {
            winrt::com_ptr<ID2D1SolidColorBrush> hov_br;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ctx.pal.chip_hover, hov_br.put())) && hov_br) {
                ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(btn_r, 5.0f, 5.0f), hov_br.get());
            }
        }

        const D2D1_COLOR_F txt_col = opt.active
            ? ctx.pal.accent_text
            : (hov ? ctx.pal.text : ctx.pal.text_2);
        flyout_draw_text(
            ctx,
            opt.label,
            btn_r,
            9.8f,
            DWRITE_FONT_WEIGHT_SEMI_BOLD,
            txt_col,
            DWRITE_TEXT_ALIGNMENT_CENTER
        );

        const std::string target_cid = canonical_id;
        const std::string next_view = opt.view_val;
        ctrls.push_back({
            opt.hit_id,
            RectF{ opt.x, seg_y + pad, opt.w, seg_h - pad * 2.0f },
            false,
            false,
            [&st, emit_act, target_cid, next_view]() {
                if (st.active_module_view == next_view) return;
                st.active_module_view = next_view;
                emit_act({ "module:" + target_cid, "set_module_view", target_cid, next_view, 0.0, false, 0, 0 });
            },
            nullptr,
            nullptr
        });
    }
}

void popover_draw_accent_btn(
    FlyoutDrawCtx& ctx,
    const RectF& r,
    const std::string& label,
    D2D1_COLOR_F fill_col,
    bool hovered,
    bool pressed,
    float rad
) {
    D2D1_COLOR_F col = fill_col;
    if (pressed) col.a *= 0.80f;
    else if (hovered) col.a *= 0.90f;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(col, br.put())) && br) {
        ctx.dc->FillRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(r.x, r.y, r.x + r.width, r.y + r.height), rad, rad),
            br.get()
        );
    }
    flyout_draw_text(
        ctx,
        label,
        D2D1::RectF(r.x + 4.0f, r.y, r.x + r.width - 4.0f, r.y + r.height),
        11.5f,
        DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.98f),
        DWRITE_TEXT_ALIGNMENT_CENTER
    );
}

void popover_draw_progress_bar(
    FlyoutDrawCtx& ctx,
    const D2D1_RECT_F& r,
    float ratio_0_1,
    D2D1_COLOR_F fill_col
) {
    float h = r.bottom - r.top;
    float rad = h * 0.5f;
    float clamped = std::clamp(ratio_0_1, 0.0f, 1.0f);
    winrt::com_ptr<ID2D1SolidColorBrush> tr, fl;
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ctx.pal.slider_track, tr.put())) && tr) {
        ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(r, rad, rad), tr.get());
    }
    float fw = (r.right - r.left) * clamped;
    if (fw >= 2.0f && SUCCEEDED(ctx.dc->CreateSolidColorBrush(fill_col, fl.put())) && fl) {
        ctx.dc->FillRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(r.left, r.top, r.left + fw, r.bottom), rad, rad),
            fl.get()
        );
    }
}

std::string popover_format_mmss(int total_sec) {
    int s = std::max(0, total_sec);
    int m = s / 60;
    int rem = s % 60;
    char buf[24]{};
    std::snprintf(buf, sizeof(buf), "%02d:%02d", m, rem);
    return std::string(buf);
}

const ModuleSnapshot* popover_find_live(const CatalogPopoverState& st, const std::string& canonical_id) {
    auto it = st.live_snapshots.find(canonical_id);
    return (it != st.live_snapshots.end()) ? &it->second : nullptr;
}

ModuleSnapshot popover_build_mixer_snapshot(
    float master_volume,
    bool master_muted,
    const std::vector<AudioSessionData>& sessions
) {
    ModuleSnapshot ms{};
    ms.id = "mixer_suara";
    ms.primary_text = "Mixer";
    ms.secondary_text = std::to_string(sessions.size()) + tr(" aplikasi", " apps");
    ms.compact_text = std::to_string(sessions.size());
    const float master = master_muted ? 0.0f : std::clamp(master_volume, 0.0f, 1.0f);
    ms.progress = master;
    ms.active = !master_muted && master > 0.005f;

    // Bar 0 = master volume; bars 1..4 = active app sessions (surfacing lowered/muted apps beyond index 3)
    ms.bars.reserve(5);
    ms.bars.push_back(master);
    const size_t n = sessions.size();
    const size_t base_cnt = std::min<size_t>(4, n);
    for (size_t k = 0; k < base_cnt; ++k) {
        const auto& as = sessions[k];
        ms.bars.push_back(as.muted ? 0.0f : std::clamp(as.volume, 0.0f, 1.0f));
    }
    if (n > 4) {
        std::vector<float> extra_reduced;
        for (size_t k = 4; k < n; ++k) {
            const auto& as = sessions[k];
            float lv = as.muted ? 0.0f : std::clamp(as.volume, 0.0f, 1.0f);
            if (lv < 0.99f) extra_reduced.push_back(lv);
        }
        size_t ex_i = 0;
        for (int slot = static_cast<int>(ms.bars.size()) - 1; slot >= 1 && ex_i < extra_reduced.size(); --slot) {
            if (ms.bars[static_cast<size_t>(slot)] >= 0.99f) {
                ms.bars[static_cast<size_t>(slot)] = extra_reduced[ex_i++];
            }
        }
    }
    return ms;
}

void popover_draw_media_cover_art(
    FlyoutDrawCtx& ctx,
    const D2D1_RECT_F& r,
    float radius,
    const std::string& cache_key,
    const std::string& thumbnail_data_url
) {
    if (!ctx.dc) return;

    // Soft iOS album art elevation shadow
    winrt::com_ptr<ID2D1SolidColorBrush> sh;
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f, ctx.pal.is_light ? 0.16f : 0.36f), sh.put())) && sh) {
        ctx.dc->FillRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(r.left + 2.0f, r.top + 5.0f, r.right - 2.0f, r.bottom + 5.0f), radius, radius),
            sh.get()
        );
    }

    ID2D1Bitmap* bmp = nullptr;
    if (ctx.icon_cache && !thumbnail_data_url.empty()) {
        bmp = ctx.icon_cache->get_or_decode_icon(ctx.dc, cache_key, thumbnail_data_url, "", 0);
    }

    bool drew_bmp = false;
    if (bmp && ctx.factory) {
        D2D1_SIZE_F bsz = bmp->GetSize();
        D2D1_RECT_F src = D2D1::RectF(0.0f, 0.0f, bsz.width, bsz.height);
        if (bsz.width > 1.0f && bsz.height > 1.0f) {
            float dst_aspect = (r.right - r.left) / std::max(1.0f, r.bottom - r.top);
            float src_aspect = bsz.width / bsz.height;
            if (src_aspect > dst_aspect) {
                float cw = bsz.height * dst_aspect;
                src.left = (bsz.width - cw) * 0.5f;
                src.right = src.left + cw;
            } else {
                float ch = bsz.width / std::max(0.1f, dst_aspect);
                src.top = (bsz.height - ch) * 0.5f;
                src.bottom = src.top + ch;
            }
        }
        winrt::com_ptr<ID2D1RoundedRectangleGeometry> clip_geo;
        winrt::com_ptr<ID2D1Layer> layer;
        if (SUCCEEDED(ctx.factory->CreateRoundedRectangleGeometry(D2D1::RoundedRect(r, radius, radius), clip_geo.put()))
            && SUCCEEDED(ctx.dc->CreateLayer(nullptr, layer.put()))) {
            ctx.dc->PushLayer(D2D1::LayerParameters(r, clip_geo.get()), layer.get());
            ctx.dc->DrawBitmap(bmp, r, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, &src);
            ctx.dc->PopLayer();
            drew_bmp = true;
        }
    }

    if (!drew_bmp) {
        D2D1_GRADIENT_STOP stops[2] = {
            { 0.0f, flyout_rgb(0xFB7185) },
            { 1.0f, flyout_rgb(0x7C3AED) }
        };
        winrt::com_ptr<ID2D1GradientStopCollection> gsc;
        winrt::com_ptr<ID2D1LinearGradientBrush> gbr;
        if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(stops, 2, gsc.put())) && gsc
            && SUCCEEDED(ctx.dc->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(D2D1::Point2F(r.left, r.top), D2D1::Point2F(r.right, r.bottom)),
                gsc.get(), gbr.put())) && gbr) {
            ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(r, radius, radius), gbr.get());
        }
        // Apple Music-style double eighth-note glyph inside fallback artwork
        winrt::com_ptr<ID2D1SolidColorBrush> note_br;
        if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.94f), note_br.put())) && note_br) {
            float cx = (r.left + r.right) * 0.5f;
            float cy = (r.top + r.bottom) * 0.5f;
            float sc = std::min(r.right - r.left, r.bottom - r.top) / 64.0f;
            // Tilted elliptical noteheads (-16 deg)
            D2D1_MATRIX_3X2_F prev_t{};
            ctx.dc->GetTransform(&prev_t);
            auto draw_head = [&](float hx, float hy) {
                ctx.dc->SetTransform(D2D1::Matrix3x2F::Rotation(-16.0f, D2D1::Point2F(hx, hy)) * prev_t);
                ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(hx, hy), 5.4f * sc, 3.9f * sc), note_br.get());
            };
            draw_head(cx - 7.8f * sc, cy + 10.5f * sc);
            draw_head(cx + 8.2f * sc, cy + 7.4f * sc);
            ctx.dc->SetTransform(prev_t);

            // Round-capped stems
            ctx.dc->DrawLine(D2D1::Point2F(cx - 3.2f * sc, cy + 9.4f * sc), D2D1::Point2F(cx - 3.2f * sc, cy - 10.2f * sc), note_br.get(), 2.6f * sc, ctx.round_stroke);
            ctx.dc->DrawLine(D2D1::Point2F(cx + 12.8f * sc, cy + 6.3f * sc), D2D1::Point2F(cx + 12.8f * sc, cy - 13.4f * sc), note_br.get(), 2.6f * sc, ctx.round_stroke);

            // Filled parallelogram top beam
            if (ctx.factory) {
                winrt::com_ptr<ID2D1PathGeometry> beam;
                winrt::com_ptr<ID2D1GeometrySink> bs;
                if (SUCCEEDED(ctx.factory->CreatePathGeometry(beam.put())) && SUCCEEDED(beam->Open(bs.put()))) {
                    bs->BeginFigure(D2D1::Point2F(cx - 4.5f * sc, cy - 11.4f * sc), D2D1_FIGURE_BEGIN_FILLED);
                    bs->AddLine(D2D1::Point2F(cx + 14.1f * sc, cy - 14.8f * sc));
                    bs->AddLine(D2D1::Point2F(cx + 14.1f * sc, cy - 9.8f * sc));
                    bs->AddLine(D2D1::Point2F(cx - 4.5f * sc, cy - 6.4f * sc));
                    bs->EndFigure(D2D1_FIGURE_END_CLOSED);
                    bs->Close();
                    ctx.dc->FillGeometry(beam.get(), note_br.get());
                }
            }
        }
    }

    // Glossy top glass specular rim + subtle inner border
    D2D1_GRADIENT_STOP sheen_stops[2] = {
        { 0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.22f) },
        { 1.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.0f) }
    };
    winrt::com_ptr<ID2D1GradientStopCollection> ssc;
    winrt::com_ptr<ID2D1LinearGradientBrush> sbr;
    if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(sheen_stops, 2, ssc.put())) && ssc
        && SUCCEEDED(ctx.dc->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(r.left, r.top), D2D1::Point2F(r.left, r.top + (r.bottom - r.top) * 0.45f)),
            ssc.get(), sbr.put())) && sbr) {
        ctx.dc->FillRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(r.left, r.top, r.right, r.top + (r.bottom - r.top) * 0.45f), radius, radius),
            sbr.get()
        );
    }
    winrt::com_ptr<ID2D1SolidColorBrush> bd;
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, ctx.pal.is_light ? 0.40f : 0.22f), bd.put())) && bd) {
        ctx.dc->DrawRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(r.left + 0.5f, r.top + 0.5f, r.right - 0.5f, r.bottom - 0.5f), radius, radius),
            bd.get(), 1.0f
        );
    }
}

void popover_draw_media_transport_glyph(
    FlyoutDrawCtx& ctx,
    float cx,
    float cy,
    float size_px,
    int kind,
    D2D1_COLOR_F col
) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;

    auto draw_tri = [&](D2D1_POINT_2F p0, D2D1_POINT_2F p1, D2D1_POINT_2F p2) {
        D2D1_POINT_2F pts[3] = { p0, p1, p2 };
        const float cr = std::clamp(size_px * 0.11f, 0.9f, 2.8f);
        auto inset_pt = [&](D2D1_POINT_2F a, D2D1_POINT_2F b) {
            float dx = b.x - a.x, dy = b.y - a.y;
            float len = std::hypot(dx, dy);
            float t = (len > 1e-4f) ? std::min(0.30f, cr / len) : 0.0f;
            return D2D1::Point2F(a.x + dx * t, a.y + dy * t);
        };
        winrt::com_ptr<ID2D1PathGeometry> geo;
        winrt::com_ptr<ID2D1GeometrySink> sink;
        if (SUCCEEDED(ctx.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
            sink->BeginFigure(inset_pt(pts[0], pts[1]), D2D1_FIGURE_BEGIN_FILLED);
            for (int i = 0; i < 3; ++i) {
                int nxt = (i + 1) % 3;
                int nxt2 = (i + 2) % 3;
                sink->AddLine(inset_pt(pts[nxt], pts[i]));
                sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(pts[nxt], inset_pt(pts[nxt], pts[nxt2])));
            }
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            sink->Close();
            ctx.dc->FillGeometry(geo.get(), br.get());
        }
    };

    const float h = size_px * 0.5f;
    if (kind == 0) {
        // iOS Skip Previous (double left-pointing triangles)
        draw_tri(D2D1::Point2F(cx - h * 0.95f, cy), D2D1::Point2F(cx + h * 0.05f, cy - h * 0.72f), D2D1::Point2F(cx + h * 0.05f, cy + h * 0.72f));
        draw_tri(D2D1::Point2F(cx - h * 0.02f, cy), D2D1::Point2F(cx + h * 0.98f, cy - h * 0.72f), D2D1::Point2F(cx + h * 0.98f, cy + h * 0.72f));
    } else if (kind == 3) {
        // iOS Skip Next (double right-pointing triangles)
        draw_tri(D2D1::Point2F(cx + h * 0.95f, cy), D2D1::Point2F(cx - h * 0.05f, cy - h * 0.72f), D2D1::Point2F(cx - h * 0.05f, cy + h * 0.72f));
        draw_tri(D2D1::Point2F(cx + h * 0.02f, cy), D2D1::Point2F(cx - h * 0.98f, cy - h * 0.72f), D2D1::Point2F(cx - h * 0.98f, cy + h * 0.72f));
    } else if (kind == 2) {
        // iOS Pause (two crisp rounded vertical bars)
        float bw = std::max(3.2f, size_px * 0.26f);
        float gap = std::max(2.6f, size_px * 0.22f);
        float bh = size_px * 0.88f;
        float rad = bw * 0.42f;
        ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx - gap * 0.5f - bw, cy - bh * 0.5f, cx - gap * 0.5f, cy + bh * 0.5f), rad, rad), br.get());
        ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx + gap * 0.5f, cy - bh * 0.5f, cx + gap * 0.5f + bw, cy + bh * 0.5f), rad, rad), br.get());
    } else {
        // iOS Play (optically centered right-pointing triangle)
        float ox = size_px * 0.07f;
        draw_tri(
            D2D1::Point2F(cx - h * 0.68f + ox, cy - h * 0.86f),
            D2D1::Point2F(cx + h * 0.92f + ox, cy),
            D2D1::Point2F(cx - h * 0.68f + ox, cy + h * 0.86f)
        );
    }
}

void popover_draw_weather_art(
    FlyoutDrawCtx& ctx,
    float cx,
    float cy,
    float size_px,
    int kind
) {
    if (!ctx.dc) return;
    const float s = size_px / 48.0f;

    // 1. Sun + warm radial halo (Sunny or Partly Cloudy)
    if (kind == 0 || kind == 1) {
        const float sun_x = (kind == 0) ? cx : (cx + 9.0f * s);
        const float sun_y = (kind == 0) ? cy : (cy - 7.5f * s);
        const float sun_r = (kind == 0) ? (12.0f * s) : (9.0f * s);

        D2D1_GRADIENT_STOP hstops[2] = {
            { 0.0f, flyout_rgb(0xFDE047, 0.45f) },
            { 1.0f, flyout_rgb(0xF59E0B, 0.0f) }
        };
        winrt::com_ptr<ID2D1GradientStopCollection> hsc;
        winrt::com_ptr<ID2D1RadialGradientBrush> hbr;
        if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(hstops, 2, hsc.put())) && hsc
            && SUCCEEDED(ctx.dc->CreateRadialGradientBrush(
                D2D1::RadialGradientBrushProperties(D2D1::Point2F(sun_x, sun_y), D2D1::Point2F(0, 0), sun_r * 1.9f, sun_r * 1.9f),
                hsc.get(), hbr.put())) && hbr) {
            ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(sun_x, sun_y), sun_r * 1.9f, sun_r * 1.9f), hbr.get());
        }

        D2D1_GRADIENT_STOP sstops[2] = { { 0.0f, flyout_rgb(0xFEF08A) }, { 1.0f, flyout_rgb(0xF59E0B) } };
        winrt::com_ptr<ID2D1GradientStopCollection> ssc;
        winrt::com_ptr<ID2D1LinearGradientBrush> sbr;
        if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(sstops, 2, ssc.put())) && ssc
            && SUCCEEDED(ctx.dc->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(D2D1::Point2F(sun_x, sun_y - sun_r), D2D1::Point2F(sun_x, sun_y + sun_r)),
                ssc.get(), sbr.put())) && sbr) {
            ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(sun_x, sun_y), sun_r, sun_r), sbr.get());
        }
    }

    // 2. Unified seamless Apple Weather volumetric cloud (no overlapping circle seams)
    if (kind == 1 || kind == 2) {
        const float cl_x = (kind == 1) ? (cx - 2.0f * s) : cx;
        const float cl_y = (kind == 2) ? (cy - 3.5f * s) : (cy + 3.0f * s);
        auto pt = [&](float dx, float dy) { return D2D1::Point2F(cl_x + dx * s, cl_y + dy * s); };

        winrt::com_ptr<ID2D1PathGeometry> cloud_geo;
        winrt::com_ptr<ID2D1GeometrySink> cs;
        if (ctx.factory && SUCCEEDED(ctx.factory->CreatePathGeometry(cloud_geo.put())) && SUCCEEDED(cloud_geo->Open(cs.put()))) {
            cs->BeginFigure(pt(-9.2f, 9.6f), D2D1_FIGURE_BEGIN_FILLED);
            cs->AddBezier(D2D1::BezierSegment(pt(-13.8f, 9.6f), pt(-16.8f, 6.4f), pt(-16.8f, 2.4f)));
            cs->AddBezier(D2D1::BezierSegment(pt(-16.8f, -1.4f), pt(-14.0f, -4.4f), pt(-10.1f, -5.0f)));
            cs->AddBezier(D2D1::BezierSegment(pt(-8.2f, -10.8f), pt(-2.8f, -14.0f), pt(3.2f, -13.6f)));
            cs->AddBezier(D2D1::BezierSegment(pt(8.8f, -13.2f), pt(13.2f, -9.4f), pt(14.5f, -4.4f)));
            cs->AddBezier(D2D1::BezierSegment(pt(18.8f, -4.0f), pt(21.6f, -0.4f), pt(21.6f, 3.6f)));
            cs->AddBezier(D2D1::BezierSegment(pt(21.6f, 7.2f), pt(18.6f, 9.6f), pt(14.6f, 9.6f)));
            cs->EndFigure(D2D1_FIGURE_END_CLOSED);
            cs->Close();

            D2D1_GRADIENT_STOP cstops[3] = {
                { 0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f) },
                { 0.58f, flyout_rgb(kind == 2 ? 0xE2E8F0 : 0xF1F5F9, 1.0f) },
                { 1.0f, flyout_rgb(kind == 2 ? 0x94A3B8 : 0xCBD5E1, 1.0f) }
            };
            winrt::com_ptr<ID2D1GradientStopCollection> csc;
            winrt::com_ptr<ID2D1LinearGradientBrush> cbr;
            if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(cstops, 3, csc.put())) && csc
                && SUCCEEDED(ctx.dc->CreateLinearGradientBrush(
                    D2D1::LinearGradientBrushProperties(pt(0, -14.0f), pt(0, 9.6f)),
                    csc.get(), cbr.put())) && cbr) {
                ctx.dc->FillGeometry(cloud_geo.get(), cbr.get());
            }

            // Clipped internal specular puffs for Apple Weather 3D softness
            D2D1_RECT_F clip_r = D2D1::RectF(cl_x - 20.0f * s, cl_y - 16.0f * s, cl_x + 24.0f * s, cl_y + 12.0f * s);
            ctx.dc->PushLayer(D2D1::LayerParameters1(clip_r, cloud_geo.get()), nullptr);
            auto puff = [&](float px, float py, float pr, D2D1_COLOR_F col) {
                D2D1_GRADIENT_STOP ps[2] = { { 0.0f, col }, { 1.0f, D2D1::ColorF(col.r, col.g, col.b, 0.0f) } };
                winrt::com_ptr<ID2D1GradientStopCollection> psc;
                winrt::com_ptr<ID2D1RadialGradientBrush> pbr;
                if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(ps, 2, psc.put())) && psc
                    && SUCCEEDED(ctx.dc->CreateRadialGradientBrush(
                        D2D1::RadialGradientBrushProperties(pt(px, py), D2D1::Point2F(0, 0), pr * s, pr * s),
                        psc.get(), pbr.put())) && pbr) {
                    ctx.dc->FillEllipse(D2D1::Ellipse(pt(px, py), pr * s, pr * s), pbr.get());
                }
            };
            puff(1.5f, -7.5f, 10.5f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.85f));
            puff(-9.5f, 0.5f, 7.2f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.72f));
            if (kind == 1) {
                puff(13.5f, -3.5f, 12.0f, flyout_rgb(0xFEF3C7, 0.45f));
            }
            ctx.dc->PopLayer();
        }
    }

    // 3. Rain/drizzle diagonal cyan droplets
    if (kind == 2) {
        winrt::com_ptr<ID2D1SolidColorBrush> drop_br;
        if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(flyout_rgb(0x38BDF8, 0.95f), drop_br.put())) && drop_br) {
            const float dx[3] = { -8.0f, 0.5f, 9.0f };
            const float dy[3] = { 10.5f, 12.5f, 10.5f };
            for (int i = 0; i < 3; ++i) {
                float x0 = cx + dx[i] * s;
                float y0 = cy + dy[i] * s;
                ctx.dc->DrawLine(
                    D2D1::Point2F(x0, y0),
                    D2D1::Point2F(x0 - 2.4f * s, y0 + 6.5f * s),
                    drop_br.get(),
                    std::max(1.6f, 2.2f * s),
                    ctx.round_stroke
                );
            }
        }
    }
}

} // namespace gili
