#include "notch/notch_smtc_monitor.h"
#include "notch/notch_artwork_fetcher.h"

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/base.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <unordered_map>
#include <vector>

namespace gili {

namespace {

namespace wmc = winrt::Windows::Media::Control;
namespace wss = winrt::Windows::Storage::Streams;

std::string wide_to_utf8_smtc(const winrt::hstring& hs) {
    if (hs.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, hs.c_str(), static_cast<int>(hs.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, hs.c_str(), static_cast<int>(hs.size()), out.data(), n, nullptr, nullptr);
    return out;
}

std::string to_lower_ascii_smtc(std::string s) {
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return s;
}

std::string friendly_app_source_name(const std::string& aumid) {
    std::string l = to_lower_ascii_smtc(aumid);
    if (l.find("spotify") != std::string::npos) return "Spotify";
    if (l.find("ytmdesktop") != std::string::npos || l.find("youtube music") != std::string::npos || l.find("youtubemusic") != std::string::npos) return "YouTube Music";
    if (l.find("youtube") != std::string::npos) return "YouTube";
    if (l.find("applemusic") != std::string::npos || l.find("apple.music") != std::string::npos) return "Apple Music";
    if (l.find("itunes") != std::string::npos) return "iTunes";
    if (l.find("tidal") != std::string::npos) return "TIDAL";
    if (l.find("deezer") != std::string::npos) return "Deezer";
    if (l.find("soundcloud") != std::string::npos) return "SoundCloud";
    if (l.find("amazonmusic") != std::string::npos || l.find("amazon music") != std::string::npos) return "Amazon Music";
    if (l.find("qobuz") != std::string::npos) return "Qobuz";
    if (l.find("bandcamp") != std::string::npos) return "Bandcamp";
    if (l.find("cider") != std::string::npos) return "Cider";
    if (l.find("spotube") != std::string::npos) return "Spotube";
    if (l.find("foobar") != std::string::npos) return "foobar2000";
    if (l.find("musicbee") != std::string::npos) return "MusicBee";
    if (l.find("aimp") != std::string::npos) return "AIMP";
    if (l.find("winamp") != std::string::npos || l.find("wacup") != std::string::npos) return "Winamp";
    if (l.find("dopamine") != std::string::npos) return "Dopamine";
    if (l.find("plex") != std::string::npos) return "Plex";
    if (l.find("jellyfin") != std::string::npos) return "Jellyfin";
    if (l.find("potplayer") != std::string::npos) return "PotPlayer";
    if (l.find("bitchord") != std::string::npos) return "Bitchord";
    if (l.find("moosync") != std::string::npos) return "Moosync";
    if (l.find("feishin") != std::string::npos) return "Feishin";
    if (l.find("vlc") != std::string::npos) return "VLC";
    if (l.find("zunemusic") != std::string::npos || l.find("mediaplayer") != std::string::npos || l.find("wmplayer") != std::string::npos) return "Media Player";
    if (l.find("chrome") != std::string::npos) return "Chrome";
    if (l.find("msedge") != std::string::npos || l.find("edge") != std::string::npos) return "Edge";
    if (l.find("brave") != std::string::npos) return "Brave";
    if (l.find("firefox") != std::string::npos) return "Firefox";
    if (l.find("opera") != std::string::npos) return "Opera";
    if (l.find("vivaldi") != std::string::npos) return "Vivaldi";
    if (l.find("zen") != std::string::npos) return "Zen";
    if (aumid.empty()) return "Media";
    size_t bang = aumid.find('!');
    std::string base = (bang != std::string::npos) ? aumid.substr(0, bang) : aumid;
    size_t dot = base.find_last_of('.');
    if (dot != std::string::npos && dot + 1 < base.size()) {
        std::string ext = to_lower_ascii_smtc(base.substr(dot + 1));
        if (ext == "exe") base = base.substr(0, dot);
    }
    size_t slash = base.find_last_of("\\/");
    if (slash != std::string::npos) base = base.substr(slash + 1);
    return base.empty() ? "Media" : base;
}

// Reads SMTC thumbnail stream robustly (handles chunked streams, Size()==0, and WebP->PNG transcoding via WinRT BitmapDecoder)
std::string read_thumbnail_data_url(const wss::IRandomAccessStreamReference& thumb_ref) {
    if (!thumb_ref) return {};
    try {
        auto stream = thumb_ref.OpenReadAsync().get();
        if (!stream) return {};

        constexpr size_t kMaxBytes = 4 * 1024 * 1024;
        std::vector<uint8_t> bytes;
        uint64_t hinted_size = stream.Size();
        if (hinted_size > 0 && hinted_size <= kMaxBytes) {
            bytes.reserve(static_cast<size_t>(hinted_size));
        }

        wss::DataReader reader(stream.GetInputStreamAt(0));
        reader.InputStreamOptions(wss::InputStreamOptions::Partial);
        while (bytes.size() < kMaxBytes) {
            uint32_t chunk = static_cast<uint32_t>(std::min<size_t>(65536u, kMaxBytes - bytes.size()));
            uint32_t loaded = reader.LoadAsync(chunk).get();
            if (loaded == 0) break;
            size_t old_sz = bytes.size();
            bytes.resize(old_sz + loaded);
            reader.ReadBytes(winrt::array_view<uint8_t>(bytes.data() + old_sz, bytes.data() + old_sz + loaded));
        }
        reader.DetachStream();
        reader.Close();

        if (bytes.size() < 64) return {};

        // 1) Direct WIC-safe formats (JPEG, PNG, BMP, GIF)
        std::string direct = encode_wic_safe_image_data_url(bytes.data(), bytes.size());
        if (!direct.empty()) return direct;

        // 2) WebP / HEIC / AVIF from Chrome/YouTube/Edge -> transcode to universal PNG via WinRT BitmapDecoder
        stream.Seek(0);
        auto decoder = winrt::Windows::Graphics::Imaging::BitmapDecoder::CreateAsync(stream).get();
        if (!decoder) return {};
        auto soft_bmp = decoder.GetSoftwareBitmapAsync().get();
        if (!soft_bmp) return {};

        wss::InMemoryRandomAccessStream png_stream;
        auto encoder = winrt::Windows::Graphics::Imaging::BitmapEncoder::CreateAsync(
            winrt::Windows::Graphics::Imaging::BitmapEncoder::PngEncoderId(), png_stream
        ).get();
        encoder.SetSoftwareBitmap(soft_bmp);
        encoder.FlushAsync().get();

        uint64_t png_sz = png_stream.Size();
        if (png_sz < 64 || png_sz > kMaxBytes) return {};
        wss::DataReader png_reader(png_stream.GetInputStreamAt(0));
        uint32_t loaded_png = png_reader.LoadAsync(static_cast<uint32_t>(png_sz)).get();
        if (loaded_png < 64) return {};
        std::vector<uint8_t> png_bytes(loaded_png);
        png_reader.ReadBytes(png_bytes);
        png_reader.Close();
        return encode_wic_safe_image_data_url(png_bytes.data(), png_bytes.size());
    } catch (...) {
        return {};
    }
}

bool is_session_ignored(const wmc::GlobalSystemMediaTransportControlsSession& s) {
    try {
        std::string aumid = to_lower_ascii_smtc(wide_to_utf8_smtc(s.SourceAppUserModelId()));
        if (aumid.find("screensketch") != std::string::npos ||
            aumid.find("snipping") != std::string::npos ||
            aumid.find("gili") != std::string::npos) {
            return true;
        }
    } catch (...) {}
    return false;
}

wmc::GlobalSystemMediaTransportControlsSession resolve_best_session(
    const wmc::GlobalSystemMediaTransportControlsSessionManager& mgr,
    const std::string& last_title,
    const std::string& last_artist
) {
    try {
        auto sessions = mgr.GetSessions();
        // 1. Prefer any actively playing session
        for (uint32_t i = 0; i < sessions.Size(); ++i) {
            auto s = sessions.GetAt(i);
            if (!s || is_session_ignored(s)) continue;
            auto pb = s.GetPlaybackInfo();
            if (pb && pb.PlaybackStatus() == wmc::GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing) {
                return s;
            }
        }
        // 2. Otherwise keep the last active non-closed session
        if (!last_title.empty()) {
            for (uint32_t i = 0; i < sessions.Size(); ++i) {
                auto s = sessions.GetAt(i);
                if (!s || is_session_ignored(s)) continue;
                auto pb = s.GetPlaybackInfo();
                if (pb && pb.PlaybackStatus() == wmc::GlobalSystemMediaTransportControlsSessionPlaybackStatus::Closed) continue;
                auto props = s.TryGetMediaPropertiesAsync().get();
                if (props) {
                    std::string t = wide_to_utf8_smtc(props.Title());
                    std::string a = wide_to_utf8_smtc(props.Artist());
                    if (t == last_title && a == last_artist) return s;
                }
            }
        }
        // 3. Fallback to system current session if not closed
        auto curr = mgr.GetCurrentSession();
        if (curr && !is_session_ignored(curr)) {
            auto pb = curr.GetPlaybackInfo();
            if (!pb || pb.PlaybackStatus() != wmc::GlobalSystemMediaTransportControlsSessionPlaybackStatus::Closed) {
                return curr;
            }
        }
    } catch (...) {}
    return nullptr;
}

void send_media_vk_fallback(BYTE vk) {
    keybd_event(vk, 0, 0, 0);
    keybd_event(vk, 0, KEYEVENTF_KEYUP, 0);
}

} // namespace

NotchSmtcMonitor::~NotchSmtcMonitor() {
    stop();
}

void NotchSmtcMonitor::start(HWND notify_hwnd, UINT notify_msg) {
    if (worker_.joinable()) return;
    notify_hwnd_ = notify_hwnd;
    notify_msg_ = notify_msg;
    stop_flag_.store(false, std::memory_order_release);
    wake_event_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    worker_ = std::thread([this]() { worker_loop(); });
}

void NotchSmtcMonitor::stop() {
    stop_flag_.store(true, std::memory_order_release);
    if (wake_event_) SetEvent(wake_event_);
    if (worker_.joinable()) worker_.join();
    if (wake_event_) {
        CloseHandle(wake_event_);
        wake_event_ = nullptr;
    }
}

void NotchSmtcMonitor::send_control(SmtcControlKind kind, double seek_sec) {
    {
        std::lock_guard<std::mutex> lk(cmd_mu_);
        cmds_.push(PendingCmd{ kind, seek_sec });
    }
    if (wake_event_) SetEvent(wake_event_);
}

SmtcMediaSnapshot NotchSmtcMonitor::latest_snapshot() const {
    std::lock_guard<std::mutex> lk(snap_mu_);
    return snap_;
}

void NotchSmtcMonitor::worker_loop() {
    winrt::init_apartment(winrt::apartment_type::multi_threaded);

    wmc::GlobalSystemMediaTransportControlsSessionManager mgr{ nullptr };
    std::string cached_art_key;
    std::string cached_art_url;
    int art_empty_polls = 0;
    bool studio_lookup_tried = false;
    std::unordered_map<std::string, std::string> art_cache;
    std::string last_title;
    std::string last_raw_artist;
    SmtcMediaSnapshot prev_sent{};

    struct ArtShared {
        std::atomic<bool> stop{ false };
        std::mutex mu;
        std::unordered_map<std::string, std::string> results;
        std::unordered_map<std::string, bool> inflight;
        std::string pending_key, pending_title, pending_artist;
        bool has_pending = false;
        HANDLE wake = nullptr;
        HANDLE done = nullptr;
        HANDLE parent_wake = nullptr;
        std::mutex parent_wake_mu;
        ~ArtShared() {
            if (wake) CloseHandle(wake);
            if (done) CloseHandle(done);
        }
    };
    auto art_shared = std::make_shared<ArtShared>();
    art_shared->wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    art_shared->done = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    art_shared->parent_wake = wake_event_;

    std::thread art_thread([art_shared]() {
        while (!art_shared->stop.load(std::memory_order_acquire)) {
            if (art_shared->wake) WaitForSingleObject(art_shared->wake, INFINITE);
            if (art_shared->stop.load(std::memory_order_acquire)) break;
            std::string k, t, a;
            {
                std::lock_guard<std::mutex> lk(art_shared->mu);
                if (!art_shared->has_pending) continue;
                k = std::move(art_shared->pending_key);
                t = std::move(art_shared->pending_title);
                a = std::move(art_shared->pending_artist);
                art_shared->has_pending = false;
            }
            std::string url = fetch_studio_artwork_data_url(t, a, art_shared->stop);
            if (art_shared->stop.load(std::memory_order_acquire)) break;
            {
                std::lock_guard<std::mutex> lk(art_shared->mu);
                art_shared->inflight.erase(k);
                art_shared->results[k] = std::move(url);
                if (art_shared->results.size() > 32) art_shared->results.clear();
            }
            std::lock_guard<std::mutex> pw(art_shared->parent_wake_mu);
            if (art_shared->parent_wake) SetEvent(art_shared->parent_wake);
        }
        if (art_shared->done) SetEvent(art_shared->done);
    });

    while (!stop_flag_.load(std::memory_order_acquire)) {
        if (!mgr) {
            try {
                mgr = wmc::GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
            } catch (...) {
                mgr = nullptr;
            }
        }

        // 1) Process any queued OS media commands immediately
        std::queue<PendingCmd> local_cmds;
        {
            std::lock_guard<std::mutex> lk(cmd_mu_);
            std::swap(local_cmds, cmds_);
        }
        while (!local_cmds.empty()) {
            PendingCmd cmd = local_cmds.front();
            local_cmds.pop();
            bool handled = false;
            if (mgr) {
                auto sess = resolve_best_session(mgr, last_title, last_raw_artist);
                if (sess) {
                    try {
                        switch (cmd.kind) {
                            case SmtcControlKind::TogglePlayPause:
                                sess.TryTogglePlayPauseAsync().get();
                                handled = true;
                                break;
                            case SmtcControlKind::Play:
                                sess.TryPlayAsync().get();
                                handled = true;
                                break;
                            case SmtcControlKind::Pause:
                                sess.TryPauseAsync().get();
                                handled = true;
                                break;
                            case SmtcControlKind::Next:
                                sess.TrySkipNextAsync().get();
                                handled = true;
                                break;
                            case SmtcControlKind::Prev:
                                sess.TrySkipPreviousAsync().get();
                                handled = true;
                                break;
                            case SmtcControlKind::Seek: {
                                auto tl = sess.GetTimelineProperties();
                                int64_t start_ticks = tl ? tl.StartTime().count() : 0;
                                int64_t target_ticks = start_ticks + static_cast<int64_t>(std::max(0.0, cmd.seek_sec) * 10000000.0);
                                sess.TryChangePlaybackPositionAsync(target_ticks).get();
                                handled = true;
                                break;
                            }
                        }
                    } catch (...) {}
                }
            }
            if (!handled) {
                if (cmd.kind == SmtcControlKind::TogglePlayPause || cmd.kind == SmtcControlKind::Play || cmd.kind == SmtcControlKind::Pause) {
                    send_media_vk_fallback(VK_MEDIA_PLAY_PAUSE);
                } else if (cmd.kind == SmtcControlKind::Next) {
                    send_media_vk_fallback(VK_MEDIA_NEXT_TRACK);
                } else if (cmd.kind == SmtcControlKind::Prev) {
                    send_media_vk_fallback(VK_MEDIA_PREV_TRACK);
                }
            }
        }

        // 2) Sample current active Windows media session
        SmtcMediaSnapshot next{};
        next.sampled_tick_ms = GetTickCount64();
        if (mgr) {
            auto sess = resolve_best_session(mgr, last_title, last_raw_artist);
            if (sess) {
                try {
                    auto props = sess.TryGetMediaPropertiesAsync().get();
                    if (props) {
                        std::string t = wide_to_utf8_smtc(props.Title());
                        std::string a = wide_to_utf8_smtc(props.Artist());
                        std::string alb = wide_to_utf8_smtc(props.AlbumTitle());
                        if (!t.empty()) {
                            next.has_media = true;
                            next.title = t;
                            next.artist = a.empty() ? friendly_app_source_name(wide_to_utf8_smtc(sess.SourceAppUserModelId())) : a;
                            next.album = alb;
                            next.app_source = friendly_app_source_name(wide_to_utf8_smtc(sess.SourceAppUserModelId()));

                            auto pb = sess.GetPlaybackInfo();
                            if (pb) {
                                next.is_playing = (pb.PlaybackStatus() == wmc::GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing);
                            }

                            auto tl = sess.GetTimelineProperties();
                            if (tl) {
                                double start_s = static_cast<double>(tl.StartTime().count()) / 10000000.0;
                                double end_s = static_cast<double>(tl.EndTime().count()) / 10000000.0;
                                double pos_s = static_cast<double>(tl.Position().count()) / 10000000.0;
                                double dur = std::max(0.0, end_s - start_s);
                                double rel_pos = std::max(0.0, pos_s - start_s);
                                // Extrapolate live position from LastUpdatedTime when playing
                                if (next.is_playing) {
                                    auto now_ft = winrt::clock::now();
                                    auto upd_ft = tl.LastUpdatedTime();
                                    if (now_ft > upd_ft) {
                                        double elapsed = std::chrono::duration<double>(now_ft - upd_ft).count();
                                        if (elapsed > 0.0 && elapsed < 3600.0) {
                                            rel_pos += elapsed;
                                        }
                                    }
                                }
                                if (dur > 0.5) rel_pos = std::min(rel_pos, dur);
                                next.duration_sec = dur;
                                next.position_sec = rel_pos;
                            }

                            std::string art_key = next.title + "|" + next.artist + "|" + next.album;
                            if (art_key != cached_art_key) {
                                cached_art_key = art_key;
                                cached_art_url.clear();
                                art_empty_polls = 0;
                                studio_lookup_tried = false;
                                if (auto it = art_cache.find(art_key); it != art_cache.end()) {
                                    cached_art_url = it->second;
                                }
                            }
                            if (cached_art_url.empty()) {
                                std::lock_guard<std::mutex> lk(art_shared->mu);
                                if (auto it = art_shared->results.find(art_key); it != art_shared->results.end() && !it->second.empty()) {
                                    cached_art_url = it->second;
                                    if (art_cache.size() >= 32) art_cache.clear();
                                    art_cache[art_key] = cached_art_url;
                                }
                            }
                            if (cached_art_url.empty()) {
                                std::string fresh_url = read_thumbnail_data_url(props.Thumbnail());
                                if (!fresh_url.empty()) {
                                    cached_art_url = fresh_url;
                                    if (art_cache.size() >= 32) art_cache.clear();
                                    art_cache[art_key] = fresh_url;
                                } else {
                                    ++art_empty_polls;
                                    // Give SMTC 1 extra poll (~400ms) for delayed thumbnails, then fetch studio art asynchronously
                                    if (art_empty_polls >= 2 && !studio_lookup_tried) {
                                        studio_lookup_tried = true;
                                        std::lock_guard<std::mutex> lk(art_shared->mu);
                                        if (!art_shared->inflight[art_key]) {
                                            art_shared->inflight[art_key] = true;
                                            art_shared->pending_key = art_key;
                                            art_shared->pending_title = next.title;
                                            art_shared->pending_artist = next.artist;
                                            art_shared->has_pending = true;
                                            if (art_shared->wake) SetEvent(art_shared->wake);
                                        }
                                    }
                                }
                            }
                            next.album_art_data_url = cached_art_url;
                            if (next.is_playing || last_title.empty()) {
                                last_title = next.title;
                                last_raw_artist = a;
                            }
                        }
                    }
                } catch (...) {}
            }
        }

        bool changed = (next.has_media != prev_sent.has_media) ||
                       (next.is_playing != prev_sent.is_playing) ||
                       (next.title != prev_sent.title) ||
                       (next.artist != prev_sent.artist) ||
                       (next.app_source != prev_sent.app_source) ||
                       (next.album_art_data_url != prev_sent.album_art_data_url) ||
                       (std::abs(next.duration_sec - prev_sent.duration_sec) > 0.5) ||
                       (std::abs(next.position_sec - prev_sent.position_sec) > 0.45);
        if (changed) {
            {
                std::lock_guard<std::mutex> lk(snap_mu_);
                snap_ = next;
            }
            prev_sent = next;
            if (notify_hwnd_ && notify_msg_ != 0) {
                PostMessageW(notify_hwnd_, notify_msg_, 0, 0);
            }
        }

        if (wake_event_) {
            WaitForSingleObject(wake_event_, 400);
        } else {
            Sleep(400);
        }
    }

    art_shared->stop.store(true, std::memory_order_release);
    {
        std::lock_guard<std::mutex> pw(art_shared->parent_wake_mu);
        art_shared->parent_wake = nullptr;
    }
    if (art_shared->wake) SetEvent(art_shared->wake);
    if (art_thread.joinable()) {
        // Bound wait so an in-flight synchronous WinHTTP artwork fetch can never freeze Quit for 15-30s
        if (art_shared->done && WaitForSingleObject(art_shared->done, 150) == WAIT_OBJECT_0) {
            art_thread.join();
        } else {
            art_thread.detach();
        }
    }

    winrt::uninit_apartment();
}

} // namespace gili
