#include "core/dock_modules.h"
#include "core/glass_math.h"
#include "flyouts/flyout_search.h"
#include "layout/dock_layout.h"
#include "standby/standby_render_common.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_idle_overlays.h"
#include "notch/notch_quick_capture.h"
#include "notch/notch_lucide_icons.h"
#include "notch/notch_notif_banner.h"
#include "notch/notch_prayer_types.h"
#include "popovers/popover_types.h"
#include "render/icon_cache.h"
#include "widgets/module_batch_1.h"
#include "widgets/module_batch_2.h"
#include "widgets/module_batch_3.h"
#include "widgets/module_batch_4.h"
#include "widgets/module_batch_5.h"
#include "widgets/module_visuals.h"
#include "widgets/module_visuals_media.h"
#include "widgets/module_widgets.h"

#include <Windows.h>
#include <d2d1_3.h>
#include <dwrite.h>
#include <wincodec.h>
#include <winrt/base.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

int g_errors = 0;
int g_warnings = 0;

void fail_msg(const std::string& msg) {
    std::fprintf(stderr, "[BUG] %s\n", msg.c_str());
    ++g_errors;
}

void warn_msg(const std::string& msg) {
    std::fprintf(stderr, "[WARN] %s\n", msg.c_str());
    ++g_warnings;
}

struct PixelStats {
    int non_zero_alpha = 0;
    float min_luma = 1.0f;
    float max_luma = 0.0f;
    float avg_luma = 0.0f;
    uint64_t hash = 1469598103934665603ULL;
};

PixelStats analyze_card_pixels(IWICBitmap* bmp, int x0, int y0, int w, int h) {
    PixelStats st{};
    if (!bmp || w <= 4 || h <= 4) return st;

    // Sample interior (inset 3px to ignore card border/sheen)
    WICRect rc{ x0 + 3, y0 + 3, std::max(1, w - 6), std::max(1, h - 6) };
    winrt::com_ptr<IWICBitmapLock> lock;
    if (FAILED(bmp->Lock(&rc, WICBitmapLockRead, lock.put())) || !lock) return st;

    UINT buf_sz = 0;
    BYTE* ptr = nullptr;
    UINT stride = 0;
    lock->GetStride(&stride);
    if (FAILED(lock->GetDataPointer(&buf_sz, &ptr)) || !ptr) return st;

    double luma_sum = 0.0;
    int count = 0;
    for (int y = 0; y < rc.Height; ++y) {
        const BYTE* row = ptr + static_cast<size_t>(y) * stride;
        for (int x = 0; x < rc.Width; ++x) {
            BYTE b = row[x * 4 + 0];
            BYTE g = row[x * 4 + 1];
            BYTE r = row[x * 4 + 2];
            BYTE a = row[x * 4 + 3];
            if (a > 8) {
                ++st.non_zero_alpha;
                st.hash ^= (static_cast<uint64_t>(r) << 24) | (static_cast<uint64_t>(g) << 16) | (static_cast<uint64_t>(b) << 8) | a;
                st.hash *= 1099511628211ULL;
                float af = static_cast<float>(a) / 255.0f;
                // Unpremultiply safely
                float rf = std::clamp((static_cast<float>(r) / 255.0f) / af, 0.0f, 1.0f);
                float gf = std::clamp((static_cast<float>(g) / 255.0f) / af, 0.0f, 1.0f);
                float bf = std::clamp((static_cast<float>(b) / 255.0f) / af, 0.0f, 1.0f);
                float lum = 0.299f * rf + 0.587f * gf + 0.114f * bf;
                st.min_luma = std::min(st.min_luma, lum);
                st.max_luma = std::max(st.max_luma, lum);
                luma_sum += lum;
                ++count;
            }
        }
    }
    if (count > 0) st.avg_luma = static_cast<float>(luma_sum / count);
    return st;
}

bool rects_overlap(const gili::RectF& a, const gili::RectF& b) {
    return (a.x < b.x + b.width - 0.5f) && (a.x + a.width > b.x + 0.5f)
        && (a.y < b.y + b.height - 0.5f) && (a.y + a.height > b.y + 0.5f);
}

void run_layout_matrix_tests() {
    using namespace gili;
    const auto& all = all_catalog_module_themes();

    const std::vector<std::vector<std::string>> batches = {
        { "acara_berikutnya", "to_do_fokus", "pomodoro", "catat_cepat", "clipboard", "water_tracker", "kalender_mini", "streak_kebiasaan" },
        { "tangkap_layar", "peluncur_cepat", "hitung_mundur", "kalkulator_konverter", "waktu_layar", "jadwal_kelas", "text_snippet", "drop_zone_mini" },
        { "pantau_sistem", "jaringan", "baterai_daya", "output_audio", "desktop_virtual", "mode_fokus", "gpu_suhu", "penyimpanan" },
        { "privasi_kamera_mic", "mixer_suara", "baterai_perangkat", "hotspot_vpn", "sedang_diputar", "cuaca", "jam_dunia", "visualizer" },
        { "kontrol_media", "kutipan_harian", "suara_ambient", "progres_hari", "waktu_sholat", "kualitas_udara", "check_in_mood", "istirahat_mata", "kuota_ai" },
    };

    // Verify batches cover all 41 unique modules
    std::unordered_map<std::string, int> seen;
    for (const auto& b : batches) {
        for (const auto& id : b) ++seen[id];
    }
    if (seen.size() != 41 || all.size() != 41) {
        fail_msg("Batch list does not cover all 41 catalog modules");
    }

    std::vector<DockAppItem> apps(3);
    for (int i = 0; i < 3; ++i) {
        apps[i].id = "app_" + std::to_string(i);
        apps[i].name = "App " + std::to_string(i);
        apps[i].is_pinned = true;
    }
    SystemTrayTelemetry tel{};
    tel.battery_present = true;

    const DockShape shapes[3] = { DockShape::Floating, DockShape::Anchored, DockShape::FullWidth };
    const DockPosition positions[4] = { DockPosition::Bottom, DockPosition::Top, DockPosition::Left, DockPosition::Right };
    const float heights[3] = { 36.0f, 48.0f, 64.0f };
    const char* views[2] = { "compact", "full" };

    int layouts_checked = 0;
    for (size_t bi = 0; bi < batches.size(); ++bi) {
        for (DockShape sh : shapes) {
            for (DockPosition pos : positions) {
                for (float h : heights) {
                    for (const char* vw : views) {
                        NavbarConfig cfg{};
                        cfg.shape = sh;
                        cfg.position = pos;
                        cfg.taskbar_height = h;
                        cfg.modules.push_back({ "startSearch", 1, true, "compact", "center" });
                        cfg.modules.push_back({ "pinnedApps", 2, true, "compact", "center" });
                        for (size_t mi = 0; mi < batches[bi].size(); ++mi) {
                            int grp = (mi < 4) ? 2 : 3;
                            std::string fwz = (mi < 4) ? "left" : "right";
                            cfg.modules.push_back({ batches[bi][mi], grp, true, vw, fwz });
                        }
                        cfg.modules.push_back({ "clockDate", 3, true, "compact", "right" });

                        auto lay = compute_dock_layout(cfg, apps, tel, 1920.0f, 1080.0f);
                        ++layouts_checked;

                        int mod_count = 0;
                        for (size_t i = 0; i < lay.items.size(); ++i) {
                            const auto& it = lay.items[i];
                            if (it.rect_css.width <= 1.0f || it.rect_css.height <= 1.0f) {
                                fail_msg("Zero/invalid rect for item " + it.id + " in batch " + std::to_string(bi + 1));
                            }
                            if (it.rect_css.x < -1.0f || it.rect_css.y < -1.0f
                                || it.rect_css.x + it.rect_css.width > lay.body_w_css + 1.5f
                                || it.rect_css.y + it.rect_css.height > lay.body_h_css + 1.5f) {
                                fail_msg("Out-of-bounds item " + it.id + " in batch " + std::to_string(bi + 1)
                                    + " shape=" + std::to_string(static_cast<int>(sh))
                                    + " pos=" + std::to_string(static_cast<int>(pos)));
                            }
                            if (it.kind == DockElementKind::CatalogModule) {
                                ++mod_count;
                                if (cfg.is_vertical() && it.module_is_pill) {
                                    fail_msg("Vertical dock allowed pill mode for " + it.id);
                                }
                                int hit = hit_test_dock_items(
                                    lay.items,
                                    it.rect_css.x + it.rect_css.width * 0.5f,
                                    it.rect_css.y + it.rect_css.height * 0.5f
                                );
                                if (hit != static_cast<int>(i)) {
                                    fail_msg("Hit-test mismatch for module " + it.id);
                                }
                            }
                            for (size_t j = i + 1; j < lay.items.size(); ++j) {
                                if (rects_overlap(it.rect_css, lay.items[j].rect_css)) {
                                    fail_msg("Overlap between " + it.id + " and " + lay.items[j].id
                                        + " in batch " + std::to_string(bi + 1)
                                        + " shape=" + std::to_string(static_cast<int>(sh))
                                        + " pos=" + std::to_string(static_cast<int>(pos))
                                        + " h=" + std::to_string(static_cast<int>(h))
                                        + " view=" + vw);
                                }
                            }
                        }
                        if (mod_count != static_cast<int>(batches[bi].size())) {
                            fail_msg("Expected " + std::to_string(batches[bi].size()) + " modules in batch " + std::to_string(bi + 1) + ", got " + std::to_string(mod_count));
                        }
                    }
                }
            }
        }
    }
    std::printf("[PASS] Layout matrix verified: %d layouts across all 5 batches\n", layouts_checked);
}

void run_d2d_offscreen_render_tests() {
    using namespace gili;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    {
    winrt::com_ptr<IWICImagingFactory> wic;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(wic.put()))) || !wic) {
        fail_msg("Failed to create WIC factory");
        return;
    }

    winrt::com_ptr<ID2D1Factory1> d2d_factory;
    D2D1_FACTORY_OPTIONS fopts{};
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), &fopts, d2d_factory.put_void())) || !d2d_factory) {
        fail_msg("Failed to create D2D1Factory1");
        return;
    }

    winrt::com_ptr<IDWriteFactory> dw_factory;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(dw_factory.put()))) || !dw_factory) {
        fail_msg("Failed to create IDWriteFactory");
        return;
    }

    winrt::com_ptr<ID2D1StrokeStyle> round_stroke;
    D2D1_STROKE_STYLE_PROPERTIES sp = D2D1::StrokeStyleProperties(
        D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND
    );
    d2d_factory->CreateStrokeStyle(sp, nullptr, 0, round_stroke.put());

    constexpr int kCanvasW = 240;
    constexpr int kCanvasH = 80;
    winrt::com_ptr<IWICBitmap> bmp;
    if (FAILED(wic->CreateBitmap(kCanvasW, kCanvasH, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, bmp.put())) || !bmp) {
        fail_msg("Failed to create WIC bitmap");
        return;
    }

    D2D1_RENDER_TARGET_PROPERTIES rt_props = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        96.0f, 96.0f
    );
    winrt::com_ptr<ID2D1RenderTarget> base_rt;
    if (FAILED(d2d_factory->CreateWicBitmapRenderTarget(bmp.get(), rt_props, base_rt.put())) || !base_rt) {
        fail_msg("Failed to create WIC render target");
        return;
    }
    winrt::com_ptr<ID2D1DeviceContext> dc;
    if (FAILED(base_rt->QueryInterface(IID_PPV_ARGS(dc.put()))) || !dc) {
        fail_msg("Failed to query ID2D1DeviceContext from WIC render target");
        return;
    }

    ModuleWidgetRenderer renderer;
    renderer.init(dw_factory.get());

    AudioSpectrumState spec{};
    spec.has_live_data = true;
    spec.is_playing = true;
    for (size_t i = 0; i < 16; ++i) spec.bands[i] = 0.25f + 0.04f * static_cast<float>(i);

    const auto& all = all_catalog_module_themes();

    // 1. Verify 40/40 bespoke handler coverage directly
    {
        std::unordered_map<uint64_t, winrt::com_ptr<IDWriteTextFormat>> tcache;
        dc->BeginDraw();
        dc->Clear(D2D1::ColorF(0, 0, 0, 0));
        for (const auto& t : all) {
            ModuleDrawCtx ctx{};
            ctx.dc = dc.get();
            ctx.factory = d2d_factory.get();
            ctx.dwrite = dw_factory.get();
            ctx.round_stroke = round_stroke.get();
            ctx.card_rect = D2D1::RectF(10, 10, 150, 52);
            ctx.w = 140;
            ctx.h = 42;
            ctx.is_pill = true;
            ctx.ink_col = D2D1::ColorF(1, 1, 1, 1);
            ctx.sub_col = D2D1::ColorF(0.8f, 0.8f, 0.9f, 0.8f);
            ctx.track_col = D2D1::ColorF(1, 1, 1, 0.2f);
            ctx.text_cache = &tcache;
            auto snap = make_default_module_snapshot(t.id);
            bool ok = try_draw_module_batch_1(ctx, t.id, snap)
                || try_draw_module_batch_2(ctx, t.id, snap)
                || try_draw_module_batch_3(ctx, t.id, snap)
                || try_draw_module_batch_4(ctx, t.id, snap, spec)
                || try_draw_module_batch_5(ctx, t.id, snap);
            if (!ok) {
                fail_msg(std::string("Module fell through batch_1..5 handlers: ") + t.id);
            }
        }
        HRESULT hr = dc->EndDraw();
        if (FAILED(hr)) fail_msg("Direct batch handler EndDraw failed");
    }

    // 2. Render all 40 modules x 2 views x 5 styles x 2 heights = 800 renders + pixel contrast audit
    struct StyleCase {
        const char* name;
        const char* mod_style;
        const char* mod_color;
        bool dock_light;
    };
    const StyleCase styles[5] = {
        { "colorful", "colorful", "#1d4ed8", false },
        { "follow-dark", "followTaskbar", "#1d4ed8", false },
        { "follow-light", "followTaskbar", "#1d4ed8", true },
        { "custom-dark", "custom", "#0f172a", false },
        { "custom-light", "custom", "#f8fafc", true },
    };
    const float card_hs[2] = { 42.0f, 30.0f }; // standard & dense

    int renders_ok = 0;
    for (const auto& t : all) {
        auto snap = make_default_module_snapshot(t.id);
        for (const auto& sc : styles) {
            for (float ch : card_hs) {
                for (int v = 0; v < 2; ++v) {
                    bool is_pill = (v == 1);
                    NavbarConfig cfg{};
                    cfg.module_style = sc.mod_style;
                    cfg.module_custom_color = sc.mod_color;
                    cfg.taskbar_height = ch + 6.0f;
                    cfg.style = DockStyle::Liquid;
                    cfg.modules = { { t.id, 2, true, is_pill ? "full" : "compact", "" } };

                    auto lay = compute_dock_layout(cfg, {}, {}, 1920.0f, 1080.0f);
                    float cw = ch;
                    for (const auto& it : lay.items) {
                        if (it.kind == DockElementKind::CatalogModule) {
                            cw = it.rect_css.width;
                            break;
                        }
                    }

                    DockHitItem item{};
                    item.kind = DockElementKind::CatalogModule;
                    item.id = t.id;
                    item.module_is_pill = is_pill;
                    item.rect_css = RectF{ 10.0f, 10.0f, std::min(cw, 210.0f), ch };

                    GlassSurfacePalette pal = compute_dock_glass_palette(cfg);
                    pal.is_light = sc.dock_light;
                    pal.is_custom_light = sc.dock_light;

                    dc->BeginDraw();
                    // Composite over matching bright/dark canvas so translucent followTaskbar cards can be audited for real contrast!
                    dc->Clear(sc.dock_light ? D2D1::ColorF(0.92f, 0.94f, 0.97f, 1.0f) : D2D1::ColorF(0.08f, 0.09f, 0.13f, 1.0f));
                    renderer.draw_catalog_module(dc.get(), d2d_factory.get(), item, &snap, spec, cfg, pal, false, false, 0.0f, 0.0f, round_stroke.get());
                    HRESULT hr = dc->EndDraw();
                    if (FAILED(hr)) {
                        fail_msg(std::string("EndDraw failed for ") + t.id + " [" + sc.name + "]");
                        continue;
                    }
                    ++renders_ok;

                    auto stats = analyze_card_pixels(bmp.get(), 10, 10, static_cast<int>(item.rect_css.width), static_cast<int>(ch));
                    if (stats.non_zero_alpha == 0) {
                        fail_msg(std::string("Blank render for ") + t.id + " [" + sc.name + "]");
                    }
                    float spread = stats.max_luma - stats.min_luma;
                    if (spread < 0.14f) {
                        warn_msg(std::string("Low contrast spread (") + std::to_string(spread) + ") on "
                            + t.id + " [" + sc.name + " " + (is_pill ? "pill" : "compact")
                            + " h=" + std::to_string(static_cast<int>(ch)) + "]");
                    }
                }
            }
        }
    }
    std::printf("[PASS] Offscreen Direct2D render matrix verified: %d/800 renders\n", renders_ok);

    // 3. Adversarial / malformed snapshot stress test (NaN, Inf, empty strings, 200-char strings, extreme indices)
    int adv_ok = 0;
    const float qnan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    std::vector<ModuleSnapshot> bad_snaps(4);
    bad_snaps[0].progress = qnan;
    bad_snaps[0].bars = { qnan, inf, -inf, -5.0f, 999.0f };
    bad_snaps[0].active_index = -99;
    bad_snaps[0].total_count = -5;

    bad_snaps[1].primary_text = "";
    bad_snaps[1].secondary_text = "";
    bad_snaps[1].compact_text = "";
    bad_snaps[1].progress = 999.0f;
    bad_snaps[1].bars = { 0.5f };

    bad_snaps[2].primary_text = std::string(200, 'W');
    bad_snaps[2].secondary_text = std::string(200, 'X');
    bad_snaps[2].compact_text = "999999";
    bad_snaps[2].badge_text = "999+";
    bad_snaps[2].progress = -10.0f;
    bad_snaps[2].bars.assign(32, 1.5f);
    bad_snaps[2].active_index = 999;
    bad_snaps[2].total_count = 999;

    bad_snaps[3].primary_text = "Jadwal \xE2\x80\x94 \xE2\x86\x93 999 Mb/s";
    bad_snaps[3].progress = 0.0f;
    bad_snaps[3].active = true;
    bad_snaps[3].alert = true;

    AudioSpectrumState bad_spec{};
    bad_spec.has_live_data = true;
    bad_spec.is_playing = true;
    bad_spec.bands.fill(qnan);

    NavbarConfig cfg{};
    cfg.module_style = "colorful";
    GlassSurfacePalette pal = compute_dock_glass_palette(cfg);

    for (const auto& t : all) {
        for (size_t k = 0; k < bad_snaps.size(); ++k) {
            ModuleSnapshot s = bad_snaps[k];
            s.id = t.id;
            for (int v = 0; v < 2; ++v) {
                DockHitItem item{};
                item.kind = DockElementKind::CatalogModule;
                item.id = t.id;
                item.module_is_pill = (v == 1);
                item.rect_css = RectF{ 10.0f, 10.0f, v == 1 ? 130.0f : 30.0f, 30.0f };
                dc->BeginDraw();
                dc->Clear(D2D1::ColorF(0, 0, 0, 1));
                renderer.draw_catalog_module(dc.get(), d2d_factory.get(), item, &s, (k == 0 ? bad_spec : spec), cfg, pal, true, true, 5.0f, 0.0f, round_stroke.get());
                HRESULT hr = dc->EndDraw();
                if (FAILED(hr)) {
                    fail_msg(std::string("Adversarial case ") + std::to_string(k) + " failed EndDraw for " + t.id);
                } else {
                    ++adv_ok;
                }
            }
        }
    }
    std::printf("[PASS] Adversarial NaN/Inf/empty/overflow render stress verified: %d/320 renders\n", adv_ok);

    // 4. Verify live state reactivity (active toggle & Bluetooth device bars actually mutate rendered pixels)
    auto render_hash = [&](const std::string& mod_id, const ModuleSnapshot& s, bool is_pill) -> uint64_t {
        DockHitItem it{};
        it.kind = DockElementKind::CatalogModule;
        it.id = mod_id;
        it.module_is_pill = is_pill;
        it.rect_css = RectF{ 10.0f, 10.0f, is_pill ? 136.0f : 42.0f, 42.0f };
        dc->BeginDraw();
        dc->Clear(D2D1::ColorF(0.08f, 0.09f, 0.13f, 1.0f));
        renderer.draw_catalog_module(dc.get(), d2d_factory.get(), it, &s, spec, cfg, pal, false, false, 0.0f, 0.0f, round_stroke.get());
        dc->EndDraw();
        return analyze_card_pixels(bmp.get(), 10, 10, static_cast<int>(it.rect_css.width), 42).hash;
    };

    for (const char* toggle_id : { "pomodoro", "mode_fokus", "sedang_diputar", "kontrol_media" }) {
        ModuleSnapshot s0 = make_default_module_snapshot(toggle_id);
        ModuleSnapshot s1 = s0;
        s0.active = false;
        s1.active = true;
        if (render_hash(toggle_id, s0, true) == render_hash(toggle_id, s1, true)) {
            fail_msg(std::string("Active state toggle did not visually update pill for ") + toggle_id);
        }
    }
    {
        ModuleSnapshot b0 = make_default_module_snapshot("baterai_perangkat");
        ModuleSnapshot b1 = b0;
        b0.bars = { 0.20f, 0.30f, 0.40f };
        b1.bars = { 0.95f, 0.88f, 0.99f };
        if (render_hash("baterai_perangkat", b0, true) == render_hash("baterai_perangkat", b1, true)) {
            fail_msg("baterai_perangkat pill ignored live snap.bars values");
        }
    }
    std::printf("[PASS] Live state & data reactivity verified (5 interactive modules)\n");

    // 5. Stage 3: Render all 40 native catalog module popovers (Dark Liquid & Light Solid = 80 offscreen renders)
    {
        CatalogPopoverState pop_st{};
        pop_st.spectrum = spec;
        std::unordered_map<uint64_t, winrt::com_ptr<IDWriteTextFormat>> pop_tcache;
        int pop_renders = 0;
        for (const auto& t : all) {
            float pw = 304.0f, ph = 300.0f;
            get_catalog_popover_size(t.id, pw, ph);
            for (int mode = 0; mode < 2; ++mode) {
                NavbarConfig pcfg{};
                pcfg.style = (mode == 0) ? DockStyle::Liquid : DockStyle::Solid;
                pcfg.background = (mode == 0) ? DockBackground::Black : DockBackground::Custom;
                pcfg.custom_color = (mode == 0) ? "" : "#f8fafc";
                auto gpal = compute_dock_glass_palette(pcfg);
                auto fpal = build_flyout_palette(pcfg, gpal);

                FlyoutDrawCtx fctx{};
                fctx.dc = dc.get();
                fctx.factory = d2d_factory.get();
                fctx.dwrite = dw_factory.get();
                fctx.round_stroke = round_stroke.get();
                fctx.pal = fpal;
                fctx.width = pw;
                fctx.height = ph;
                fctx.text_cache = &pop_tcache;

                std::vector<FlyoutHitControl> ctrls;
                dc->BeginDraw();
                dc->Clear(D2D1::ColorF(0, 0, 0, 0));
                flyout_draw_shell_surface(dc.get(), d2d_factory.get(), pw, ph, 24.0f, pcfg, gpal, fpal);
                draw_catalog_module_popover(
                    t.id, fctx, pop_st, ctrls,
                    [](const FlyoutActionEvent&) {},
                    [](const ModuleSnapshot&) {},
                    []() {}
                );
                HRESULT phr = dc->EndDraw();
                if (FAILED(phr)) {
                    fail_msg(std::string("Native popover render failed for ") + t.id);
                } else {
                    ++pop_renders;
                }
            }
        }
        std::printf("[PASS] Native 40-module popovers offscreen render verified: %d/80 renders\n", pop_renders);
    }

    // 6. Stage 4: Notification banner auto-layout metrics & offscreen Direct2D render verification
    {
        struct BannerCase {
            const char* name;
            NotchIdleNotifState notif;
        };
        auto make_notif = [](const char* title, const char* body, bool compact, bool progress) {
            NotchIdleNotifState n{};
            n.kind = compact ? NotchIdleNotifKind::Clipboard : NotchIdleNotifKind::Message;
            n.app_name = "Gili";
            n.title = title;
            n.body = body;
            n.compact_pill = compact;
            n.created_ms = progress ? 1000 : 0;
            n.duration_ms = progress ? 4500 : 0;
            n.expires_at_ms = progress ? 5500 : 0;
            return n;
        };
        const BannerCase cases[] = {
            { "test_notif", make_notif("Test Notification", "Native C++ Notch is ready to display notifications.", false, true) },
            { "short_msg", make_notif("Budi", "Ok sip!", false, true) },
            { "long_wrap", make_notif("Project Update", "Halo, tolong cek build terbaru karena ada beberapa update penting pada sistem notifikasi dan tampilan StandBy.", false, true) },
            { "explicit_nl", make_notif("Kalender", "Meeting Desain\nRuang Rapat Lantai 3 pukul 14:30 WIB bersama tim", false, false) },
            { "overflow_clamp", make_notif("Very Long Notification", "Ini pesan notifikasi yang sangat panjang sekali untuk memastikan wrapping dibatasi rapi dua baris dengan tanda elipsis di akhir tanpa pernah memotong huruf di tengah kalimat maupun menyisakan ruang kosong yang tidak perlu pada kapsul Dynamic Island Gili desktop widget modern.", false, true) },
            { "title_only", make_notif("Koneksi tersambung kembali", "", false, false) },
            { "compact_pill", make_notif("AirPods Pro", "Connected \xC2\xB7 92%", true, false) },
        };

        int banner_renders = 0;
        for (const auto& bc : cases) {
            NotchNotifBannerLayout L = compute_notch_notif_banner_layout(bc.notif, dw_factory.get());
            if (L.pill_w < 148.0f || L.pill_w > 460.0f || L.pill_h < 46.0f || L.pill_h > 90.0f) {
                fail_msg(std::string("Banner size out of bounds for ") + bc.name);
            }
            if (std::string(bc.name) == "test_notif" && (L.multiline || L.pill_w < 320.0f || L.pill_h > 62.0f)) {
                fail_msg("test_notif regression: expected sleek single-line fit without vertical void");
            }
            if (std::string(bc.name) == "long_wrap" && (!L.multiline || L.pill_h < 64.0f)) {
                fail_msg("long_wrap failed to enable 2-line auto-layout wrap");
            }
            if (std::string(bc.name) == "overflow_clamp" && L.body_w.find(L'\u2026') == std::wstring::npos) {
                fail_msg("overflow_clamp did not trim >2 lines with ellipsis");
            }
            if (std::string(bc.name) == "title_only" && (!L.single_row || L.pill_h > 54.0f)) {
                fail_msg("title_only failed to center vertically as single row");
            }

            for (int theme = 0; theme < 2; ++theme) {
                D2D1_COLOR_F tcol = (theme == 0) ? D2D1::ColorF(1, 1, 1, 1) : D2D1::ColorF(0.11f, 0.11f, 0.12f, 1);
                D2D1_COLOR_F bcol = (theme == 0) ? D2D1::ColorF(0.65f, 0.66f, 0.70f, 1) : D2D1::ColorF(0.36f, 0.38f, 0.44f, 1);
                D2D1_RECT_F body_rc = D2D1::RectF(10.0f, 10.0f, 10.0f + L.pill_w, 10.0f + L.pill_h);
                dc->BeginDraw();
                dc->Clear(D2D1::ColorF(0, 0, 0, 0));
                draw_notch_notif_banner_text(dc.get(), dw_factory.get(), body_rc, L, tcol, bcol);
                if (FAILED(dc->EndDraw())) {
                    fail_msg(std::string("Notif banner D2D render failed for ") + bc.name);
                } else {
                    ++banner_renders;
                }
            }
        }
        // Verify live external app notification banner hit-testing (Open App + Dismiss buttons)
        {
            NotchIdleNotifState app_notif{};
            app_notif.kind = NotchIdleNotifKind::Message;
            app_notif.notif_id = "notif_99";
            app_notif.app_name = "WhatsApp";
            app_notif.aumid = "5319275A.WhatsAppDesktop_cv1g1gvanyjgm!App";
            app_notif.windows_id = 42;
            app_notif.title = "Budi";
            app_notif.body = "Halo, jadi meeting jam 2?";
            app_notif.created_ms = 1000;
            app_notif.duration_ms = 4500;
            app_notif.expires_at_ms = 5500;

            NotchNotifBannerLayout AL = compute_notch_notif_banner_layout(app_notif, dw_factory.get());
            D2D1_RECT_F abody = D2D1::RectF(0.0f, 0.0f, AL.pill_w, AL.pill_h);
            float bcy = (abody.top + (abody.bottom - AL.bottom_reserve)) * 0.5f;
            auto h_dis = hit_test_notch_idle_overlay(NotchIdleMode::NotifBanner, abody, {}, {}, abody.right - 24.0f, bcy, &app_notif);
            auto h_open = hit_test_notch_idle_overlay(NotchIdleMode::NotifBanner, abody, {}, {}, abody.right - 54.0f, bcy, &app_notif);
            if (h_dis.zone != NotchIdleOverlayHitZone::NotifDismissBtn) {
                fail_msg("NotifBanner NotifDismissBtn hit-test mismatch");
            }
            if (h_open.zone != NotchIdleOverlayHitZone::NotifOpenAppBtn) {
                fail_msg("NotifBanner NotifOpenAppBtn hit-test mismatch");
            }
            NotchIdleOverlayInteraction binter{};
            binter.hovered = NotchIdleOverlayHitZone::NotifOpenAppBtn;
            dc->BeginDraw();
            dc->Clear(D2D1::ColorF(0, 0, 0, 0));
            draw_notch_idle_notif_banner(dc.get(), dw_factory.get(), abody, app_notif, false, 1.0f, &binter);
            if (FAILED(dc->EndDraw())) {
                fail_msg("NotifBanner live app actions D2D render failed");
            }
        }
        notch_clear_notif_banner_cache();
        notch_clear_text_format_cache();
        std::printf("[PASS] Native notif banner auto-layout & Direct2D render verified: %d/14 renders\n", banner_renders);
    }

    // 7. Search flyout ranking & full >200 app catalog verification (including UWP/Store AUMIDs)
    {
        gili::SearchFlyoutState st{};
        st.active_tab = "all";
        for (int i = 0; i < 200; ++i) {
            st.all_apps.push_back({
                "app_" + std::to_string(i),
                "App " + std::to_string(i),
                "C:\\Start\\App" + std::to_string(i) + ".lnk",
                "C:\\Program Files\\CodeTools\\app" + std::to_string(i) + ".exe",
                "",
                "",
            });
        }
        st.all_apps.push_back({
            "vscode",
            "Visual Studio Code",
            "C:\\Start\\VSCode.lnk",
            "C:\\Program Files\\VSCode\\Code.exe",
            "",
            "",
        });
        st.all_apps.push_back({
            "whatsapp",
            "WhatsApp",
            "shell:AppsFolder\\5319275A.WhatsAppDesktop_cv1g1gvanyjgm!App",
            "",
            "",
            "",
        });
        st.recent_files.push_back({
            "WhatsApp Image 2026-08-11.jpeg",
            "C:\\Users\\test\\KTP\\WhatsApp Image 2026-08-11.jpeg",
            "KTP",
            "image",
            "Kemarin",
        });

        st.query = "whatsapp";
        auto wa_res = gili::build_search_results(st);
        if (wa_res.size() < 2
            || wa_res[0].kind != "app" || wa_res[0].title != "WhatsApp"
            || wa_res[0].target != "shell:AppsFolder\\5319275A.WhatsAppDesktop_cv1g1gvanyjgm!App"
            || wa_res[1].kind != "file") {
            fail_msg("Search failed to prioritize UWP WhatsApp app ahead of matching WhatsApp files");
        }

        // Exact/word-boundary name match must outrank 200 earlier apps whose target_path contains "code"
        st.query = "code";
        auto code_res = gili::build_search_results(st);
        if (code_res.empty() || code_res[0].kind != "app" || code_res[0].title != "Visual Studio Code") {
            fail_msg("Search failed to rank Visual Studio Code ahead of path-only matches");
        }

        // Apps tab must expose >120 installed apps
        st.active_tab = "apps";
        st.query.clear();
        auto all_tab = gili::build_search_results(st);
        if (all_tab.size() < 202) {
            fail_msg("Apps tab truncated installed catalog below 202 entries");
        }
        std::printf("[PASS] Native search ranking & full app catalog verified (%zu apps)\n", all_tab.size());
    }

    // 8. StandBy iOS-style weather & battery icons offscreen Direct2D render + optional PNG inspection export
    {
        constexpr int kPw = 920;
        constexpr int kPh = 350;
        winrt::com_ptr<IWICBitmap> wbmp;
        winrt::com_ptr<ID2D1RenderTarget> wrt;
        winrt::com_ptr<ID2D1DeviceContext> wdc;
        if (SUCCEEDED(wic->CreateBitmap(kPw, kPh, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, wbmp.put())) && wbmp
            && SUCCEEDED(d2d_factory->CreateWicBitmapRenderTarget(wbmp.get(), rt_props, wrt.put())) && wrt
            && SUCCEEDED(wrt->QueryInterface(IID_PPV_ARGS(wdc.put()))) && wdc) {
            struct WxCase { const wchar_t* label; int code; bool night_hr; bool mono; };
            const WxCase cases[] = {
                { L"Clear Day",   0,  false, false },
                { L"Clear Night", 0,  true,  false },
                { L"Partly Day",  2,  false, false },
                { L"Partly Night",2,  true,  false },
                { L"Overcast",    3,  false, false },
                { L"Fog",         45, false, false },
                { L"Rain",        61, false, false },
                { L"Snow",        73, false, false },
                { L"Storm",       95, false, false },
                { L"Night Red",   2,  false, true  },
            };
            wdc->BeginDraw();
            wdc->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 1.0f));
            for (int i = 0; i < 10; ++i) {
                int col = i % 5;
                int row = i / 5;
                float cx = 92.0f + static_cast<float>(col) * 184.0f;
                float cy = 54.0f + static_cast<float>(row) * 116.0f;
                D2D1_COLOR_F tint = cases[i].mono
                    ? D2D1::ColorF(1.0f, 69.0f / 255.0f, 58.0f / 255.0f, 1.0f)
                    : D2D1::ColorF(1.0f, 159.0f / 255.0f, 10.0f / 255.0f, 1.0f);
                gili::sb_draw_weather_icon(wdc.get(), cases[i].code, cases[i].night_hr, cx, cy, 74.0f, tint, cases[i].mono);
                gili::sb_draw_text(wdc.get(), dw_factory.get(), cases[i].label, L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    D2D1::RectF(cx - 80.0f, cy + 40.0f, cx + 80.0f, cy + 60.0f),
                    D2D1::ColorF(0.75f, 0.77f, 0.82f, 1.0f), DWRITE_TEXT_ALIGNMENT_CENTER);
            }
            struct BatCase { const wchar_t* label; int pct; bool chg; bool mono; };
            const BatCase bcases[] = {
                { L"100% Chg", 100, true,  false },
                { L"58% Chg",  58,  true,  false },
                { L"85% Norm", 85,  false, false },
                { L"15% Low",  15,  false, false },
                { L"Night Chg",88,  true,  true  },
            };
            for (int i = 0; i < 5; ++i) {
                float cx = 92.0f + static_cast<float>(i) * 184.0f;
                float cy = 286.0f;
                D2D1_COLOR_F tint = bcases[i].mono
                    ? D2D1::ColorF(1.0f, 69.0f / 255.0f, 58.0f / 255.0f, 1.0f)
                    : (bcases[i].chg ? D2D1::ColorF(48.0f / 255.0f, 209.0f / 255.0f, 88.0f / 255.0f, 1.0f)
                                     : D2D1::ColorF(245.0f / 255.0f, 245.0f / 255.0f, 247.0f / 255.0f, 1.0f));
                gili::sb_draw_battery_icon(wdc.get(), bcases[i].pct, bcases[i].chg, cx - 22.0f, cy, 40.0f, tint, bcases[i].mono);
                gili::sb_draw_battery_icon(wdc.get(), bcases[i].pct, bcases[i].chg, cx + 28.0f, cy, 25.0f, tint, bcases[i].mono);
                gili::sb_draw_text(wdc.get(), dw_factory.get(), bcases[i].label, L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    D2D1::RectF(cx - 80.0f, cy + 26.0f, cx + 80.0f, cy + 46.0f),
                    D2D1::ColorF(0.75f, 0.77f, 0.82f, 1.0f), DWRITE_TEXT_ALIGNMENT_CENTER);
            }
            if (FAILED(wdc->EndDraw())) {
                fail_msg("StandBy weather/battery icons D2D render failed");
            }
            gili::sb_clear_render_caches();
            gili::notch_clear_lucide_icon_cache();

            wchar_t out_path[MAX_PATH]{};
            if (GetEnvironmentVariableW(L"GILI_EXPORT_WEATHER_PREVIEW", out_path, MAX_PATH) > 0) {
                winrt::com_ptr<IWICStream> stream;
                winrt::com_ptr<IWICBitmapEncoder> enc;
                winrt::com_ptr<IWICBitmapFrameEncode> frame;
                if (SUCCEEDED(wic->CreateStream(stream.put())) && stream
                    && SUCCEEDED(stream->InitializeFromFilename(out_path, GENERIC_WRITE))
                    && SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, enc.put())) && enc
                    && SUCCEEDED(enc->Initialize(stream.get(), WICBitmapEncoderNoCache))
                    && SUCCEEDED(enc->CreateNewFrame(frame.put(), nullptr)) && frame
                    && SUCCEEDED(frame->Initialize(nullptr))
                    && SUCCEEDED(frame->SetSize(kPw, kPh))) {
                    WICPixelFormatGUID pf = GUID_WICPixelFormat32bppBGRA;
                    frame->SetPixelFormat(&pf);
                    frame->WriteSource(wbmp.get(), nullptr);
                    frame->Commit();
                    enc->Commit();
                }
            }
            std::printf("[PASS] StandBy iOS weather & battery icons offscreen render verified: 10 weather + 10 battery renders\n");
        }
    }

    // 9. Comprehensive iOS Icon Audit contact sheet (StandBy + Notch + Flyouts/Modules/Popovers)
    {
        constexpr int kCw = 1100;
        constexpr int kCh = 780;
        winrt::com_ptr<IWICBitmap> cbmp;
        winrt::com_ptr<ID2D1RenderTarget> crt;
        winrt::com_ptr<ID2D1DeviceContext> cdc;
        if (SUCCEEDED(wic->CreateBitmap(kCw, kCh, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, cbmp.put())) && cbmp
            && SUCCEEDED(d2d_factory->CreateWicBitmapRenderTarget(cbmp.get(), rt_props, crt.put())) && crt
            && SUCCEEDED(crt->QueryInterface(IID_PPV_ARGS(cdc.put()))) && cdc) {
            cdc->BeginDraw();
            cdc->Clear(D2D1::ColorF(0.06f, 0.07f, 0.09f, 1.0f));

            const D2D1_COLOR_F white = D2D1::ColorF(0.96f, 0.97f, 0.99f, 1.0f);
            const D2D1_COLOR_F muted = D2D1::ColorF(0.64f, 0.68f, 0.75f, 1.0f);
            const D2D1_COLOR_F hdr = D2D1::ColorF(0.38f, 0.78f, 1.0f, 1.0f);

            // Section 1: StandBy icons (19 icons, 2 rows x 10 cols)
            gili::sb_draw_text(cdc.get(), dw_factory.get(), L"STANDBY ICONS (19)", L"Segoe UI", 13.0f, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(20.0f, 12.0f, 500.0f, 32.0f), hdr, DWRITE_TEXT_ALIGNMENT_LEADING);
            struct SbEntry { const wchar_t* name; gili::StandbyIcon id; };
            const SbEntry sb_icons[] = {
                { L"Grid", gili::StandbyIcon::LayoutGrid }, { L"Clock", gili::StandbyIcon::Clock },
                { L"Timer", gili::StandbyIcon::Timer }, { L"Music", gili::StandbyIcon::Music },
                { L"Moon", gili::StandbyIcon::Moon }, { L"Sun", gili::StandbyIcon::Sun },
                { L"Settings", gili::StandbyIcon::Settings }, { L"Close", gili::StandbyIcon::CloseX },
                { L"ChevUp", gili::StandbyIcon::ChevronUp }, { L"ChevDn", gili::StandbyIcon::ChevronDown },
                { L"Play", gili::StandbyIcon::Play }, { L"Pause", gili::StandbyIcon::Pause },
                { L"SkipBk", gili::StandbyIcon::SkipBack }, { L"SkipFw", gili::StandbyIcon::SkipForward },
                { L"Reset", gili::StandbyIcon::RotateCcw }, { L"MapPin", gili::StandbyIcon::MapPin },
                { L"Drops", gili::StandbyIcon::Droplets }, { L"Cpu", gili::StandbyIcon::Cpu },
                { L"Check", gili::StandbyIcon::Check },
            };
            for (int i = 0; i < 19; ++i) {
                float cx = 56.0f + static_cast<float>(i % 10) * 106.0f;
                float cy = 62.0f + static_cast<float>(i / 10) * 64.0f;
                gili::sb_draw_icon(cdc.get(), sb_icons[i].id, cx, cy, 26.0f, white, 2.0f);
                gili::sb_draw_text(cdc.get(), dw_factory.get(), sb_icons[i].name, L"Segoe UI", 10.5f, DWRITE_FONT_WEIGHT_MEDIUM,
                    D2D1::RectF(cx - 46.0f, cy + 18.0f, cx + 46.0f, cy + 34.0f), muted, DWRITE_TEXT_ALIGNMENT_CENTER);
            }

            // Section 2: Notch Lucide Icons (30 upgraded icons, 3 rows x 10 cols)
            gili::sb_draw_text(cdc.get(), dw_factory.get(), L"NOTCH ICONS (30 KEY UPGRADES)", L"Segoe UI", 13.0f, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(20.0f, 180.0f, 500.0f, 200.0f), hdr, DWRITE_TEXT_ALIGNMENT_LEADING);
            struct NEntry { const wchar_t* name; gili::LucideIcon id; };
            const NEntry n_icons[] = {
                { L"Moon", gili::LucideIcon::Moon }, { L"Bell", gili::LucideIcon::Bell },
                { L"BellOff", gili::LucideIcon::BellOff }, { L"WifiOff", gili::LucideIcon::WifiOff },
                { L"Thermo", gili::LucideIcon::Thermometer }, { L"Settings", gili::LucideIcon::Settings },
                { L"CloudSun", gili::LucideIcon::CloudSun }, { L"Flame", gili::LucideIcon::Flame },
                { L"Droplet", gili::LucideIcon::Droplet }, { L"Sunrise", gili::LucideIcon::Sunrise },
                { L"Sunset", gili::LucideIcon::Sunset }, { L"MapPin", gili::LucideIcon::MapPin },
                { L"Palette", gili::LucideIcon::Palette }, { L"Gamepad", gili::LucideIcon::Gamepad2 },
                { L"Bed", gili::LucideIcon::BedDouble }, { L"Music2", gili::LucideIcon::Music2 },
                { L"Headph", gili::LucideIcon::Headphones }, { L"Timer", gili::LucideIcon::Timer },
                { L"Play", gili::LucideIcon::Play }, { L"SkipFw", gili::LucideIcon::SkipForward },
                { L"Volume2", gili::LucideIcon::Volume2 }, { L"VolumeX", gili::LucideIcon::VolumeX },
                { L"BatChg", gili::LucideIcon::BatteryCharging }, { L"RotCw", gili::LucideIcon::RotateCw },
                { L"RotCcw", gili::LucideIcon::RotateCcw }, { L"Lock", gili::LucideIcon::Lock },
                { L"BT", gili::LucideIcon::Bluetooth }, { L"Pin", gili::LucideIcon::Pin },
                { L"Folder", gili::LucideIcon::Folder }, { L"Copy", gili::LucideIcon::Copy },
            };
            for (int i = 0; i < 30; ++i) {
                float cx = 56.0f + static_cast<float>(i % 10) * 106.0f;
                float cy = 232.0f + static_cast<float>(i / 10) * 68.0f;
                gili::draw_lucide_icon(cdc.get(), n_icons[i].id, cx, cy, 26.0f, white, 1.9f);
                gili::sb_draw_text(cdc.get(), dw_factory.get(), n_icons[i].name, L"Segoe UI", 10.5f, DWRITE_FONT_WEIGHT_MEDIUM,
                    D2D1::RectF(cx - 46.0f, cy + 18.0f, cx + 46.0f, cy + 34.0f), muted, DWRITE_TEXT_ALIGNMENT_CENTER);
            }

            // Section 3: Flyouts, Modules & Popovers (26 icons)
            gili::sb_draw_text(cdc.get(), dw_factory.get(), L"TASKBAR, FLYOUTS & POPOVERS (26 KEY UPGRADES)", L"Segoe UI", 13.0f, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(20.0f, 444.0f, 600.0f, 464.0f), hdr, DWRITE_TEXT_ALIGNMENT_LEADING);

            gili::FlyoutDrawCtx fctx{};
            fctx.dc = cdc.get();
            fctx.factory = d2d_factory.get();
            fctx.dwrite = dw_factory.get();
            fctx.round_stroke = round_stroke.get();
            fctx.pal.is_light = false;

            gili::ModuleDrawCtx mctx{};
            mctx.dc = cdc.get();
            mctx.factory = d2d_factory.get();
            mctx.round_stroke = round_stroke.get();

            const wchar_t* fl_labels[26] = {
                L"Settings", L"Bluetooth", L"Airplane", L"Pencil", L"Trash",
                L"Shield", L"Battery", L"Speaker", L"Muted", L"WiFi",
                L"Sun", L"Lock", L"Sliders", L"Power", L"Refresh",
                L"Folder", L"Image", L"Doc", L"Code", L"CloudRain",
                L"Camera", L"Book", L"FolderDn", L"Moon", L"Headph",
                L"WxRain/Nt"
            };
            for (int i = 0; i < 26; ++i) {
                float cx = 56.0f + static_cast<float>(i % 10) * 106.0f;
                float cy = 496.0f + static_cast<float>(i / 10) * 86.0f;
                switch (i) {
                    case 0: gili::flyout_draw_settings_icon(fctx, cx, cy, 26.0f, white); break;
                    case 1: gili::flyout_draw_device_icon(fctx, cx, cy, 26.0f, "bluetooth", white); break;
                    case 2: gili::flyout_draw_plane_icon(fctx, cx, cy, 26.0f, white); break;
                    case 3: gili::flyout_draw_pencil_icon(fctx, cx, cy, 26.0f, white); break;
                    case 4: gili::flyout_draw_trash_icon(fctx, cx, cy, 26.0f, white); break;
                    case 5: gili::flyout_draw_shield_icon(fctx, cx, cy, 26.0f, white); break;
                    case 6: gili::flyout_draw_battery_glyph(fctx, cx - 10.0f, cy, 78, true, D2D1::ColorF(0.19f, 0.82f, 0.35f, 1.0f)); break;
                    case 7: gili::flyout_draw_speaker_icon(fctx, cx, cy, 26.0f, 2, white); break;
                    case 8: gili::flyout_draw_speaker_icon(fctx, cx, cy, 26.0f, 0, white); break;
                    case 9:
                        gili::flyout_draw_wifi_icon(fctx, cx - 16.0f, cy, 24.0f, white, false);
                        gili::flyout_draw_wifi_icon(fctx, cx + 16.0f, cy, 24.0f, white, true);
                        break;
                    case 10: gili::flyout_draw_sun_icon(fctx, cx, cy, 26.0f, white); break;
                    case 11: gili::flyout_draw_lock_icon(fctx, cx, cy, 26.0f, white); break;
                    case 12: gili::flyout_draw_sliders_icon(fctx, cx, cy, 26.0f, white); break;
                    case 13: gili::flyout_draw_power_icon(fctx, cx, cy, 26.0f, white); break;
                    case 14: gili::flyout_draw_refresh_icon(fctx, cx, cy, 26.0f, white); break;
                    case 15: gili::flyout_draw_file_icon(fctx, cx, cy, 26.0f, "folder", white); break;
                    case 16: gili::flyout_draw_file_icon(fctx, cx, cy, 26.0f, "image", white); break;
                    case 17: gili::flyout_draw_file_icon(fctx, cx, cy, 26.0f, "doc", white); break;
                    case 18: gili::flyout_draw_file_icon(fctx, cx, cy, 26.0f, "code", white); break;
                    case 19: gili::draw_ios_cloud_rain(mctx, cx, cy, 26.0f, white); break;
                    case 20: gili::draw_ios_camera(mctx, cx, cy, 26.0f, white); break;
                    case 21: gili::draw_ios_book_open(mctx, cx, cy, 26.0f, white); break;
                    case 22: gili::draw_ios_folder_down(mctx, cx, cy, 26.0f, white); break;
                    case 23: gili::draw_ios_moon_filled(mctx, cx, cy, 26.0f, white); break;
                    case 24: gili::draw_ios_headphones(mctx, cx, cy, 26.0f, white); break;
                    case 25:
                        gili::draw_ios_weather_scene(mctx, cx - 32.0f, cy - 18.0f, 44.0f, 34.0f, 3);
                        gili::draw_ios_weather_scene(mctx, cx + 16.0f, cy - 18.0f, 44.0f, 34.0f, 4);
                        gili::popover_draw_weather_art(fctx, cx + 100.0f, cy, 42.0f, 1);
                        gili::popover_draw_weather_art(fctx, cx + 158.0f, cy, 42.0f, 2);
                        break;
                }
                gili::sb_draw_text(cdc.get(), dw_factory.get(), fl_labels[i], L"Segoe UI", 10.5f, DWRITE_FONT_WEIGHT_MEDIUM,
                    D2D1::RectF(cx - 46.0f, cy + 20.0f, cx + 46.0f, cy + 36.0f), muted, DWRITE_TEXT_ALIGNMENT_CENTER);
            }

            if (FAILED(cdc->EndDraw())) {
                fail_msg("Icon audit contact sheet D2D render failed");
            }
            gili::sb_clear_render_caches();
            gili::notch_clear_lucide_icon_cache();

            wchar_t out_path[MAX_PATH]{};
            if (GetEnvironmentVariableW(L"GILI_EXPORT_ICON_AUDIT_PREVIEW", out_path, MAX_PATH) > 0) {
                winrt::com_ptr<IWICStream> stream;
                winrt::com_ptr<IWICBitmapEncoder> enc;
                winrt::com_ptr<IWICBitmapFrameEncode> frame;
                if (SUCCEEDED(wic->CreateStream(stream.put())) && stream
                    && SUCCEEDED(stream->InitializeFromFilename(out_path, GENERIC_WRITE))
                    && SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, enc.put())) && enc
                    && SUCCEEDED(enc->Initialize(stream.get(), WICBitmapEncoderNoCache))
                    && SUCCEEDED(enc->CreateNewFrame(frame.put(), nullptr)) && frame
                    && SUCCEEDED(frame->Initialize(nullptr))
                    && SUCCEEDED(frame->SetSize(kCw, kCh))) {
                    WICPixelFormatGUID pf = GUID_WICPixelFormat32bppBGRA;
                    frame->SetPixelFormat(&pf);
                    frame->WriteSource(cbmp.get(), nullptr);
                    frame->Commit();
                    enc->Commit();
                }
            }
            std::printf("[PASS] Icon audit contact sheet verified: 19 StandBy + 30 Notch + 29 Flyout/Module/Popover renders\n");
        }
    }

    // Adhan Alert + Pre-Reminder offscreen Direct2D render & hit-test verification (Compact 548x152 + 416x58)
    {
        constexpr UINT kAw = 608, kAh = 640;
        winrt::com_ptr<IWICBitmap> abmp;
        winrt::com_ptr<ID2D1RenderTarget> art;
        winrt::com_ptr<ID2D1DeviceContext> adc;
        if (SUCCEEDED(wic->CreateBitmap(kAw, kAh, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, abmp.put())) &&
            SUCCEEDED(d2d_factory->CreateWicBitmapRenderTarget(abmp.get(), rt_props, art.put())) &&
            SUCCEEDED(art->QueryInterface(__uuidof(ID2D1DeviceContext), adc.put_void())) && adc) {
            gili::NotchPrayerState pr{};
            pr.prayer_mins = { 4 * 60 + 8, 11 * 60 + 47, 15 * 60 + 13, 18 * 60 + 1, 19 * 60 + 17 };
            pr.completed = { true, true, false, false, false };

            gili::NotchPrayerToastState adhan{};
            adhan.active = true;
            adhan.is_prayer_time = true;
            adhan.prayer_index = 2;
            adhan.location_name = "Jakarta";
            adhan.orbit_t = 0.72f;

            gili::NotchPrayerToastState isha = adhan;
            isha.prayer_index = 4;
            isha.orbit_t = 0.78f;

            gili::NotchPrayerToastState pre{};
            pre.active = true;
            pre.is_prayer_time = false;
            pre.prayer_index = 2;
            pre.minutes_left = 5;
            pre.location_name = "Jakarta";

            gili::NotchIdleOverlayInteraction inter{};

            D2D1_RECT_F dark_body = D2D1::RectF(30.0f, 22.0f, 578.0f, 174.0f);
            D2D1_RECT_F isha_body = D2D1::RectF(30.0f, 196.0f, 578.0f, 348.0f);
            D2D1_RECT_F light_body = D2D1::RectF(30.0f, 370.0f, 578.0f, 522.0f);
            D2D1_RECT_F pre_body = D2D1::RectF(96.0f, 550.0f, 512.0f, 608.0f);

            // Verify all interactive hit zones align with compact rendered layout
            auto h_pri = gili::hit_test_notch_idle_overlay(gili::NotchIdleMode::PrayerToast, dark_body, {}, adhan, 376.0f, 99.0f);
            auto h_sec = gili::hit_test_notch_idle_overlay(gili::NotchIdleMode::PrayerToast, dark_body, {}, adhan, 480.0f, 99.0f);
            auto h_mute = gili::hit_test_notch_idle_overlay(gili::NotchIdleMode::PrayerToast, dark_body, {}, adhan, 542.0f, 99.0f);
            auto h_strip = gili::hit_test_notch_idle_overlay(gili::NotchIdleMode::PrayerToast, dark_body, {}, adhan, 304.0f, 150.0f);
            if (h_pri.zone != gili::NotchIdleOverlayHitZone::PrayerPrimaryBtn ||
                h_sec.zone != gili::NotchIdleOverlayHitZone::PrayerSecondaryBtn ||
                h_mute.zone != gili::NotchIdleOverlayHitZone::PrayerMuteBtn ||
                h_strip.zone != gili::NotchIdleOverlayHitZone::PrayerStripTab) {
                fail_msg("Adhan Alert hit-test zone mismatch");
            }

            adc->BeginDraw();
            adc->Clear(D2D1::ColorF(0.11f, 0.12f, 0.14f, 1.0f));
            winrt::com_ptr<ID2D1SolidColorBrush> dark_shell, light_shell, brd_d, brd_l;
            adc->CreateSolidColorBrush(D2D1::ColorF(0.043f, 0.051f, 0.063f, 1.0f), dark_shell.put());
            adc->CreateSolidColorBrush(D2D1::ColorF(0.965f, 0.973f, 0.969f, 1.0f), light_shell.put());
            adc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.09f), brd_d.put());
            adc->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.10f), brd_l.put());

            adc->FillRoundedRectangle(D2D1::RoundedRect(dark_body, 26.0f, 26.0f), dark_shell.get());
            adc->DrawRoundedRectangle(D2D1::RoundedRect(dark_body, 26.0f, 26.0f), brd_d.get(), 1.0f);
            gili::draw_notch_prayer_toast(adc.get(), dw_factory.get(), dark_body, adhan, pr, inter, false, 1.0f);

            adc->FillRoundedRectangle(D2D1::RoundedRect(isha_body, 26.0f, 26.0f), dark_shell.get());
            adc->DrawRoundedRectangle(D2D1::RoundedRect(isha_body, 26.0f, 26.0f), brd_d.get(), 1.0f);
            gili::draw_notch_prayer_toast(adc.get(), dw_factory.get(), isha_body, isha, pr, inter, false, 1.0f);

            adc->FillRoundedRectangle(D2D1::RoundedRect(light_body, 26.0f, 26.0f), light_shell.get());
            adc->DrawRoundedRectangle(D2D1::RoundedRect(light_body, 26.0f, 26.0f), brd_l.get(), 1.0f);
            gili::draw_notch_prayer_toast(adc.get(), dw_factory.get(), light_body, adhan, pr, inter, true, 1.0f);

            adc->FillRoundedRectangle(D2D1::RoundedRect(pre_body, 20.0f, 20.0f), dark_shell.get());
            adc->DrawRoundedRectangle(D2D1::RoundedRect(pre_body, 20.0f, 20.0f), brd_d.get(), 1.0f);
            gili::draw_notch_prayer_toast(adc.get(), dw_factory.get(), pre_body, pre, pr, inter, false, 1.0f);

            if (FAILED(adc->EndDraw())) {
                fail_msg("Adhan Alert D2D offscreen render failed");
            }
            gili::notch_clear_lucide_icon_cache();

            wchar_t adhan_out[MAX_PATH]{};
            if (GetEnvironmentVariableW(L"GILI_EXPORT_ADHAN_PREVIEW", adhan_out, MAX_PATH) > 0) {
                winrt::com_ptr<IWICStream> stream;
                winrt::com_ptr<IWICBitmapEncoder> enc;
                winrt::com_ptr<IWICBitmapFrameEncode> frame;
                if (SUCCEEDED(wic->CreateStream(stream.put())) && stream
                    && SUCCEEDED(stream->InitializeFromFilename(adhan_out, GENERIC_WRITE))
                    && SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, enc.put())) && enc
                    && SUCCEEDED(enc->Initialize(stream.get(), WICBitmapEncoderNoCache))
                    && SUCCEEDED(enc->CreateNewFrame(frame.put(), nullptr)) && frame
                    && SUCCEEDED(frame->Initialize(nullptr))
                    && SUCCEEDED(frame->SetSize(kAw, kAh))) {
                    WICPixelFormatGUID pf = GUID_WICPixelFormat32bppBGRA;
                    frame->SetPixelFormat(&pf);
                    frame->WriteSource(abmp.get(), nullptr);
                    frame->Commit();
                    enc->Commit();
                }
            }
            std::printf("[PASS] Notch Adhan Alert & Pre-Reminder offscreen render & hit-test verified (Dark Sun + Moon + Light)\n");
        }
    }

    // Quick Todo & Quick Note offscreen render + hit-test verification (Dark + Light, Input + Saved)
    {
        constexpr UINT kQw = 1180;
        constexpr UINT kQh = 760;
        winrt::com_ptr<IWICBitmap> qbmp;
        winrt::com_ptr<ID2D1RenderTarget> qrt;
        winrt::com_ptr<ID2D1DeviceContext> qdc;
        if (SUCCEEDED(wic->CreateBitmap(kQw, kQh, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, qbmp.put())) && qbmp
            && SUCCEEDED(d2d_factory->CreateWicBitmapRenderTarget(qbmp.get(), rt_props, qrt.put())) && qrt
            && SUCCEEDED(qrt->QueryInterface(__uuidof(ID2D1DeviceContext), qdc.put_void())) && qdc) {

            gili::NotchTodoState demo_todos{};
            demo_todos.items.push_back({ 1, "Meeting desain besok", false, true, "Weekly", "Tomorrow", "14:00", gili::NotchTodoDueStatus::Upcoming, 1796900000000LL });
            demo_todos.items.push_back({ 2, "Review PR sidecar C++", false, false, "", "Today", "18:00", gili::NotchTodoDueStatus::Soon, 1796830000000LL });
            demo_todos.items.push_back({ 3, "Beli kopi bubuk", false, false, "", "", "", gili::NotchTodoDueStatus::None, 0 });

            gili::NotchNotesState demo_notes{};
            demo_notes.notes.push_back({ 10, "Ide fitur Quick Capture", "Shortcut Ctrl+Shift+N langsung turun dari Notch", 2, true, false, {}, "16:50" });
            demo_notes.notes.push_back({ 11, "Link dokumentasi D2D", "https://learn.microsoft.com/direct2d", 0, false, false, {}, "14:15" });

            SYSTEMTIME ref{};
            ref.wYear = 2026; ref.wMonth = 12; ref.wDay = 9; ref.wDayOfWeek = 3; ref.wHour = 16; ref.wMinute = 30;

            gili::NotchQuickCaptureState qt_in{};
            qt_in.kind = gili::NotchQuickCaptureKind::QuickTodo;
            qt_in.input_text = "Meeting desain besok 14:00";
            qt_in.shortcut_label = "CTRL ALT T";
            qt_in.nlp = gili::parse_quick_todo_nlp(qt_in.input_text, true, &ref);

            gili::NotchQuickCaptureState qt_saved = qt_in;
            qt_saved.saved = true;
            qt_saved.saved_id = 1;
            qt_saved.saved_title = "Meeting desain";

            gili::NotchQuickCaptureState qn_in{};
            qn_in.kind = gili::NotchQuickCaptureKind::QuickNote;
            qn_in.input_text = "Ide fitur Quick Capture\nShortcut Ctrl+Shift+N langsung turun dari Notch";
            qn_in.shortcut_label = "CTRL SHIFT N";
            qn_in.note_color_idx = 2;
            qn_in.note_pinned = true;

            gili::NotchQuickCaptureState qn_saved = qn_in;
            qn_saved.saved = true;
            qn_saved.saved_id = 10;
            qn_saved.saved_title = "Ide fitur Quick Capture";

            gili::NotchQuickCaptureInteraction qinter{};

            D2D1_RECT_F rc_qt_dark = D2D1::RectF(24.0f, 24.0f, 24.0f + 552.0f, 24.0f + 222.0f);
            D2D1_RECT_F rc_qt_light = D2D1::RectF(600.0f, 24.0f, 600.0f + 552.0f, 24.0f + 222.0f);
            D2D1_RECT_F rc_qt_saved = D2D1::RectF(24.0f, 266.0f, 24.0f + 552.0f, 266.0f + 298.0f);
            D2D1_RECT_F rc_qn_dark = D2D1::RectF(600.0f, 266.0f, 600.0f + 512.0f, 266.0f + 174.0f);
            D2D1_RECT_F rc_qn_saved = D2D1::RectF(600.0f, 456.0f, 600.0f + 512.0f, 456.0f + 294.0f);

            // Verify hit-tests for Save, Cancel, DateClear, Undo, OpenFull, ColorDot, PinToggle
            auto h_save = gili::hit_test_notch_quick_capture(dw_factory.get(), rc_qt_dark, qt_in, demo_todos, demo_notes, rc_qt_dark.right - 40.0f, rc_qt_dark.bottom - 24.0f);
            if (h_save.zone != gili::NotchQuickCaptureHitZone::SaveBtn) fail_msg("QuickTodo SaveBtn hit-test mismatch");
            auto h_due = gili::hit_test_notch_quick_capture(dw_factory.get(), rc_qt_dark, qt_in, demo_todos, demo_notes, rc_qt_dark.left + 60.0f, rc_qt_dark.top + 112.0f);
            if (h_due.zone != gili::NotchQuickCaptureHitZone::TodoDateChipClear) fail_msg("QuickTodo DateChipClear hit-test mismatch");
            auto h_undo = gili::hit_test_notch_quick_capture(dw_factory.get(), rc_qt_saved, qt_saved, demo_todos, demo_notes, rc_qt_saved.right - 50.0f, rc_qt_saved.top + 32.0f);
            if (h_undo.zone != gili::NotchQuickCaptureHitZone::UndoBtn) fail_msg("QuickTodo UndoBtn hit-test mismatch");
            auto h_open = gili::hit_test_notch_quick_capture(dw_factory.get(), rc_qt_saved, qt_saved, demo_todos, demo_notes, rc_qt_saved.right - 50.0f, rc_qt_saved.bottom - 24.0f);
            if (h_open.zone != gili::NotchQuickCaptureHitZone::OpenFullBtn) fail_msg("QuickTodo OpenFullBtn hit-test mismatch");
            auto h_dot = gili::hit_test_notch_quick_capture(dw_factory.get(), rc_qn_dark, qn_in, demo_todos, demo_notes, rc_qn_dark.left + 33.0f, rc_qn_dark.bottom - 28.0f);
            if (h_dot.zone != gili::NotchQuickCaptureHitZone::NoteColorDot || h_dot.id != 0) fail_msg("QuickNote ColorDot hit-test mismatch");

            qdc->BeginDraw();
            qdc->Clear(D2D1::ColorF(0.11f, 0.12f, 0.14f, 1.0f));
            winrt::com_ptr<ID2D1SolidColorBrush> dark_sh, light_sh, bd_d, bd_l;
            qdc->CreateSolidColorBrush(D2D1::ColorF(0.043f, 0.047f, 0.063f, 1.0f), dark_sh.put());
            qdc->CreateSolidColorBrush(D2D1::ColorF(0.965f, 0.969f, 0.976f, 1.0f), light_sh.put());
            qdc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 0.10f), bd_d.put());
            qdc->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0, 0.10f), bd_l.put());

            auto draw_shell = [&](const D2D1_RECT_F& rc, bool light) {
                qdc->FillRoundedRectangle(D2D1::RoundedRect(rc, 26.0f, 26.0f), light ? light_sh.get() : dark_sh.get());
                qdc->DrawRoundedRectangle(D2D1::RoundedRect(rc, 26.0f, 26.0f), light ? bd_l.get() : bd_d.get(), 1.0f);
            };
            draw_shell(rc_qt_dark, false);
            gili::draw_notch_quick_capture(qdc.get(), dw_factory.get(), rc_qt_dark, qt_in, qinter, demo_todos, demo_notes, false, 1.0f);
            draw_shell(rc_qt_light, true);
            gili::draw_notch_quick_capture(qdc.get(), dw_factory.get(), rc_qt_light, qt_in, qinter, demo_todos, demo_notes, true, 1.0f);
            draw_shell(rc_qt_saved, false);
            gili::draw_notch_quick_capture(qdc.get(), dw_factory.get(), rc_qt_saved, qt_saved, qinter, demo_todos, demo_notes, false, 1.0f);
            draw_shell(rc_qn_dark, false);
            gili::draw_notch_quick_capture(qdc.get(), dw_factory.get(), rc_qn_dark, qn_in, qinter, demo_todos, demo_notes, false, 1.0f);
            draw_shell(rc_qn_saved, false);
            gili::draw_notch_quick_capture(qdc.get(), dw_factory.get(), rc_qn_saved, qn_saved, qinter, demo_todos, demo_notes, false, 1.0f);

            if (FAILED(qdc->EndDraw())) {
                fail_msg("Quick Capture D2D offscreen render failed");
            }
            gili::notch_clear_lucide_icon_cache();

            wchar_t qc_out[MAX_PATH]{};
            if (GetEnvironmentVariableW(L"GILI_EXPORT_QUICK_CAPTURE_PREVIEW", qc_out, MAX_PATH) > 0) {
                winrt::com_ptr<IWICStream> stream;
                winrt::com_ptr<IWICBitmapEncoder> enc;
                winrt::com_ptr<IWICBitmapFrameEncode> frame;
                if (SUCCEEDED(wic->CreateStream(stream.put())) && stream
                    && SUCCEEDED(stream->InitializeFromFilename(qc_out, GENERIC_WRITE))
                    && SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, enc.put())) && enc
                    && SUCCEEDED(enc->Initialize(stream.get(), WICBitmapEncoderNoCache))
                    && SUCCEEDED(enc->CreateNewFrame(frame.put(), nullptr)) && frame
                    && SUCCEEDED(frame->Initialize(nullptr))
                    && SUCCEEDED(frame->SetSize(kQw, kQh))) {
                    WICPixelFormatGUID pf = GUID_WICPixelFormat32bppBGRA;
                    frame->SetPixelFormat(&pf);
                    frame->WriteSource(qbmp.get(), nullptr);
                    frame->Commit();
                    enc->Commit();
                }
            }
            std::printf("[PASS] Notch Quick Todo & Quick Note offscreen render & hit-test verified (Dark + Light, Input + Saved)\n");
        }
    }

    // Prayer Tab Redesign offscreen render + hit-test (Dark Main + Light Main + Dark Reminders + Dark Location)
    {
        const UINT kPw = 1408, kPh = 560;
        winrt::com_ptr<IWICBitmap> pbmp;
        winrt::com_ptr<ID2D1RenderTarget> prt;
        D2D1_RENDER_TARGET_PROPERTIES prtp = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_SOFTWARE,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
            96.0f, 96.0f
        );
        if (SUCCEEDED(wic->CreateBitmap(kPw, kPh, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnDemand, pbmp.put()))
            && SUCCEEDED(d2d_factory->CreateWicBitmapRenderTarget(pbmp.get(), prtp, prt.put()))) {
            winrt::com_ptr<ID2D1DeviceContext> pdc = prt.try_as<ID2D1DeviceContext>();
            if (!pdc) fail_msg("Prayer Tab ID2D1DeviceContext query failed");
            pdc->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);

            gili::NotchPrayerState pmain{};
            gili::populate_demo_prayer_state(pmain);
            pmain.completed = { true, true, false, false, false };
            pmain.settings.pre_reminder_enabled = true;
            pmain.settings.pre_reminder_minutes = 5;
            pmain.settings.also_at_adzan = true;

            gili::NotchPrayerState prem = pmain;
            prem.sub_view = gili::NotchPrayerSubView::Reminders;
            gili::NotchPrayerState ploc = pmain;
            ploc.sub_view = gili::NotchPrayerSubView::Location;
            gili::NotchPrayerInteraction pinter{};

            D2D1_RECT_F s_dark = D2D1::RectF(24.0f, 20.0f, 24.0f + 668.0f, 20.0f + 244.0f);
            D2D1_RECT_F s_light = D2D1::RectF(716.0f, 20.0f, 716.0f + 668.0f, 20.0f + 244.0f);
            D2D1_RECT_F s_rem = D2D1::RectF(24.0f, 288.0f, 24.0f + 668.0f, 288.0f + 244.0f);
            D2D1_RECT_F s_loc = D2D1::RectF(716.0f, 288.0f, 716.0f + 668.0f, 288.0f + 244.0f);
            auto to_cr = [](const D2D1_RECT_F& r) {
                return D2D1::RectF(r.left + 12.0f, r.top + 14.0f, r.right - 12.0f, r.bottom - 12.0f);
            };
            D2D1_RECT_F cr_dark = to_cr(s_dark);
            D2D1_RECT_F cr_light = to_cr(s_light);
            D2D1_RECT_F cr_rem = to_cr(s_rem);
            D2D1_RECT_F cr_loc = to_cr(s_loc);

            auto h_rem = gili::hit_test_notch_prayer_panel(cr_dark, pmain, cr_dark.right - 135.0f, cr_dark.top + 18.0f, true);
            if (h_rem.zone != gili::NotchPrayerHitZone::HeaderRemindersPill) fail_msg("Prayer HeaderRemindersPill hit-test mismatch");
            auto h_loc = gili::hit_test_notch_prayer_panel(cr_dark, pmain, cr_dark.left + 140.0f, cr_dark.top + 18.0f, true);
            if (h_loc.zone != gili::NotchPrayerHitZone::HeaderLocationPill) fail_msg("Prayer HeaderLocationPill hit-test mismatch");
            // Tile 0 (Fajr): bottom-right checkmark & top-right bell inside the 5-tile horizontal dock
            auto h_chk = gili::hit_test_notch_prayer_panel(cr_dark, pmain, cr_dark.left + 60.0f, cr_dark.bottom - 24.0f, true);
            if (h_chk.zone != gili::NotchPrayerHitZone::PrayerRowCompleteBtn || h_chk.index != 0) fail_msg("Prayer Tile 0 CompleteBtn hit-test mismatch");
            auto h_bell = gili::hit_test_notch_prayer_panel(cr_dark, pmain, cr_dark.right - 26.0f, cr_dark.top + 154.0f, true);
            if (h_bell.zone != gili::NotchPrayerHitZone::PrayerRowNotifBtn || h_bell.index != 4) fail_msg("Prayer Tile 4 NotifBtn hit-test mismatch");

            pdc->BeginDraw();
            pdc->Clear(D2D1::ColorF(0.10f, 0.11f, 0.13f, 1.0f));
            winrt::com_ptr<ID2D1SolidColorBrush> dsh, lsh, dbd, lbd;
            pdc->CreateSolidColorBrush(D2D1::ColorF(0.039f, 0.043f, 0.055f, 1.0f), dsh.put());
            pdc->CreateSolidColorBrush(D2D1::ColorF(0.965f, 0.969f, 0.976f, 1.0f), lsh.put());
            pdc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 0.10f), dbd.put());
            pdc->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0, 0.10f), lbd.put());

            auto draw_pshell = [&](const D2D1_RECT_F& rc, bool light) {
                pdc->FillRoundedRectangle(D2D1::RoundedRect(rc, 26.0f, 26.0f), light ? lsh.get() : dsh.get());
                pdc->DrawRoundedRectangle(D2D1::RoundedRect(rc, 26.0f, 26.0f), light ? lbd.get() : dbd.get(), 1.0f);
            };
            draw_pshell(s_dark, false);
            gili::draw_notch_prayer_panel(pdc.get(), dw_factory.get(), cr_dark, pmain, pinter, true, false, 1, false, 1.0f, true);
            draw_pshell(s_light, true);
            gili::draw_notch_prayer_panel(pdc.get(), dw_factory.get(), cr_light, pmain, pinter, true, false, 1, true, 1.0f, true);
            draw_pshell(s_rem, false);
            gili::draw_notch_prayer_panel(pdc.get(), dw_factory.get(), cr_rem, prem, pinter, true, false, 0, false, 1.0f, true);
            draw_pshell(s_loc, false);
            gili::draw_notch_prayer_panel(pdc.get(), dw_factory.get(), cr_loc, ploc, pinter, true, false, 0, false, 1.0f, true);

            if (FAILED(pdc->EndDraw())) {
                fail_msg("Prayer Tab D2D offscreen render failed");
            }
            gili::notch_clear_lucide_icon_cache();

            wchar_t p_out[MAX_PATH]{};
            if (GetEnvironmentVariableW(L"GILI_EXPORT_PRAYER_TAB_PREVIEW", p_out, MAX_PATH) > 0) {
                winrt::com_ptr<IWICStream> stream;
                winrt::com_ptr<IWICBitmapEncoder> enc;
                winrt::com_ptr<IWICBitmapFrameEncode> frame;
                if (SUCCEEDED(wic->CreateStream(stream.put())) && stream
                    && SUCCEEDED(stream->InitializeFromFilename(p_out, GENERIC_WRITE))
                    && SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, enc.put())) && enc
                    && SUCCEEDED(enc->Initialize(stream.get(), WICBitmapEncoderNoCache))
                    && SUCCEEDED(enc->CreateNewFrame(frame.put(), nullptr)) && frame
                    && SUCCEEDED(frame->Initialize(nullptr))
                    && SUCCEEDED(frame->SetSize(kPw, kPh))) {
                    WICPixelFormatGUID pf = GUID_WICPixelFormat32bppBGRA;
                    frame->SetPixelFormat(&pf);
                    frame->WriteSource(pbmp.get(), nullptr);
                    frame->Commit();
                    enc->Commit();
                }
            }
            std::printf("[PASS] Notch Prayer Tab offscreen render & hit-test verified (Dark + Light + Reminders + Location)\n");
        }
    }

    renderer.reset();
    gili::clear_ai_brand_logo_cache();
    } // release all COM objects before CoUninitialize
    CoUninitialize();
}

} // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::setvbuf(stderr, nullptr, _IONBF, 0);
    std::printf("[STAGE 1] Layout matrix...\n");
    run_layout_matrix_tests();
    std::printf("[STAGE 2] Direct2D offscreen render...\n");
    run_d2d_offscreen_render_tests();
    std::printf("AUTOTEST SUMMARY: %d errors, %d contrast warnings\n", g_errors, g_warnings);
    return (g_errors == 0) ? 0 : 1;
}
