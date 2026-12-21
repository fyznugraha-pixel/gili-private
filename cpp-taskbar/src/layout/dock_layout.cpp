#include "layout/dock_layout.h"
#include "core/i18n.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace gili {

namespace {

bool is_core_module_enabled(const NavbarConfig& cfg, const char* id) {
    if (cfg.modules.empty()) return true;
    for (const auto& m : cfg.modules) {
        if (m.id == id) return m.enabled;
    }
    return true;
}

float measure_app_slot_span(const NavbarConfig& cfg, float slot_sz, bool is_vertical) {
    if (is_vertical || !cfg.app_labels) {
        return slot_sz;
    }
    return slot_sz + 72.0f;
}

int resolve_fw_zone_index(int group, const std::string& fw_zone, int primary_zone) {
    if (fw_zone == "left") return 0;
    if (fw_zone == "center") return 1;
    if (fw_zone == "right") return 2;
    return (group == 3) ? 2 : primary_zone;
}

float measure_catalog_module_width(
    const std::string& canonical_id,
    bool is_pill,
    float mod_size,
    bool is_vertical,
    const ModuleSnapshot* snap
) {
    if (!is_pill || is_vertical) {
        return mod_size;
    }

    const bool is_dense = mod_size < 40.0f;
    const float scale = is_dense ? 0.98f : 1.04f;
    const auto* theme = find_catalog_module_theme(canonical_id);
    const ModuleVisualKind kind = theme ? theme->visual_kind : ModuleVisualKind::IconText;

    const std::string primary = (snap && !snap->primary_text.empty())
        ? snap->primary_text
        : (theme ? std::string(theme->default_primary) : canonical_id);
    const std::string secondary = (snap && !snap->secondary_text.empty())
        ? snap->secondary_text
        : (theme ? std::string(theme->default_secondary) : std::string());

    const size_t max_chars = std::max(primary.size(), secondary.size());
    const float text_w = static_cast<float>(std::min<size_t>(max_chars, 20)) * (is_dense ? 5.8f : 6.4f);

    // Exact 1:1 pill widths for Batch 1 & Batch 2 modules (matches React IosFancyTrigger content tightly)
    if (canonical_id == "acara_berikutnya") return std::round(std::clamp((text_w + 68.0f) * scale, 128.0f, 174.0f));
    if (canonical_id == "to_do_fokus") return std::round(std::clamp((primary.size() * 6.5f + 72.0f) * scale, 124.0f, 176.0f));
    if (canonical_id == "pomodoro") return std::round(126.0f * scale);
    if (canonical_id == "catat_cepat") return std::round(std::clamp((primary.size() * 6.2f + 56.0f) * scale, 114.0f, 162.0f));
    if (canonical_id == "clipboard") return std::round(std::clamp((primary.size() * 6.5f + 56.0f) * scale, 116.0f, 170.0f));
    if (canonical_id == "water_tracker") return std::round(std::clamp((primary.size() * 7.0f + 50.0f) * scale, 108.0f, 144.0f));
    if (canonical_id == "kalender_mini") return std::round(std::clamp((text_w + 62.0f) * scale, 134.0f, 188.0f));
    if (canonical_id == "streak_kebiasaan") return std::round(112.0f * scale);
    if (canonical_id == "tangkap_layar") return std::round(std::clamp((primary.size() * 6.4f + 46.0f) * scale, 102.0f, 140.0f));
    if (canonical_id == "peluncur_cepat") return std::round(std::clamp((primary.size() * 6.4f + 94.0f) * scale, 134.0f, 174.0f));
    if (canonical_id == "hitung_mundur") return std::round(128.0f * scale);
    if (canonical_id == "kalkulator_konverter") return std::round(std::clamp((primary.size() * 8.4f + 56.0f) * scale, 106.0f, 152.0f));
    if (canonical_id == "waktu_layar") return std::round(118.0f * scale);
    if (canonical_id == "jadwal_kelas") return std::round(std::clamp((text_w + 46.0f) * scale, 128.0f, 174.0f));
    if (canonical_id == "text_snippet") return std::round(std::clamp((primary.size() * 6.5f + 58.0f) * scale, 116.0f, 154.0f));
    if (canonical_id == "drop_zone_mini") return std::round(std::clamp((primary.size() * 6.4f + 86.0f) * scale, 138.0f, 172.0f));
    if (canonical_id == "pantau_sistem") return std::round(126.0f * scale);
    if (canonical_id == "jaringan") return std::round(132.0f * scale);
    if (canonical_id == "baterai_daya") return std::round(118.0f * scale);
    if (canonical_id == "output_audio") return std::round(std::clamp((primary.size() * 6.4f + 68.0f) * scale, 116.0f, 156.0f));
    if (canonical_id == "desktop_virtual") return std::round(94.0f * scale);
    if (canonical_id == "mode_fokus") return std::round(std::clamp((primary.size() * 6.5f + 82.0f) * scale, 116.0f, 152.0f));
    if (canonical_id == "gpu_suhu") return std::round(122.0f * scale);
    if (canonical_id == "penyimpanan") return std::round(124.0f * scale);
    if (canonical_id == "privasi_kamera_mic") return std::round(128.0f * scale);
    if (canonical_id == "mixer_suara") return std::round(112.0f * scale);
    if (canonical_id == "baterai_perangkat") return std::round(108.0f * scale);
    if (canonical_id == "hotspot_vpn") return std::round(124.0f * scale);
    if (canonical_id == "sedang_diputar") return std::round(176.0f * scale);
    if (canonical_id == "cuaca") return std::round(116.0f * scale);
    if (canonical_id == "jam_dunia") return std::round(126.0f * scale);
    if (canonical_id == "visualizer") return std::round(102.0f * scale);
    if (canonical_id == "kontrol_media") return std::round(98.0f * scale);
    if (canonical_id == "kutipan_harian") return std::round(std::clamp((primary.size() * 6.2f + 34.0f) * scale, 120.0f, 162.0f));
    if (canonical_id == "suara_ambient") return std::round(118.0f * scale);
    if (canonical_id == "progres_hari") return std::round(120.0f * scale);
    if (canonical_id == "waktu_sholat") return std::round(154.0f * scale);
    if (canonical_id == "kualitas_udara") return std::round(120.0f * scale);
    if (canonical_id == "check_in_mood") return std::round(std::clamp((primary.size() * 6.6f + 50.0f) * scale, 96.0f, 134.0f));
    if (canonical_id == "istirahat_mata") return std::round(128.0f * scale);
    if (canonical_id == "kuota_ai") {
        // Single-column stacked layout: [official logo] [progress bar] [%]
        return std::round(108.0f * scale);
    }

    float w = 112.0f;
    switch (kind) {
        case ModuleVisualKind::AudioSpectrum:
            w = is_dense ? 92.0f : 108.0f;
            break;
        case ModuleVisualKind::MediaControls:
            w = is_dense ? 84.0f : 96.0f;
            break;
        case ModuleVisualKind::AreaSparkline:
            w = std::clamp(std::max(114.0f, text_w + 54.0f) * scale, 98.0f, 152.0f);
            break;
        case ModuleVisualKind::MediaNowPlaying:
            w = std::clamp((text_w + 78.0f) * scale, 124.0f, 186.0f);
            break;
        case ModuleVisualKind::TogglePill:
            w = std::clamp((text_w + 72.0f) * scale, 112.0f, 162.0f);
            break;
        case ModuleVisualKind::DesktopPager:
            w = std::clamp((text_w + 68.0f) * scale, 108.0f, 154.0f);
            break;
        case ModuleVisualKind::RingGauge:
            w = std::clamp((text_w + 54.0f) * scale, 96.0f, 152.0f);
            break;
        case ModuleVisualKind::VolumeBars:
        case ModuleVisualKind::PrivacyIndicator:
            w = std::clamp((text_w + 54.0f) * scale, 102.0f, 156.0f);
            break;
        case ModuleVisualKind::IconText:
        default: {
            float badge_extra = (snap && !snap->badge_text.empty()) ? 24.0f : 0.0f;
            w = std::clamp((text_w + 42.0f + badge_extra) * scale, 92.0f, 174.0f);
            break;
        }
    }
    return std::round(w);
}

struct RawEntry {
    DockElementKind kind = DockElementKind::None;
    std::string id;
    float main_span = 40.0f;
    float cross_span = 40.0f;
    int app_index = -1;
    int module_slot_index = -1;
    bool module_is_pill = false;
    std::string tooltip;
    bool is_active = false;
    int group = 2;
    std::string fw_zone;
};

int normalize_dock_group(int g) {
    return (g == 1 || g == 3) ? g : 2;
}

bool needs_group_separator(const RawEntry& prev, const RawEntry& cur, const NavbarConfig& cfg) {
    if (cfg.group_separator_style == GroupSeparatorStyle::None) return false;
    return normalize_dock_group(prev.group) != normalize_dock_group(cur.group);
}

float resolve_pair_gap(const RawEntry& prev, const RawEntry& cur, const NavbarConfig& cfg) {
    const float base_gap = cfg.base_gap_px();
    const float mod_gap = std::clamp(cfg.module_gap, 0.0f, 24.0f);
    const float mod_apps_gap = std::clamp(cfg.module_apps_gap, 0.0f, 32.0f);

    float gap = base_gap;
    bool prev_is_sys = (prev.kind == DockElementKind::WifiButton || prev.kind == DockElementKind::VolumeButton);
    bool cur_is_sys = (cur.kind == DockElementKind::VolumeButton || cur.kind == DockElementKind::BatteryButton);
    if (prev_is_sys && cur_is_sys) {
        gap = 2.0f;
    } else if ((prev.kind == DockElementKind::NotificationsButton && cur.kind == DockElementKind::ClockDateButton)
        || (prev.kind == DockElementKind::ClockDateButton && cur.kind == DockElementKind::NotificationsButton)) {
        gap = 2.0f;
    } else {
        const bool prev_is_mod = (prev.kind == DockElementKind::CatalogModule);
        const bool cur_is_mod = (cur.kind == DockElementKind::CatalogModule);
        if (prev_is_mod && cur_is_mod) gap = mod_gap;
        else if (prev_is_mod || cur_is_mod) gap = mod_apps_gap;
    }

    if (needs_group_separator(prev, cur, cfg)) {
        const float sep_extra = (cfg.group_separator_style == GroupSeparatorStyle::Dot) ? 10.0f : 12.0f;
        gap = std::max(sep_extra, gap + sep_extra);
    }
    return gap;
}

} // namespace

AppMagnifyTransform compute_app_magnification(
    int app_index,
    int hovered_app_index,
    bool magnify_enabled,
    DockPosition pos
) {
    AppMagnifyTransform t{};
    if (hovered_app_index < 0 || app_index < 0) return t;

    const int dist = std::abs(app_index - hovered_app_index);
    const bool is_vertical = (pos == DockPosition::Left || pos == DockPosition::Right);

    if (!magnify_enabled) {
        if (dist == 0) {
            t.scale = 1.12f;
            if (pos == DockPosition::Bottom) t.offset_y = -2.2f;
            else if (pos == DockPosition::Top) t.offset_y = 2.0f;
            else if (pos == DockPosition::Left) t.offset_x = 2.0f;
            else t.offset_x = -2.0f;
        }
        return t;
    }

    if (is_vertical) {
        const float dir = (pos == DockPosition::Left) ? 1.0f : -1.0f;
        if (dist == 0) {
            t.scale = 1.40f;
            t.offset_x = dir * 6.0f;
        } else if (dist == 1) {
            t.scale = 1.20f;
            t.offset_x = dir * 2.8f;
        } else if (dist == 2) {
            t.scale = 1.07f;
            t.offset_x = dir * 0.9f;
        }
        return t;
    }

    const float dir = (pos == DockPosition::Top) ? 1.0f : -1.0f;
    if (dist == 0) {
        t.scale = 1.42f;
        t.offset_y = dir * 6.5f;
    } else if (dist == 1) {
        t.scale = 1.20f;
        t.offset_y = dir * 3.0f;
    } else if (dist == 2) {
        t.scale = 1.07f;
        t.offset_y = dir * 1.0f;
    }
    return t;
}

AppMagnifyTransform compute_app_magnification_continuous(
    const RectF& slot_rect_css,
    float cursor_main_css,
    bool magnify_enabled,
    DockPosition pos
) {
    AppMagnifyTransform t{};
    const bool is_vertical = (pos == DockPosition::Left || pos == DockPosition::Right);
    const float slot_main = is_vertical ? slot_rect_css.height : slot_rect_css.width;
    const float slot_center = is_vertical
        ? (slot_rect_css.y + slot_rect_css.height * 0.5f)
        : (slot_rect_css.x + slot_rect_css.width * 0.5f);
    const float pitch = std::max(28.0f, slot_main + 4.0f);
    const float norm_dist = std::abs(cursor_main_css - slot_center) / pitch;

    if (!magnify_enabled) {
        if (norm_dist < 0.65f) {
            float c = std::cos(1.5707963f * (norm_dist / 0.65f));
            float w = c * c;
            t.scale = 1.0f + 0.12f * w;
            if (pos == DockPosition::Bottom) t.offset_y = -2.2f * w;
            else if (pos == DockPosition::Top) t.offset_y = 2.0f * w;
            else if (pos == DockPosition::Left) t.offset_x = 2.0f * w;
            else t.offset_x = -2.0f * w;
        }
        return t;
    }

    // Smooth raised-cosine^3 bell wave: zero lateral kicking, zero boundary snapping
    constexpr float kWaveRadiusSlots = 2.35f;
    if (norm_dist >= kWaveRadiusSlots) return t;

    float c = std::cos(1.5707963f * (norm_dist / kWaveRadiusSlots));
    float w = c * c * c;
    if (is_vertical) {
        const float dir = (pos == DockPosition::Left) ? 1.0f : -1.0f;
        t.scale = 1.0f + 0.40f * w;
        t.offset_x = dir * (6.0f * w);
    } else {
        const float dir = (pos == DockPosition::Top) ? 1.0f : -1.0f;
        t.scale = 1.0f + 0.42f * w;
        t.offset_y = dir * (6.5f * w);
    }
    return t;
}

DockLayoutResult compute_dock_layout(
    const NavbarConfig& cfg,
    const std::vector<DockAppItem>& apps,
    const SystemTrayTelemetry& telemetry,
    float monitor_w_css,
    float monitor_h_css,
    const std::unordered_map<std::string, ModuleSnapshot>* module_snapshots
) {
    DockLayoutResult res{};
    const bool is_vert = cfg.is_vertical();
    const float thickness = std::clamp(cfg.taskbar_height, 36.0f, 64.0f);
    const float slot_sz = std::max(24.0f, thickness - 6.0f);
    const float mod_sz = std::max(28.0f, thickness - 6.0f);
    const float pad = (cfg.shape == DockShape::Anchored) ? 10.0f : 14.0f;

    const bool show_pinned = is_core_module_enabled(cfg, "pinnedApps");
    const bool show_running = is_core_module_enabled(cfg, "runningApps");

    std::vector<RawEntry> entries;
    entries.reserve(apps.size() + cfg.modules.size() + 10);

    auto append_apps_entries = [&](int grp, const std::string& fwz, int slot_idx) {
        if (!show_pinned && !show_running) return;
        for (int i = 0; i < static_cast<int>(apps.size()); ++i) {
            const auto& app = apps[static_cast<size_t>(i)];
            if (app.is_pinned && !show_pinned && !app.is_running) continue;
            if (!app.is_pinned && !show_running) continue;
            float span = measure_app_slot_span(cfg, slot_sz, is_vert);
            std::string tip = app.name;
            if (!app.windows.empty() && !app.windows[0].title.empty()) {
                tip = app.windows[0].title;
            }
            entries.push_back({ DockElementKind::AppSlot, app.id, span, slot_sz, i, slot_idx, false, std::move(tip), app.is_active, grp, fwz });
        }
    };

    auto search_btn_main_span = [&]() -> float {
        if (is_vert) return slot_sz;
        switch (cfg.search_button_style) {
            case SearchButtonStyle::Spotlight: return 164.0f;
            case SearchButtonStyle::Pill:      return 136.0f;
            case SearchButtonStyle::Circle:
            case SearchButtonStyle::Icon:
            default:                           return slot_sz;
        }
    };

    auto append_builtin_slot = [&](const std::string& id, int grp, const std::string& fwz, int slot_idx, bool& apps_emitted) {
        if (id == "start") {
            entries.push_back({ DockElementKind::StartButton, "start", slot_sz, slot_sz, -1, slot_idx, false, tr("Mulai", "Start"), false, grp, fwz });
        } else if (id == "search") {
            entries.push_back({ DockElementKind::SearchButton, "search", search_btn_main_span(), slot_sz, -1, slot_idx, false, tr("Cari", "Search"), false, grp, fwz });
        } else if (id == "startSearch") {
            entries.push_back({ DockElementKind::StartButton, "start", slot_sz, slot_sz, -1, slot_idx, false, tr("Mulai", "Start"), false, grp, fwz });
            entries.push_back({ DockElementKind::SearchButton, "search", search_btn_main_span(), slot_sz, -1, slot_idx, false, tr("Cari", "Search"), false, grp, fwz });
        } else if (id == "pinnedApps" || id == "runningApps") {
            if (!apps_emitted) {
                apps_emitted = true;
                append_apps_entries(grp, fwz, slot_idx);
            }
        } else if (id == "hiddenTray") {
            entries.push_back({ DockElementKind::HiddenTrayButton, "hiddenTray", 28.0f, slot_sz, -1, slot_idx, false, tr("Ikon tersembunyi", "Hidden icons"), false, grp, fwz });
        } else if (id == "systemIcons") {
            entries.push_back({ DockElementKind::WifiButton, "wifi", 24.0f, slot_sz, -1, slot_idx, false, tr("Pengaturan Cepat", "Quick Settings"), false, grp, fwz });
            entries.push_back({ DockElementKind::VolumeButton, "volume", 24.0f, slot_sz, -1, slot_idx, false, "Volume", false, grp, fwz });
            float bat_main = is_vert ? (telemetry.battery_present ? 34.0f : 28.0f) : (telemetry.battery_present ? 58.0f : 44.0f);
            entries.push_back({ DockElementKind::BatteryButton, "battery", bat_main, slot_sz, -1, slot_idx, false, tr("Daya & Baterai", "Power & Battery"), false, grp, fwz });
        } else if (id == "notifications") {
            entries.push_back({ DockElementKind::NotificationsButton, "notifications", 28.0f, slot_sz, -1, slot_idx, false, tr("Notifikasi", "Notifications"), telemetry.unread_notifs > 0, grp, fwz });
        } else if (id == "clockDate") {
            float clk_main = 38.0f;
            if (!is_vert) {
                switch (cfg.clock_style) {
                    case ClockDisplayStyle::Inline:
                        clk_main = cfg.clock_24h ? 104.0f : 122.0f;
                        break;
                    case ClockDisplayStyle::ClockOnly:
                        clk_main = cfg.clock_24h ? 52.0f : 68.0f;
                        break;
                    case ClockDisplayStyle::Pill:
                        clk_main = cfg.clock_24h ? 76.0f : 88.0f;
                        break;
                    case ClockDisplayStyle::AnalogDigital:
                        clk_main = cfg.clock_24h ? 74.0f : 92.0f;
                        break;
                    case ClockDisplayStyle::WithSeconds:
                        clk_main = cfg.clock_24h ? 74.0f : 94.0f;
                        break;
                    case ClockDisplayStyle::SplitBadge:
                        clk_main = cfg.clock_24h ? 82.0f : 98.0f;
                        break;
                    case ClockDisplayStyle::AnalogOnly:
                        clk_main = 36.0f;
                        break;
                    case ClockDisplayStyle::FlipTiles:
                        clk_main = cfg.clock_24h ? 66.0f : 84.0f;
                        break;
                    case ClockDisplayStyle::DayPill:
                        clk_main = cfg.clock_24h ? 86.0f : 102.0f;
                        break;
                    case ClockDisplayStyle::Editorial:
                        clk_main = cfg.clock_24h ? 76.0f : 92.0f;
                        break;
                    case ClockDisplayStyle::MonoCode:
                        clk_main = cfg.clock_24h ? 82.0f : 100.0f;
                        break;
                    case ClockDisplayStyle::Stacked:
                    default:
                        clk_main = cfg.clock_24h ? 62.0f : 74.0f;
                        break;
                }
            }
            entries.push_back({ DockElementKind::ClockDateButton, "clockDate", clk_main, slot_sz, -1, slot_idx, false, tr("Jam & Kalender", "Clock & Calendar"), false, grp, fwz });
        }
    };

    bool apps_emitted = false;
    if (cfg.modules.empty()) {
        append_builtin_slot("start", 1, "", 0, apps_emitted);
        append_builtin_slot("search", 1, "", 1, apps_emitted);
        append_builtin_slot("pinnedApps", 2, "", 2, apps_emitted);
        append_builtin_slot("hiddenTray", 3, "", 4, apps_emitted);
        append_builtin_slot("systemIcons", 3, "", 5, apps_emitted);
        append_builtin_slot("notifications", 3, "", 6, apps_emitted);
        append_builtin_slot("clockDate", 3, "", 7, apps_emitted);
    } else {
        // Respect group ordering (1 -> 2 -> 3) in non-FullWidth mode, and exact fwZone in FullWidth mode
        auto emit_slot = [&](int slot_idx) {
            const auto& m = cfg.modules[static_cast<size_t>(slot_idx)];
            if (!m.enabled) return;
            if (is_builtin_dock_module_id(m.id)) {
                append_builtin_slot(m.id, m.group, m.fw_zone, slot_idx, apps_emitted);
                return;
            }
            const std::string cid = canonicalize_catalog_module_id(m.id);
            const ModuleSnapshot* snap = nullptr;
            if (module_snapshots) {
                auto it = module_snapshots->find(cid);
                if (it != module_snapshots->end()) snap = &it->second;
            }
            const auto* theme = find_catalog_module_theme(cid);
            const bool is_pill = (!is_vert && m.view == "full");
            const float main_span = measure_catalog_module_width(cid, is_pill, mod_sz, is_vert, snap);
            std::string tip;
            if (snap && !snap->tooltip.empty() && cid != "pomodoro") {
                tip = tr_live_text(snap->tooltip);
                if (theme && !is_id_ui() && tip.rfind(theme->name, 0) == 0) {
                    tip.replace(0, std::strlen(theme->name), theme->name_en);
                } else if (theme && is_id_ui() && tip.rfind(theme->name_en, 0) == 0) {
                    tip.replace(0, std::strlen(theme->name_en), theme->name);
                }
            } else if (theme) {
                tip = localized_catalog_module_name(*theme);
                if (cid == "pomodoro" && snap && !snap->primary_text.empty()) {
                    tip += ": " + snap->primary_text;
                }
            } else {
                tip = cid;
            }
            bool active = snap ? snap->active : false;
            entries.push_back({
                DockElementKind::CatalogModule,
                cid,
                main_span,
                mod_sz,
                -1,
                slot_idx,
                is_pill,
                std::move(tip),
                active,
                m.group,
                m.fw_zone
            });
        };

        if (cfg.shape == DockShape::FullWidth) {
            for (int i = 0; i < static_cast<int>(cfg.modules.size()); ++i) {
                emit_slot(i);
            }
        } else {
            for (int target_grp = 1; target_grp <= 3; ++target_grp) {
                for (int i = 0; i < static_cast<int>(cfg.modules.size()); ++i) {
                    int g = cfg.modules[static_cast<size_t>(i)].group;
                    int norm_g = (g == 1 || g == 3) ? g : 2;
                    if (norm_g == target_grp) {
                        emit_slot(i);
                    }
                }
            }
        }
    }

    auto measure_zone_span = [&](const std::vector<size_t>& idxs) -> float {
        if (idxs.empty()) return 0.0f;
        float sum = 0.0f;
        for (size_t k = 0; k < idxs.size(); ++k) {
            if (k > 0) {
                sum += resolve_pair_gap(entries[idxs[k - 1]], entries[idxs[k]], cfg);
            }
            sum += entries[idxs[k]].main_span;
        }
        return sum;
    };

    if (cfg.shape == DockShape::FullWidth) {
        res.body_w_css = is_vert ? thickness : std::max(320.0f, monitor_w_css);
        res.body_h_css = is_vert ? std::max(320.0f, monitor_h_css) : thickness;
        const float total_main = is_vert ? res.body_h_css : res.body_w_css;

        int primary_zone = (cfg.full_width_align == FullWidthAlign::Left) ? 0
            : (cfg.full_width_align == FullWidthAlign::Right ? 2 : 1);
        std::vector<size_t> zones[3];
        for (size_t i = 0; i < entries.size(); ++i) {
            int z = resolve_fw_zone_index(entries[i].group, entries[i].fw_zone, primary_zone);
            zones[z].push_back(i);
        }

        float z_spans[3] = { measure_zone_span(zones[0]), measure_zone_span(zones[1]), measure_zone_span(zones[2]) };
        float avail = std::max(100.0f, total_main - pad * 2.0f);
        float needed = z_spans[0] + z_spans[1] + z_spans[2] + 24.0f;
        res.content_scale = (needed > avail) ? std::max(0.42f, avail / needed) : 1.0f;

        auto place_zone = [&](int z, float start_main, float max_end_main = 1e9f) {
            float cursor = start_main;
            for (size_t k = 0; k < zones[z].size(); ++k) {
                const auto& e = entries[zones[z][k]];
                if (k > 0) {
                    const auto& prev_e = entries[zones[z][k - 1]];
                    float gap_scaled = resolve_pair_gap(prev_e, e, cfg) * res.content_scale;
                    if (needs_group_separator(prev_e, e, cfg) && cursor + gap_scaled < max_end_main) {
                        res.group_separator_positions.push_back(cursor + gap_scaled * 0.5f);
                    }
                    cursor += gap_scaled;
                }
                float w = (is_vert ? e.cross_span : e.main_span) * res.content_scale;
                float h = (is_vert ? e.main_span : e.cross_span) * res.content_scale;
                float x = is_vert ? (res.body_w_css - w) * 0.5f : cursor;
                float y = is_vert ? cursor : (res.body_h_css - h) * 0.5f;
                if (cursor + e.main_span * res.content_scale <= max_end_main + 0.5f) {
                    res.items.push_back({ e.kind, e.id, RectF{ x, y, w, h }, e.app_index, e.module_slot_index, e.module_is_pill, e.tooltip, e.is_active, z });
                }
                cursor += e.main_span * res.content_scale;
            }
        };

        if (!zones[0].empty()) place_zone(0, pad);
        if (!zones[1].empty()) {
            float span1 = z_spans[1] * res.content_scale;
            float left_end = zones[0].empty() ? pad : (pad + z_spans[0] * res.content_scale + 10.0f);
            float right_start = zones[2].empty() ? (total_main - pad) : std::max(left_end, total_main - pad - z_spans[2] * res.content_scale - 10.0f);
            float centered = (total_main - span1) * 0.5f;
            float clamped = std::clamp(centered, left_end, std::max(left_end, right_start - span1));
            place_zone(1, clamped, right_start);
        }
        if (!zones[2].empty()) {
            float span2 = z_spans[2] * res.content_scale;
            place_zone(2, std::max(pad, total_main - pad - span2));
        }
    } else {
        float raw_main = pad * 2.0f;
        for (size_t i = 0; i < entries.size(); ++i) {
            if (i > 0) {
                raw_main += resolve_pair_gap(entries[i - 1], entries[i], cfg);
            }
            raw_main += entries[i].main_span;
        }

        const float max_main = std::max(240.0f, (is_vert ? monitor_h_css : monitor_w_css) - 48.0f);
        res.content_scale = (raw_main > max_main) ? std::max(0.45f, max_main / raw_main) : 1.0f;
        const float final_main = std::min(max_main, std::max(180.0f, std::round(raw_main * res.content_scale)));

        res.body_w_css = is_vert ? thickness : final_main;
        res.body_h_css = is_vert ? final_main : thickness;

        float cursor = pad * res.content_scale;
        for (size_t i = 0; i < entries.size(); ++i) {
            const auto& e = entries[i];
            if (i > 0) {
                const auto& prev_e = entries[i - 1];
                float gap_scaled = resolve_pair_gap(prev_e, e, cfg) * res.content_scale;
                if (needs_group_separator(prev_e, e, cfg) && cursor + gap_scaled < final_main) {
                    res.group_separator_positions.push_back(cursor + gap_scaled * 0.5f);
                }
                cursor += gap_scaled;
            }
            float w = (is_vert ? e.cross_span : e.main_span) * res.content_scale;
            float h = (is_vert ? e.main_span : e.cross_span) * res.content_scale;
            float x = is_vert ? (res.body_w_css - w) * 0.5f : cursor;
            float y = is_vert ? cursor : (res.body_h_css - h) * 0.5f;
            if (cursor + e.main_span * res.content_scale <= final_main + 0.5f) {
                res.items.push_back({ e.kind, e.id, RectF{ x, y, w, h }, e.app_index, e.module_slot_index, e.module_is_pill, e.tooltip, e.is_active, 1 });
            }
            cursor += e.main_span * res.content_scale;
        }
    }

    // Compute grouped Control Center pill bounds around Wi-Fi + Volume + Battery
    bool has_cc = false;
    float cc_l = 1e9f, cc_t = 1e9f, cc_r = -1e9f, cc_b = -1e9f;
    for (const auto& it : res.items) {
        if (it.kind == DockElementKind::WifiButton
            || it.kind == DockElementKind::VolumeButton
            || it.kind == DockElementKind::BatteryButton) {
            has_cc = true;
            cc_l = std::min(cc_l, it.rect_css.x);
            cc_t = std::min(cc_t, it.rect_css.y);
            cc_r = std::max(cc_r, it.rect_css.x + it.rect_css.width);
            cc_b = std::max(cc_b, it.rect_css.y + it.rect_css.height);
        }
    }
    if (has_cc) {
        if (is_vert) {
            res.control_center_pill_rect = RectF{ cc_l + 2.0f, cc_t - 3.0f, std::max(20.0f, (cc_r - cc_l) - 4.0f), (cc_b - cc_t) + 6.0f };
        } else {
            res.control_center_pill_rect = RectF{ cc_l - 3.0f, cc_t + 2.0f, (cc_r - cc_l) + 6.0f, std::max(20.0f, (cc_b - cc_t) - 4.0f) };
        }
    }

    return res;
}

int hit_test_dock_items(const std::vector<DockHitItem>& items, float x_css, float y_css, float cross_bridge_css) {
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        const auto& r = items[static_cast<size_t>(i)].rect_css;
        if (x_css >= r.x && x_css <= r.x + r.width && y_css >= r.y && y_css <= r.y + r.height) {
            return i;
        }
    }
    // Bridge thin inter-item gaps and top/bottom padding so sliding across icons never drops hover to -1
    int best_idx = -1;
    float best_d2 = 1e9f;
    const float bridge_y = std::max(8.0f, cross_bridge_css);
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        const auto& r = items[static_cast<size_t>(i)].rect_css;
        float dx = 0.0f;
        if (x_css < r.x) dx = r.x - x_css;
        else if (x_css > r.x + r.width) dx = x_css - (r.x + r.width);

        float dy = 0.0f;
        if (y_css < r.y) dy = r.y - y_css;
        else if (y_css > r.y + r.height) dy = y_css - (r.y + r.height);

        if (dx <= bridge_y && dy <= bridge_y) {
            float d2 = dx * dx + dy * dy;
            if (d2 < best_d2) {
                best_d2 = d2;
                best_idx = i;
            }
        }
    }
    return best_idx;
}

} // namespace gili
