#include "flyouts/flyout_window.h"

#include <algorithm>

namespace gili {

void NativeFlyoutWindow::apply_flyout_data_json(const std::string& target_str, const JsonValue& data) {
    if (!data.is_object()) return;
    FlyoutTarget ft = parse_flyout_target(target_str, nullptr);

    if (ft == FlyoutTarget::Tray) {
        TrayFlyoutState st{};
        st.is_loading = false;
        st.load_error = false;
        st.feedback_text = data.get_string("feedback", "");
        st.feedback_is_error = data.get_bool("feedbackIsError", false);
        if (const auto* arr = data.get("items"); arr && arr->is_array()) {
            for (const auto& item : arr->as_array()) {
                if (!item.is_object()) continue;
                TrayItemData t{};
                t.pid = static_cast<uint32_t>(item.get_number("pid", 0.0));
                t.hwnd = static_cast<int64_t>(item.get_number("hwnd", 0.0));
                t.name = item.get_string("name", "");
                t.process_name = item.get_string("process_name", "");
                t.exe_path = item.get_string("exe_path", "");
                t.tray_item_id = item.get_string("tray_item_id", "");
                t.tooltip = item.get_string("tooltip", t.name);
                t.icon_base64 = item.get_string("icon", item.get_string("icon_base64", ""));
                t.is_system_tray = item.get_bool("is_system_tray", false);
                t.is_background_tray = item.get_bool("is_background_tray", false);
                t.is_minimized = item.get_bool("is_minimized", false);
                t.can_close = item.get_bool("can_close", false);
                if (!t.name.empty()) st.items.push_back(std::move(t));
            }
        }
        set_tray_state(std::move(st));
        return;
    }

    if (ft == FlyoutTarget::Volume) {
        VolumeFlyoutState st = volume_state_;
        st.master_volume = std::clamp(static_cast<float>(data.get_number("masterVolume", st.master_volume)), 0.0f, 1.0f);
        st.master_muted = data.get_bool("masterMuted", st.master_muted);
        st.mic_volume = std::clamp(static_cast<float>(data.get_number("micVolume", st.mic_volume)), 0.0f, 1.0f);
        st.mic_muted = data.get_bool("micMuted", st.mic_muted);
        if (const auto* arr = data.get("endpoints"); arr && arr->is_array()) {
            st.endpoints.clear();
            for (const auto& ep : arr->as_array()) {
                if (!ep.is_object()) continue;
                st.endpoints.push_back({
                    ep.get_string("id", ""),
                    ep.get_string("name", "Audio Output"),
                    ep.get_string("desc", ""),
                    ep.get_string("device_type", "speaker"),
                    ep.get_bool("is_default", false),
                });
            }
        }
        if (const auto* arr = data.get("inputEndpoints"); arr && arr->is_array()) {
            st.input_endpoints.clear();
            for (const auto& ep : arr->as_array()) {
                if (!ep.is_object()) continue;
                st.input_endpoints.push_back({
                    ep.get_string("id", ""),
                    ep.get_string("name", "Microphone"),
                    ep.get_string("desc", ""),
                    ep.get_string("device_type", "microphone"),
                    ep.get_bool("is_default", false),
                });
            }
        }
        if (const auto* sp = data.get("spatial"); sp && sp->is_object()) {
            st.spatial.format_name = sp->get_string("format_name", "Windows Sonic");
            st.spatial.is_enabled = sp->get_bool("is_enabled", false);
            st.spatial.supported = sp->get_bool("supported", true);
        }
        if (const auto* arr = data.get("sessions"); arr && arr->is_array()) {
            st.sessions.clear();
            auto resolve_exe_by_pid = [](uint32_t pid) -> std::string {
                if (pid == 0) return {};
                HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
                if (!hp) return {};
                wchar_t buf[MAX_PATH * 2]{};
                DWORD len = MAX_PATH * 2;
                std::string out;
                if (QueryFullProcessImageNameW(hp, 0, buf, &len) && len > 0) {
                    int needed = WideCharToMultiByte(CP_UTF8, 0, buf, static_cast<int>(len), nullptr, 0, nullptr, nullptr);
                    if (needed > 0) {
                        out.resize(static_cast<size_t>(needed));
                        WideCharToMultiByte(CP_UTF8, 0, buf, static_cast<int>(len), out.data(), needed, nullptr, nullptr);
                    }
                }
                CloseHandle(hp);
                return out;
            };
            for (const auto& s : arr->as_array()) {
                if (!s.is_object()) continue;
                uint32_t pid = static_cast<uint32_t>(s.get_number("pid", 0.0));
                std::string raw_name = s.get_string("name", "");
                std::string disp = s.get_string("display_name", raw_name);
                std::string exe_p = s.get_string("exe_path", "");
                if (exe_p.empty() && pid != 0) {
                    exe_p = resolve_exe_by_pid(pid);
                }
                // Clean ugly Windows resource strings & .exe suffixes
                bool is_sys = (disp.find("AudioSrv") != std::string::npos || raw_name.find("AudioSrv") != std::string::npos || pid == 0);
                if (is_sys) {
                    disp = "System Sounds";
                    if (exe_p.empty()) exe_p = "C:\\Windows\\System32\\SndVol.exe";
                } else {
                    if (disp.size() > 4) {
                        std::string tail = disp.substr(disp.size() - 4);
                        for (char& c : tail) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                        if (tail == ".exe") disp.erase(disp.size() - 4);
                    }
                }
                AudioSessionData entry{
                    pid,
                    raw_name,
                    disp,
                    exe_p,
                    std::clamp(static_cast<float>(s.get_number("volume", 1.0)), 0.0f, 1.0f),
                    s.get_bool("muted", false),
                };
                std::string key = disp;
                for (char& c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                auto dup = std::find_if(st.sessions.begin(), st.sessions.end(), [&](const AudioSessionData& ex) {
                    std::string ek = ex.display_name;
                    for (char& c : ek) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                    return ek == key;
                });
                if (dup == st.sessions.end()) {
                    st.sessions.push_back(std::move(entry));
                } else if (dup->muted && !entry.muted) {
                    *dup = std::move(entry);
                }
            }
            // Put real user apps (Spotify, Chrome, Discord, etc.) before System Sounds
            std::stable_sort(st.sessions.begin(), st.sessions.end(), [](const AudioSessionData& a, const AudioSessionData& b) {
                bool a_sys = (a.display_name == "System Sounds" || a.pid == 0);
                bool b_sys = (b.display_name == "System Sounds" || b.pid == 0);
                if (a_sys != b_sys) return !a_sys;
                return false;
            });
        }
        set_volume_state(std::move(st));
        return;
    }

    if (ft == FlyoutTarget::QuickSettings) {
        QuickSettingsFlyoutState st = qs_state_;
        st.wifi_enabled = data.get_bool("wifiEnabled", st.wifi_enabled);
        st.wifi_ssid = data.get_string("wifiSsid", st.wifi_ssid);
        st.bt_enabled = data.get_bool("btEnabled", st.bt_enabled);
        st.bt_connected_name = data.get_string("btConnectedName", st.bt_connected_name);
        st.airplane_mode = data.get_bool("airplaneMode", st.airplane_mode);
        st.battery_saver = data.get_bool("batterySaver", st.battery_saver);
        st.night_light = data.get_bool("nightLight", st.night_light);
        st.hotspot_enabled = data.get_bool("hotspotEnabled", st.hotspot_enabled);
        st.dnd_enabled = data.get_bool("dndEnabled", data.get_bool("dndActive", st.dnd_enabled));
        st.accessibility_active_count = std::clamp(
            static_cast<int>(data.get_number("accessibilityActiveCount", st.accessibility_active_count)), 0, 16
        );
        st.a11y_magnifier = data.get_bool("a11yMagnifier", st.a11y_magnifier);
        st.a11y_color_filter = data.get_bool("a11yColorFilter", st.a11y_color_filter);
        st.a11y_narrator = data.get_bool("a11yNarrator", st.a11y_narrator);
        st.a11y_mono_audio = data.get_bool("a11yMonoAudio", st.a11y_mono_audio);
        st.a11y_live_captions = data.get_bool("a11yLiveCaptions", st.a11y_live_captions);
        if (const auto* hm = data.get("hasMedia"); hm && hm->is_bool()) {
            st.has_media = hm->as_bool();
            st.media_playing = data.get_bool("mediaPlaying", st.media_playing);
            st.media_title = data.get_string("mediaTitle", "");
            st.media_artist = data.get_string("mediaArtist", "");
            st.media_progress = std::clamp(static_cast<float>(data.get_number("mediaProgress", 0.0)), 0.0f, 1.0f);
        }
        st.brightness_pct = std::clamp(static_cast<int>(data.get_number("brightness", st.brightness_pct)), 0, 100);
        st.master_volume = std::clamp(static_cast<float>(data.get_number("masterVolume", st.master_volume)), 0.0f, 1.0f);
        st.master_muted = data.get_bool("masterMuted", st.master_muted);
        st.battery_pct = std::clamp(static_cast<int>(data.get_number("batteryPct", st.battery_pct)), 0, 100);
        st.battery_charging = data.get_bool("batteryCharging", st.battery_charging);
        if (const auto* arr = data.get("wifiNets"); arr && arr->is_array()) {
            st.wifi_nets.clear();
            for (const auto& w : arr->as_array()) {
                if (!w.is_object()) continue;
                st.wifi_nets.push_back({
                    w.get_string("ssid", ""),
                    static_cast<int>(w.get_number("signal", 75.0)),
                    w.get_bool("secured", true),
                    w.get_bool("connected", false),
                });
            }
        }
        if (const auto* arr = data.get("btDevices"); arr && arr->is_array()) {
            st.bt_devices.clear();
            for (const auto& b : arr->as_array()) {
                if (!b.is_object()) continue;
                st.bt_devices.push_back({
                    b.get_string("name", ""),
                    b.get_string("address", ""),
                    b.get_bool("connected", false),
                    static_cast<int>(b.get_number("battery", -1.0)),
                });
            }
        }
        set_quick_settings_state(std::move(st));
        return;
    }

    if (ft == FlyoutTarget::NotificationsCalendar) {
        NotifCalendarFlyoutState st = nc_state_;
        st.dnd_active = data.get_bool("dndActive", st.dnd_active);
        if (const auto* arr = data.get("notifications"); arr && arr->is_array()) {
            st.notifications.clear();
            for (const auto& n : arr->as_array()) {
                if (!n.is_object()) continue;
                st.notifications.push_back({
                    n.get_string("id", ""),
                    n.get_string("appName", "Windows"),
                    n.get_string("aumid", ""),
                    n.get_string("title", ""),
                    n.get_string("body", ""),
                    n.get_string("timeStr", ""),
                });
            }
        }
        set_notif_calendar_state(std::move(st));
        return;
    }

    if (ft == FlyoutTarget::CatalogModule) {
        if (const auto* aq = data.get("aiQuota"); aq && aq->is_object()) {
            popover_state_.ai_quota_summary = aq->get_string("summaryPrimary", popover_state_.ai_quota_summary);
            if (const auto* arr = aq->get("providers"); arr && arr->is_array() && !arr->as_array().empty()) {
                popover_state_.ai_quota_providers.clear();
                for (const auto& p : arr->as_array()) {
                    if (!p.is_object()) continue;
                    PopoverAiQuotaProvider item{};
                    item.id = p.get_string("id", "");
                    item.name = p.get_string("name", "");
                    item.short_code = p.get_string("shortCode", "");
                    item.status = p.get_string("status", "not_detected");
                    item.source = p.get_string("source", "none");
                    item.primary_label = p.get_string("primaryLabel", "5h");
                    if (const auto* v = p.get("primaryRemainingPct"); v && v->is_number()) {
                        item.primary_remaining_pct = static_cast<float>(v->as_number(-1.0));
                    }
                    item.primary_reset_text = p.get_string("primaryResetText", "");
                    item.secondary_label = p.get_string("secondaryLabel", "7d");
                    if (const auto* v = p.get("secondaryRemainingPct"); v && v->is_number()) {
                        item.secondary_remaining_pct = static_cast<float>(v->as_number(-1.0));
                    }
                    item.secondary_reset_text = p.get_string("secondaryResetText", "");
                    if (const auto* v = p.get("contextUsedPct"); v && v->is_number()) {
                        item.context_used_pct = static_cast<float>(v->as_number(-1.0));
                    }
                    item.tokens_5h = static_cast<uint64_t>(std::max(0.0, p.get_number("tokens5h", 0.0)));
                    item.tokens_today = static_cast<uint64_t>(std::max(0.0, p.get_number("tokensToday", 0.0)));
                    item.model_name = p.get_string("modelName", "");
                    item.hook_installed = p.get_bool("hookInstalled", false);
                    item.hook_supported = p.get_bool("hookSupported", false);
                    item.enabled_in_bar = p.get_bool("enabledInBar", true);
                    item.detail_text = p.get_string("detailText", "");
                    if (!item.id.empty()) popover_state_.ai_quota_providers.push_back(std::move(item));
                }
            }
            if (visible_ && active_target_ == FlyoutTarget::CatalogModule) {
                sync_dynamic_flyout_size();
                render_content();
            }
        }
        bool mic_updated = false;
        if (const auto* arr = data.get("inputEndpoints"); arr && arr->is_array()) {
            std::vector<AudioEndpointData> eps;
            for (const auto& ep : arr->as_array()) {
                if (!ep.is_object()) continue;
                eps.push_back({
                    ep.get_string("id", ""),
                    ep.get_string("name", "Microphone"),
                    ep.get_string("desc", ""),
                    ep.get_string("device_type", "microphone"),
                    ep.get_bool("is_default", false),
                });
            }
            popover_state_.input_endpoints = eps;
            volume_state_.input_endpoints = std::move(eps);
            mic_updated = true;
        }
        if (const auto* mv = data.get("micVolume"); mv && mv->is_number()) {
            float v = std::clamp(static_cast<float>(mv->as_number(0.8)), 0.0f, 1.0f);
            popover_state_.mic_volume = v;
            volume_state_.mic_volume = v;
            mic_updated = true;
        }
        if (const auto* mm = data.get("micMuted"); mm && mm->is_bool()) {
            popover_state_.mic_muted = mm->as_bool();
            volume_state_.mic_muted = mm->as_bool();
            mic_updated = true;
        }
        if (mic_updated && visible_ && (active_target_ == FlyoutTarget::CatalogModule || active_target_ == FlyoutTarget::Volume)) {
            sync_dynamic_flyout_size();
            render_content();
        }
        if (const auto* mc = data.get("miniCalendar"); mc && mc->is_object()) {
            int mc_y = static_cast<int>(mc->get_number("year", 0.0));
            int mc_m = static_cast<int>(mc->get_number("month", 0.0));
            if (mc_y >= 1970 && mc_m >= 1 && mc_m <= 12) {
                popover_state_.mini_cal_loaded_year = mc_y;
                popover_state_.mini_cal_loaded_month = mc_m;
                if (popover_state_.mini_cal_year == 0) {
                    popover_state_.mini_cal_year = mc_y;
                    popover_state_.mini_cal_month = mc_m;
                }
            }
            popover_state_.mini_cal_country_code = mc->get_string("countryCode", popover_state_.mini_cal_country_code);
            popover_state_.mini_cal_country_name = mc->get_string("countryName", popover_state_.mini_cal_country_name);
            popover_state_.mini_cal_google_connected = mc->get_bool("googleConnected", false);
            popover_state_.mini_cal_loaded = true;
            if (const auto* arr = mc->get("entries"); arr && arr->is_array()) {
                popover_state_.mini_cal_entries.clear();
                for (const auto& item : arr->as_array()) {
                    if (!item.is_object()) continue;
                    PopoverCalendarEntry e{};
                    e.year = static_cast<int>(item.get_number("year", 0.0));
                    e.month = static_cast<int>(item.get_number("month", 0.0));
                    e.day = static_cast<int>(item.get_number("day", 0.0));
                    e.date = item.get_string("date", "");
                    e.title = item.get_string("title", "");
                    e.kind = item.get_string("kind", "national");
                    e.time = item.get_string("time", "");
                    if (!e.title.empty() && e.day >= 1 && e.day <= 31) {
                        popover_state_.mini_cal_entries.push_back(std::move(e));
                    }
                }
            }
            popover_state_.mini_cal_page = 0;
            if (visible_ && active_target_ == FlyoutTarget::CatalogModule) {
                sync_dynamic_flyout_size();
                render_content();
            }
        }
        return;
    }

    auto top_up_start_pinned = [](StartFlyoutState& dst, const std::vector<StartAppItem>& pool) {
        if (dst.pinned_apps.size() >= 18 || pool.empty()) return;
        auto to_low = [](std::string s) {
            for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return s;
        };
        auto is_noise = [](const std::string& low) {
            return low.find("uninstall") != std::string::npos
                || low.find("readme") != std::string::npos
                || low.find("manual") != std::string::npos
                || low.find("documentation") != std::string::npos
                || low.find("release notes") != std::string::npos
                || low.find("license") != std::string::npos
                || low.find("website") != std::string::npos;
        };
        auto is_popular = [](const std::string& low) {
            static const char* kPop[] = {
                "settings", "file explorer", "explorer", "terminal", "powershell",
                "visual studio code", "antigravity", "chrome", "edge", "firefox", "brave",
                "whatsapp", "discord", "telegram", "spotify", "netflix",
                "calculator", "notepad", "paint", "photos", "microsoft store",
                "snipping tool", "task manager", "steam", "obsidian", "notion",
                "figma", "vlc", "obs", "docker", "github", "postman"
            };
            for (const char* p : kPop) {
                if (low.find(p) != std::string::npos) return true;
            }
            return false;
        };

        std::vector<std::string> seen;
        seen.reserve(24);
        for (const auto& ex : dst.pinned_apps) seen.push_back(to_low(ex.name));
        auto has_seen = [&](const std::string& k) {
            return std::find(seen.begin(), seen.end(), k) != seen.end();
        };

        // Pass 1: popular everyday apps; Pass 2: remaining installed apps
        for (int pass = 0; pass < 2 && dst.pinned_apps.size() < 18; ++pass) {
            for (const auto& cand : pool) {
                if (dst.pinned_apps.size() >= 18) break;
                std::string low = to_low(cand.name);
                if (low.empty() || is_noise(low) || has_seen(low)) continue;
                if (pass == 0 && !is_popular(low)) continue;
                seen.push_back(low);
                dst.pinned_apps.push_back(cand);
            }
        }
    };

    if (ft == FlyoutTarget::Start) {
        StartFlyoutState st = start_state_;
        std::string u = data.get_string("username", "");
        if (!u.empty()) st.username = u;
        if (const auto* arr = data.get("pinnedApps"); arr && arr->is_array() && !arr->as_array().empty()) {
            st.pinned_apps.clear();
            for (const auto& a : arr->as_array()) {
                if (!a.is_object()) continue;
                st.pinned_apps.push_back({
                    a.get_string("id", ""),
                    a.get_string("name", ""),
                    a.get_string("lnk_path", ""),
                    a.get_string("target_path", ""),
                    a.get_string("arguments", ""),
                    a.get_string("icon", ""),
                });
            }
            top_up_start_pinned(st, search_state_.all_apps);
        }
        if (const auto* arr = data.get("recentFiles"); arr && arr->is_array() && !arr->as_array().empty()) {
            st.recent_files.clear();
            for (const auto& f : arr->as_array()) {
                if (!f.is_object()) continue;
                st.recent_files.push_back({
                    f.get_string("name", ""),
                    f.get_string("path", ""),
                    f.get_string("folder", ""),
                    f.get_string("kind", "doc"),
                    f.get_string("relativeTime", ""),
                });
            }
        }
        set_start_state(std::move(st));
        return;
    }

    if (ft == FlyoutTarget::Search) {
        SearchFlyoutState st = search_state_;
        if (const auto* arr = data.get("allApps"); arr && arr->is_array() && !arr->as_array().empty()) {
            st.all_apps.clear();
            for (const auto& a : arr->as_array()) {
                if (!a.is_object()) continue;
                st.all_apps.push_back({
                    a.get_string("id", ""),
                    a.get_string("name", ""),
                    a.get_string("lnk_path", ""),
                    a.get_string("target_path", ""),
                    a.get_string("arguments", ""),
                    a.get_string("icon", ""),
                });
            }
            search_apps_hydrated_ = true;
        }
        if (const auto* arr = data.get("recentFiles"); arr && arr->is_array() && !arr->as_array().empty()) {
            st.recent_files.clear();
            for (const auto& f : arr->as_array()) {
                if (!f.is_object()) continue;
                st.recent_files.push_back({
                    f.get_string("name", ""),
                    f.get_string("path", ""),
                    f.get_string("folder", ""),
                    f.get_string("kind", "doc"),
                    f.get_string("relativeTime", ""),
                });
            }
        }
        if (start_state_.pinned_apps.size() < 18 && !st.all_apps.empty()) {
            StartFlyoutState updated_start = start_state_;
            top_up_start_pinned(updated_start, st.all_apps);
            set_start_state(std::move(updated_start));
        }
        set_search_state(std::move(st));
        return;
    }
}

void NativeFlyoutWindow::apply_popover_store_json(const JsonValue& store_obj) {
    if (!store_obj.is_object()) return;
    // Only seed unified-store fields if gili_unified_stores (modules_sync) hasn't hydrated them yet
    if (popover_state_.live_snapshots.find("water_tracker") == popover_state_.live_snapshots.end()) {
        popover_state_.water_ml = std::clamp(static_cast<int>(store_obj.get_number("waterMl", popover_state_.water_ml)), 0, 6000);
        popover_state_.water_goal_ml = std::clamp(static_cast<int>(store_obj.get_number("waterGoalMl", popover_state_.water_goal_ml)), 500, 6000);
    }
    if (popover_state_.live_snapshots.find("pomodoro") == popover_state_.live_snapshots.end()) {
        popover_state_.pomo_sessions_done = std::max(0, static_cast<int>(store_obj.get_number("pomoSessions", popover_state_.pomo_sessions_done)));
    }
    SYSTEMTIME lt{};
    GetLocalTime(&lt);
    char today_buf[16]{};
    std::snprintf(today_buf, sizeof(today_buf), "%04u-%02u-%02u", lt.wYear, lt.wMonth, lt.wDay);
    std::string saved_mood_date = store_obj.get_string("moodDate", "");
    if (saved_mood_date.empty() || saved_mood_date == today_buf) {
        popover_state_.mood_index = std::clamp(static_cast<int>(store_obj.get_number("moodIndex", popover_state_.mood_index)), 0, 4);
        popover_state_.mood_date = saved_mood_date.empty() ? std::string(today_buf) : saved_mood_date;
    } else {
        popover_state_.mood_index = 2;
        popover_state_.mood_date = today_buf;
    }
    popover_state_.quote_index = std::max(0, static_cast<int>(store_obj.get_number("quoteIndex", popover_state_.quote_index)));
    {
        int cy = static_cast<int>(store_obj.get_number("countdownYear", 0.0));
        int cm = static_cast<int>(store_obj.get_number("countdownMonth", 0.0));
        int cd = static_cast<int>(store_obj.get_number("countdownDay", 0.0));
        if (cy >= 1970 && cy <= 2199 && cm >= 1 && cm <= 12 && cd >= 1 && cd <= 31) {
            popover_state_.countdown_year = cy;
            popover_state_.countdown_month = cm;
            popover_state_.countdown_day = cd;
            popover_state_.countdown_view_year = cy;
            popover_state_.countdown_view_month = cm;
        }
        if (store_obj.get("countdownTitle") != nullptr) {
            popover_state_.countdown_title = store_obj.get_string("countdownTitle", "");
        }
        popover_ensure_countdown_defaults(popover_state_);
        ModuleSnapshot cs = popover_build_countdown_snapshot(popover_state_);
        popover_state_.live_snapshots["hitung_mundur"] = cs;
        if (on_snapshot_) on_snapshot_(cs);
        SYSTEMTIME st_now{};
        GetLocalTime(&st_now);
        last_countdown_day_key_ = st_now.wYear * 10000 + st_now.wMonth * 100 + st_now.wDay;
    }
    if (popover_state_.live_snapshots.find("catat_cepat") == popover_state_.live_snapshots.end()) {
        std::string note = store_obj.get_string("quickNote", "");
        if (!note.empty()) popover_state_.quick_note = note;
    }

    if (popover_state_.live_snapshots.find("to_do_fokus") == popover_state_.live_snapshots.end()) {
        if (const auto* arr = store_obj.get("todos"); arr && arr->is_array() && !arr->as_array().empty()) {
            popover_state_.todos.clear();
            for (const auto& t : arr->as_array()) {
                if (!t.is_object()) continue;
                popover_state_.todos.push_back({ t.get_string("id", "t"), t.get_string("text", ""), t.get_bool("done", false) });
            }
        }
    }
    if (const auto* arr = store_obj.get("habits"); arr && arr->is_array() && !arr->as_array().empty()) {
        popover_state_.habits.clear();
        for (const auto& h : arr->as_array()) {
            if (!h.is_object()) continue;
            popover_state_.habits.push_back({
                h.get_string("id", "h"),
                h.get_string("name", ""),
                std::max(0, static_cast<int>(h.get_number("streak", 0.0))),
                h.get_bool("doneToday", false),
            });
        }
    }
    if (const auto* arr = store_obj.get("events"); arr && arr->is_array()) {
        popover_state_.events.clear();
        for (const auto& e : arr->as_array()) {
            if (!e.is_object()) continue;
            popover_state_.events.push_back({
                e.get_string("time", ""),
                e.get_string("title", ""),
                e.get_string("location", ""),
                e.get_bool("done", false),
            });
        }
    }
    if (const auto* arr = store_obj.get("snippets"); arr && arr->is_array() && !arr->as_array().empty()) {
        popover_state_.snippets.clear();
        for (const auto& s : arr->as_array()) {
            if (!s.is_object()) continue;
            popover_state_.snippets.push_back({
                s.get_string("id", "s"),
                s.get_string("title", ""),
                s.get_string("body", ""),
            });
        }
    }
    if (const auto* arr = store_obj.get("classes"); arr && arr->is_array()) {
        popover_state_.classes.clear();
        for (const auto& c : arr->as_array()) {
            if (!c.is_object()) continue;
            popover_state_.classes.push_back({
                c.get_string("time", ""),
                c.get_string("subject", ""),
                c.get_string("room", ""),
            });
        }
        ModuleSnapshot cs = popover_build_class_schedule_snapshot(popover_state_);
        popover_state_.live_snapshots["jadwal_kelas"] = cs;
        if (on_snapshot_) on_snapshot_(cs);
    }
    if (const auto* arr = store_obj.get("ambientTracks"); arr && arr->is_array()) {
        for (const auto& a : arr->as_array()) {
            if (!a.is_object()) continue;
            std::string aid = a.get_string("id", "");
            for (auto& trk : popover_state_.ambient_tracks) {
                if (trk.id == aid) {
                    trk.volume = std::clamp(static_cast<float>(a.get_number("volume", trk.volume)), 0.05f, 1.0f);
                    break;
                }
            }
        }
    }
    if (visible_ && active_target_ == FlyoutTarget::CatalogModule) {
        render_content();
    }
}

JsonValue NativeFlyoutWindow::export_popover_store_json() const {
    JsonObject root;
    root["waterMl"] = popover_state_.water_ml;
    root["waterGoalMl"] = popover_state_.water_goal_ml;
    root["pomoSessions"] = popover_state_.pomo_sessions_done;
    root["moodIndex"] = popover_state_.mood_index;
    root["moodDate"] = popover_state_.mood_date;
    root["quoteIndex"] = popover_state_.quote_index;
    root["quickNote"] = popover_state_.quick_note;
    root["countdownTitle"] = popover_state_.countdown_title;
    root["countdownYear"] = popover_state_.countdown_year;
    root["countdownMonth"] = popover_state_.countdown_month;
    root["countdownDay"] = popover_state_.countdown_day;

    JsonArray todos;
    for (const auto& t : popover_state_.todos) {
        JsonObject o;
        o["id"] = t.id;
        o["text"] = t.text;
        o["done"] = t.done;
        todos.push_back(JsonValue(std::move(o)));
    }
    root["todos"] = JsonValue(std::move(todos));

    JsonArray habits;
    for (const auto& h : popover_state_.habits) {
        JsonObject o;
        o["id"] = h.id;
        o["name"] = h.name;
        o["streak"] = h.streak;
        o["doneToday"] = h.done_today;
        habits.push_back(JsonValue(std::move(o)));
    }
    root["habits"] = JsonValue(std::move(habits));

    JsonArray events;
    for (const auto& e : popover_state_.events) {
        JsonObject o;
        o["time"] = e.time_str;
        o["title"] = e.title;
        o["location"] = e.location;
        o["done"] = e.done;
        events.push_back(JsonValue(std::move(o)));
    }
    root["events"] = JsonValue(std::move(events));

    JsonArray snippets;
    for (const auto& s : popover_state_.snippets) {
        JsonObject o;
        o["id"] = s.id;
        o["title"] = s.title;
        o["body"] = s.body;
        snippets.push_back(JsonValue(std::move(o)));
    }
    root["snippets"] = JsonValue(std::move(snippets));

    JsonArray classes;
    for (const auto& c : popover_state_.classes) {
        JsonObject o;
        o["time"] = c.time;
        o["subject"] = c.subject;
        o["room"] = c.room;
        classes.push_back(JsonValue(std::move(o)));
    }
    root["classes"] = JsonValue(std::move(classes));

    JsonArray ambient;
    for (const auto& a : popover_state_.ambient_tracks) {
        JsonObject o;
        o["id"] = a.id;
        o["volume"] = static_cast<double>(a.volume);
        o["playing"] = a.active;
        ambient.push_back(JsonValue(std::move(o)));
    }
    root["ambientTracks"] = JsonValue(std::move(ambient));
    return JsonValue(std::move(root));
}

} // namespace gili
