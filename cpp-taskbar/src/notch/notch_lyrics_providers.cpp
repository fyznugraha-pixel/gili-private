#include "notch/notch_lyrics_providers.h"
#include "notch/notch_lyrics_inflate.h"
#include "notch/notch_lyrics_parsers.h"
#include "core/json_lite.h"

#include <Windows.h>
#include <winhttp.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <sstream>
#include <thread>
#include <vector>

namespace gili {

namespace {

constexpr double kDurationToleranceSec = 6.0;

std::mutex& active_http_mu() {
    static std::mutex mu;
    return mu;
}

struct AsyncReqState {
    HANDLE op_event = nullptr;
    HANDLE cancel_event = nullptr;
    std::wstring headers_w;
    std::vector<char> read_buf;
    std::atomic<DWORD> last_status{ 0 };
    std::atomic<DWORD> bytes_info{ 0 };
    std::atomic<bool> failed{ false };

    AsyncReqState() {
        op_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        cancel_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    }

    ~AsyncReqState() {
        if (op_event) CloseHandle(op_event);
        if (cancel_event) CloseHandle(cancel_event);
    }

    AsyncReqState(const AsyncReqState&) = delete;
    AsyncReqState& operator=(const AsyncReqState&) = delete;
};

struct ActiveHttpEntry {
    const std::atomic<bool>* stop_flag = nullptr;
    const std::atomic<bool>* race_cancel = nullptr;
    std::shared_ptr<AsyncReqState> state;
};

thread_local const std::atomic<bool>* tl_race_cancel = nullptr;

bool is_cancelled(const std::atomic<bool>& stop_flag) {
    if (stop_flag.load(std::memory_order_acquire)) return true;
    return tl_race_cancel && tl_race_cancel->load(std::memory_order_acquire);
}

std::vector<ActiveHttpEntry>& active_http_entries() {
    static std::vector<ActiveHttpEntry> v;
    return v;
}

void register_active_http(
    const std::atomic<bool>* sf,
    const std::atomic<bool>* rc,
    const std::shared_ptr<AsyncReqState>& state
) {
    std::lock_guard<std::mutex> lk(active_http_mu());
    active_http_entries().push_back({ sf, rc, state });
}

void unregister_active_http(const AsyncReqState* target) {
    std::lock_guard<std::mutex> lk(active_http_mu());
    auto& v = active_http_entries();
    for (auto it = v.begin(); it != v.end(); ++it) {
        if (it->state.get() == target) {
            v.erase(it);
            return;
        }
    }
}

void CALLBACK on_winhttp_status_callback(
    HINTERNET /*hInternet*/,
    DWORD_PTR dwContext,
    DWORD dwInternetStatus,
    LPVOID lpvStatusInformation,
    DWORD dwStatusInformationLength
) {
    auto* holder = reinterpret_cast<std::shared_ptr<AsyncReqState>*>(dwContext);
    if (!holder || !(*holder)) return;

    if (dwInternetStatus == WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING) {
        delete holder;
        return;
    }

    AsyncReqState* st = holder->get();
    switch (dwInternetStatus) {
        case WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE:
        case WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE:
            st->last_status.store(dwInternetStatus, std::memory_order_release);
            if (st->op_event) SetEvent(st->op_event);
            break;
        case WINHTTP_CALLBACK_STATUS_DATA_AVAILABLE:
            if (lpvStatusInformation && dwStatusInformationLength >= sizeof(DWORD)) {
                st->bytes_info.store(*reinterpret_cast<const DWORD*>(lpvStatusInformation), std::memory_order_release);
            } else {
                st->bytes_info.store(0, std::memory_order_release);
            }
            st->last_status.store(dwInternetStatus, std::memory_order_release);
            if (st->op_event) SetEvent(st->op_event);
            break;
        case WINHTTP_CALLBACK_STATUS_READ_COMPLETE:
            st->bytes_info.store(dwStatusInformationLength, std::memory_order_release);
            st->last_status.store(dwInternetStatus, std::memory_order_release);
            if (st->op_event) SetEvent(st->op_event);
            break;
        case WINHTTP_CALLBACK_STATUS_REQUEST_ERROR:
        case WINHTTP_CALLBACK_STATUS_SECURE_FAILURE:
            st->failed.store(true, std::memory_order_release);
            st->last_status.store(dwInternetStatus, std::memory_order_release);
            if (st->op_event) SetEvent(st->op_event);
            break;
        default:
            break;
    }
}

// Reusing one async WinHTTP session keeps TCP/TLS connection pools warm while allowing race-free cancellation.
HINTERNET get_shared_winhttp_session() {
    static HINTERNET s_session = []() -> HINTERNET {
        HINTERNET h = WinHttpOpen(
            L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/124.0.0.0 Safari/537.36",
            WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
            WINHTTP_NO_PROXY_NAME,
            WINHTTP_NO_PROXY_BYPASS,
            WINHTTP_FLAG_ASYNC
        );
        if (!h) {
            h = WinHttpOpen(
                L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/124.0.0.0 Safari/537.36",
                WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                WINHTTP_NO_PROXY_NAME,
                WINHTTP_NO_PROXY_BYPASS,
                WINHTTP_FLAG_ASYNC
            );
        }
        if (h) {
            WinHttpSetTimeouts(h, 1800, 2200, 2200, 3200);
        }
        return h;
    }();
    return s_session;
}

std::string url_encode(const std::string& s) {
    static constexpr char kHex[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(s.size() * 2);
    for (unsigned char c : s) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') {
            out.push_back(static_cast<char>(c));
        } else if (c == ' ') {
            out += "%20";
        } else {
            out.push_back('%');
            out.push_back(kHex[c >> 4]);
            out.push_back(kHex[c & 15]);
        }
    }
    return out;
}

std::wstring utf8_to_wide_http(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

std::string json_id_to_string(const JsonValue* v) {
    if (!v) return {};
    if (v->is_string()) return v->as_string();
    if (v->is_number()) return std::to_string(static_cast<int64_t>(std::llround(v->as_number())));
    return {};
}

struct HttpGetResult {
    DWORD status = 0;
    std::string body;
    bool transport_error = false;
};

HttpGetResult winhttp_get_result(
    const std::wstring& host,
    const std::string& path_and_query,
    bool use_https,
    const std::wstring& extra_headers,
    const std::atomic<bool>& stop_flag,
    size_t max_bytes = 2 * 1024 * 1024
) {
    HttpGetResult res{};
    if (is_cancelled(stop_flag)) return res;

    HINTERNET hSession = get_shared_winhttp_session();
    if (!hSession) {
        res.transport_error = true;
        return res;
    }

    INTERNET_PORT port = use_https ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT;
    HINTERNET hConnect = WinHttpConnect(hSession, host.c_str(), port, 0);
    if (!hConnect) {
        res.transport_error = true;
        return res;
    }

    std::wstring path_w = utf8_to_wide_http(path_and_query);
    DWORD flags = use_https ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hReq = WinHttpOpenRequest(
        hConnect, L"GET", path_w.c_str(), nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags
    );
    if (hReq) {
        auto state = std::make_shared<AsyncReqState>();
        state->headers_w = extra_headers;
        bool cb_ready = false;
        std::shared_ptr<AsyncReqState>* cb_ctx = nullptr;
        if (state->op_event && state->cancel_event) {
            cb_ctx = new std::shared_ptr<AsyncReqState>(state);
            DWORD_PTR ctx_val = reinterpret_cast<DWORD_PTR>(cb_ctx);
            WINHTTP_STATUS_CALLBACK prev_cb = WinHttpSetStatusCallback(
                hReq,
                on_winhttp_status_callback,
                WINHTTP_CALLBACK_FLAG_ALL_COMPLETIONS | WINHTTP_CALLBACK_FLAG_HANDLES | WINHTTP_CALLBACK_FLAG_SECURE_FAILURE,
                0
            );
            if (prev_cb != WINHTTP_INVALID_STATUS_CALLBACK &&
                WinHttpSetOption(hReq, WINHTTP_OPTION_CONTEXT_VALUE, &ctx_val, sizeof(ctx_val))) {
                cb_ready = true;
            } else {
                if (prev_cb != WINHTTP_INVALID_STATUS_CALLBACK) {
                    WinHttpSetStatusCallback(hReq, nullptr, 0, 0);
                }
                delete cb_ctx;
                cb_ctx = nullptr;
            }
        }

        if (cb_ready) {
            const std::atomic<bool>* rc = tl_race_cancel;
            register_active_http(&stop_flag, rc, state);

            auto wait_for_op = [&](DWORD expected_status, DWORD timeout_ms) -> bool {
                HANDLE handles[2] = { state->op_event, state->cancel_event };
                DWORD wr = WaitForMultipleObjects(2, handles, FALSE, timeout_ms);
                if (wr != WAIT_OBJECT_0) return false;
                if (is_cancelled(stop_flag)) return false;
                if (state->failed.load(std::memory_order_acquire)) return false;
                return state->last_status.load(std::memory_order_acquire) == expected_status;
            };

            if (!is_cancelled(stop_flag)) {
                LPCWSTR hdrs = state->headers_w.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : state->headers_w.c_str();
                DWORD hdr_len = state->headers_w.empty() ? 0 : static_cast<DWORD>(-1L);
                ResetEvent(state->op_event);
                state->last_status.store(0, std::memory_order_release);
                state->failed.store(false, std::memory_order_release);

                bool sent = WinHttpSendRequest(
                    hReq, hdrs, hdr_len, WINHTTP_NO_REQUEST_DATA, 0, 0,
                    reinterpret_cast<DWORD_PTR>(cb_ctx)
                ) && wait_for_op(WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE, 4000);

                bool recvd = false;
                if (sent) {
                    ResetEvent(state->op_event);
                    state->last_status.store(0, std::memory_order_release);
                    recvd = WinHttpReceiveResponse(hReq, nullptr) &&
                            wait_for_op(WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE, 4500);
                }

                if (!recvd) {
                    if (!is_cancelled(stop_flag)) {
                        res.transport_error = true;
                    }
                } else {
                    DWORD status_sz = sizeof(res.status);
                    WinHttpQueryHeaders(
                        hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &res.status, &status_sz, WINHTTP_NO_HEADER_INDEX
                    );
                    if (res.status >= 200 && res.status < 300) {
                        while (!is_cancelled(stop_flag)) {
                            ResetEvent(state->op_event);
                            state->last_status.store(0, std::memory_order_release);
                            state->bytes_info.store(0, std::memory_order_release);
                            if (!WinHttpQueryDataAvailable(hReq, nullptr) ||
                                !wait_for_op(WINHTTP_CALLBACK_STATUS_DATA_AVAILABLE, 3500)) {
                                break;
                            }
                            DWORD avail = state->bytes_info.load(std::memory_order_acquire);
                            if (avail == 0) break;
                            if (res.body.size() + avail > max_bytes) break;

                            if (state->read_buf.size() < avail) {
                                state->read_buf.resize(avail);
                            }
                            ResetEvent(state->op_event);
                            state->last_status.store(0, std::memory_order_release);
                            state->bytes_info.store(0, std::memory_order_release);
                            if (!WinHttpReadData(hReq, state->read_buf.data(), avail, nullptr) ||
                                !wait_for_op(WINHTTP_CALLBACK_STATUS_READ_COMPLETE, 3500)) {
                                break;
                            }
                            DWORD read = state->bytes_info.load(std::memory_order_acquire);
                            if (read == 0) break;
                            res.body.append(state->read_buf.data(), static_cast<size_t>(read));
                        }
                    }
                }
            }
            unregister_active_http(state.get());
        } else {
            res.transport_error = true;
        }
        // Only this worker thread owns hReq; HANDLE_CLOSING releases cb_ctx after WinHTTP drains all callbacks.
        WinHttpCloseHandle(hReq);
    } else {
        res.transport_error = true;
    }
    WinHttpCloseHandle(hConnect);
    return res;
}

std::string winhttp_get_text(
    const std::wstring& host,
    const std::string& path_and_query,
    bool use_https,
    const std::wstring& extra_headers,
    const std::atomic<bool>& stop_flag,
    size_t max_bytes = 2 * 1024 * 1024
) {
    return winhttp_get_result(host, path_and_query, use_https, extra_headers, stop_flag, max_bytes).body;
}

template <typename TitleFn, typename DurFn>
const JsonValue* pick_matching_candidate(
    const JsonArray& arr,
    const std::string& wanted_title,
    double wanted_duration,
    TitleFn title_of,
    DurFn duration_of
) {
    std::vector<const JsonValue*> title_matches;
    for (const auto& item : arr) {
        if (!item.is_object()) continue;
        if (lyrics_is_same_track(title_of(item), wanted_title)) {
            title_matches.push_back(&item);
        }
    }
    if (title_matches.empty()) return nullptr;
    if (wanted_duration <= 0.0) return title_matches[0];

    for (const auto* item : title_matches) {
        double d = duration_of(*item);
        if (d <= 0.0 || std::abs(d - wanted_duration) <= kDurationToleranceSec) {
            return item;
        }
    }

    const JsonValue* best = title_matches[0];
    double best_diff = 1e12;
    for (const auto* item : title_matches) {
        double d = duration_of(*item);
        if (d > 0.0) {
            double diff = std::abs(d - wanted_duration);
            if (diff < best_diff) {
                best_diff = diff;
                best = item;
            }
        }
    }
    return best;
}

std::string decode_base64_utf8(const std::string& b64) {
    auto bytes = decode_base64_bytes(b64);
    if (bytes.empty()) return {};
    size_t start = 0;
    if (bytes.size() >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF) {
        start = 3;
    }
    return std::string(reinterpret_cast<const char*>(bytes.data() + start), bytes.size() - start);
}

// 1) Better Lyrics (Apple Music TTML word-timed via boidu.dev + betterlyrics.org mirror)
FetchedLyricsResult query_better_lyrics(
    const std::string& title,
    const std::string& artist,
    double duration_sec,
    const std::atomic<bool>& stop_flag
) {
    FetchedLyricsResult out{};
    if (title.empty() || artist.empty()) return out;

    std::string path = "/getLyrics?s=" + url_encode(title) + "&a=" + url_encode(artist);
    if (duration_sec > 5.0) {
        path += "&d=" + std::to_string(static_cast<int>(std::round(duration_sec)));
    }

    static const std::wstring kHosts[2] = { L"lyrics-api.boidu.dev", L"api.betterlyrics.org" };
    for (const auto& host : kHosts) {
        if (is_cancelled(stop_flag)) return out;
        HttpGetResult resp = winhttp_get_result(host, path, true, L"Accept: application/json\r\n", stop_flag);
        // Both endpoints share the same catalog; skip mirror call when primary confirms track is absent.
        if (resp.status == 400 || resp.status == 401 || resp.status == 404) return out;
        if (resp.body.empty()) {
            if (!resp.transport_error && resp.status >= 200 && resp.status < 300) return out;
            continue;
        }

        auto jv = parse_json(resp.body);
        if (!jv || !jv->is_object()) return out;
        std::string ttml = jv->get_string("ttml");
        if (ttml.empty()) return out;

        auto lines = parse_ttml_synced_lines(ttml);
        if (!lyrics_has_actual_content(lines)) return out;

        out.found = true;
        out.synced = true;
        out.provider_id = "betterlyrics";
        out.provider_name = "Better Lyrics";
        out.lines = std::move(lines);
        return out;
    }
    return out;
}

// 2) KuGou (KRC word-timed XOR + zlib deflate, with LRC fallback)
FetchedLyricsResult query_kugou(
    const std::string& title,
    const std::string& artist,
    double duration_sec,
    const std::atomic<bool>& stop_flag
) {
    FetchedLyricsResult out{};
    std::string query = artist.empty() ? title : (title + " " + artist);
    if (query.empty()) return out;

    std::string search_body = winhttp_get_text(
        L"mobilecdn.kugou.com",
        "/api/v3/search/song?format=json&keyword=" + url_encode(query) + "&page=1&pagesize=5",
        false, L"", stop_flag
    );
    auto search_json = parse_json(search_body);
    if (!search_json || !search_json->is_object()) return out;
    const auto* data = search_json->get("data");
    const auto* info = data ? data->get("info") : nullptr;
    if (!info || !info->is_array() || info->as_array().empty()) return out;

    const JsonValue* matched = pick_matching_candidate(
        info->as_array(), title, duration_sec,
        [](const JsonValue& s) { return s.get_string("songname"); },
        [](const JsonValue& s) { return s.get_number("duration", 0.0); }
    );
    if (!matched) return out;
    std::string song_hash = matched->get_string("hash");
    if (song_hash.empty()) return out;

    std::string dur_ms = (duration_sec > 0.0) ? std::to_string(static_cast<int64_t>(std::llround(duration_sec * 1000.0))) : "";
    std::string cand_body = winhttp_get_text(
        L"krcs.kugou.com",
        "/search?ver=1&man=yes&client=mobi&keyword=&duration=" + dur_ms + "&hash=" + url_encode(song_hash) + "&album_audio_id=",
        false, L"", stop_flag
    );
    auto cand_json = parse_json(cand_body);
    const auto* cands = (cand_json && cand_json->is_object()) ? cand_json->get("candidates") : nullptr;
    if (!cands || !cands->is_array() || cands->as_array().empty()) return out;

    const JsonValue* best_cand = nullptr;
    double best_score = -1e12;
    double best_diff = 1e12;
    bool found_close = false;
    for (const auto& c : cands->as_array()) {
        if (!c.is_object()) continue;
        if (json_id_to_string(c.get("id")).empty() || c.get_string("accesskey").empty()) continue;
        double cdur = c.get_number("duration", 0.0) / 1000.0;
        double score = c.get_number("score", 0.0);
        if (duration_sec > 0.0 && cdur > 0.0 && std::abs(cdur - duration_sec) <= kDurationToleranceSec) {
            if (!found_close || score > best_score) {
                found_close = true;
                best_score = score;
                best_cand = &c;
            }
        } else if (!found_close) {
            double diff = (duration_sec > 0.0 && cdur > 0.0) ? std::abs(cdur - duration_sec) : 1e9;
            if (!best_cand || diff < best_diff) {
                best_diff = diff;
                best_cand = &c;
            }
        }
    }
    if (!best_cand) return out;

    std::string cid = json_id_to_string(best_cand->get("id"));
    std::string akey = best_cand->get_string("accesskey");
    if (cid.empty() || akey.empty()) return out;

    // Try KRC (word-timed) first
    std::string krc_body = winhttp_get_text(
        L"lyrics.kugou.com",
        "/download?ver=1&client=pc&id=" + url_encode(cid) + "&accesskey=" + url_encode(akey) + "&fmt=krc&charset=utf8",
        false, L"", stop_flag
    );
    if (auto krc_json = parse_json(krc_body); krc_json && krc_json->is_object()) {
        std::string b64 = krc_json->get_string("content");
        if (!b64.empty()) {
            std::string decoded = decode_krc_payload_utf8(b64);
            auto krc_lines = parse_krc_synced_lines(decoded);
            if (lyrics_has_actual_content(krc_lines)) {
                out.found = true;
                out.synced = true;
                out.provider_id = "kugou";
                out.provider_name = "KuGou";
                out.lines = std::move(krc_lines);
                return out;
            }
        }
    }

    // Fallback to KuGou LRC
    std::string lrc_body = winhttp_get_text(
        L"lyrics.kugou.com",
        "/download?ver=1&client=pc&id=" + url_encode(cid) + "&accesskey=" + url_encode(akey) + "&fmt=lrc&charset=utf8",
        false, L"", stop_flag
    );
    if (auto lrc_json = parse_json(lrc_body); lrc_json && lrc_json->is_object()) {
        std::string b64 = lrc_json->get_string("content");
        if (!b64.empty()) {
            auto lrc_lines = parse_lrc_synced_lines(decode_base64_utf8(b64));
            if (lyrics_has_actual_content(lrc_lines)) {
                out.found = true;
                out.synced = true;
                out.provider_id = "kugou";
                out.provider_name = "KuGou";
                out.lines = std::move(lrc_lines);
                return out;
            }
        }
    }
    return out;
}

// 3) NetEase Cloud Music (YRC word-timed + LRC fallback)
FetchedLyricsResult query_netease(
    const std::string& title,
    const std::string& artist,
    double duration_sec,
    const std::atomic<bool>& stop_flag
) {
    FetchedLyricsResult out{};
    std::string query = artist.empty() ? title : (title + " " + artist);
    if (query.empty()) return out;

    const std::wstring hdrs = L"Referer: https://music.163.com/\r\n";
    std::string search_body = winhttp_get_text(
        L"music.163.com",
        "/api/cloudsearch/pc?s=" + url_encode(query) + "&type=1&offset=0&limit=5",
        true, hdrs, stop_flag
    );
    auto search_json = parse_json(search_body);
    const auto* result = (search_json && search_json->is_object()) ? search_json->get("result") : nullptr;
    const auto* songs = result ? result->get("songs") : nullptr;
    if (!songs || !songs->is_array() || songs->as_array().empty()) return out;

    const JsonValue* matched = pick_matching_candidate(
        songs->as_array(), title, duration_sec,
        [](const JsonValue& s) { return s.get_string("name"); },
        [](const JsonValue& s) {
            double ms = s.get_number("dt", s.get_number("duration", 0.0));
            return ms > 0.0 ? (ms / 1000.0) : 0.0;
        }
    );
    if (!matched) return out;
    std::string song_id = json_id_to_string(matched->get("id"));
    if (song_id.empty()) return out;

    std::string lyric_body = winhttp_get_text(
        L"music.163.com",
        "/api/song/lyric?id=" + url_encode(song_id) + "&lv=-1&tv=-1&yv=-1",
        true, hdrs, stop_flag
    );
    auto lyric_json = parse_json(lyric_body);
    if (!lyric_json || !lyric_json->is_object()) return out;

    if (const auto* yrc_obj = lyric_json->get("yrc"); yrc_obj && yrc_obj->is_object()) {
        std::string raw_yrc = yrc_obj->get_string("lyric");
        if (!raw_yrc.empty()) {
            auto yrc_lines = parse_yrc_synced_lines(raw_yrc);
            if (lyrics_has_actual_content(yrc_lines)) {
                out.found = true;
                out.synced = true;
                out.provider_id = "netease";
                out.provider_name = "NetEase";
                out.lines = std::move(yrc_lines);
                return out;
            }
        }
    }

    if (const auto* lrc_obj = lyric_json->get("lrc"); lrc_obj && lrc_obj->is_object()) {
        std::string raw_lrc = lrc_obj->get_string("lyric");
        if (!raw_lrc.empty()) {
            auto lrc_lines = parse_lrc_synced_lines(raw_lrc);
            if (lyrics_has_actual_content(lrc_lines)) {
                out.found = true;
                out.synced = true;
                out.provider_id = "netease";
                out.provider_name = "NetEase";
                out.lines = std::move(lrc_lines);
                return out;
            }
        }
    }
    return out;
}

// 4) QQ Music (synced LRC)
FetchedLyricsResult query_qqmusic(
    const std::string& title,
    const std::string& artist,
    double duration_sec,
    const std::atomic<bool>& stop_flag
) {
    FetchedLyricsResult out{};
    std::string query = artist.empty() ? title : (title + " " + artist);
    if (query.empty()) return out;

    const std::wstring hdrs = L"Referer: https://y.qq.com/\r\n";
    std::string search_body = winhttp_get_text(
        L"c.y.qq.com",
        "/soso/fcgi-bin/client_search_cp?p=1&n=5&w=" + url_encode(query) + "&format=json",
        true, hdrs, stop_flag
    );
    auto search_json = parse_json(search_body);
    const auto* data = (search_json && search_json->is_object()) ? search_json->get("data") : nullptr;
    const auto* song = data ? data->get("song") : nullptr;
    const auto* list = song ? song->get("list") : nullptr;
    if (!list || !list->is_array() || list->as_array().empty()) return out;

    const JsonValue* matched = pick_matching_candidate(
        list->as_array(), title, duration_sec,
        [](const JsonValue& s) { return s.get_string("songname"); },
        [](const JsonValue& s) { return s.get_number("interval", 0.0); }
    );
    if (!matched) return out;
    std::string songmid = matched->get_string("songmid");
    if (songmid.empty()) return out;

    std::string lyric_body = winhttp_get_text(
        L"c.y.qq.com",
        "/lyric/fcgi-bin/fcg_query_lyric_new.fcg?songmid=" + url_encode(songmid) + "&format=json&nobase64=0",
        true, hdrs, stop_flag
    );
    auto lyric_json = parse_json(lyric_body);
    if (!lyric_json || !lyric_json->is_object()) return out;

    std::string b64 = lyric_json->get_string("lyric");
    if (b64.empty()) return out;
    auto lines = parse_lrc_synced_lines(decode_base64_utf8(b64));
    if (!lyrics_has_actual_content(lines)) return out;

    out.found = true;
    out.synced = true;
    out.provider_id = "qqmusic";
    out.provider_name = "QQ Music";
    out.lines = std::move(lines);
    return out;
}

// 5) Genius (unsynced plain lyrics)
FetchedLyricsResult query_genius(
    const std::string& title,
    const std::string& artist,
    const std::atomic<bool>& stop_flag
) {
    FetchedLyricsResult out{};
    std::string query = artist.empty() ? title : (artist + " " + title);
    if (query.empty()) return out;

    std::string search_body = winhttp_get_text(
        L"genius.com",
        "/api/search/multi?q=" + url_encode(query),
        true, L"Accept: application/json\r\n", stop_flag
    );
    auto search_json = parse_json(search_body);
    const auto* resp = (search_json && search_json->is_object()) ? search_json->get("response") : nullptr;
    const auto* sections = resp ? resp->get("sections") : nullptr;
    if (!sections || !sections->is_array() || sections->as_array().empty()) return out;

    const JsonValue* song_sec = &sections->as_array()[0];
    for (const auto& s : sections->as_array()) {
        if (s.is_object() && s.get_string("type") == "song") {
            song_sec = &s;
            break;
        }
    }
    const auto* hits = song_sec->get("hits");
    if (!hits || !hits->is_array() || hits->as_array().empty()) return out;

    std::string song_path;
    for (const auto& h : hits->as_array()) {
        const auto* res = h.get("result");
        if (!res || !res->is_object()) continue;
        if (lyrics_is_same_track(res->get_string("title"), title)) {
            song_path = res->get_string("path");
            if (!song_path.empty()) break;
        }
    }
    if (song_path.empty()) return out;

    std::string html = winhttp_get_text(L"genius.com", song_path, true, L"", stop_flag, 3 * 1024 * 1024);
    auto lines = parse_genius_html_lines(html);
    if (!lyrics_has_actual_content(lines)) return out;

    out.found = true;
    out.synced = false;
    out.provider_id = "genius";
    out.provider_name = "Genius";
    out.lines = std::move(lines);
    return out;
}

// 6) LRCLIB (/api/get + /api/search fallback)
FetchedLyricsResult query_lrclib(
    const std::string& title,
    const std::string& artist,
    double duration_sec,
    const std::atomic<bool>& stop_flag
) {
    FetchedLyricsResult out{};
    if (title.empty()) return out;

    auto extract_from_item = [&](const JsonValue& item) -> bool {
        if (item.get_bool("instrumental", false)) {
            out.found = true;
            out.instrumental = true;
            out.synced = false;
            out.provider_id = "lrclib";
            out.provider_name = "LRCLIB";
            return true;
        }
        std::string sl = item.get_string("syncedLyrics");
        if (!sl.empty()) {
            auto lines = parse_lrc_synced_lines(sl);
            if (lyrics_has_actual_content(lines)) {
                out.found = true;
                out.synced = true;
                out.provider_id = "lrclib";
                out.provider_name = "LRCLIB";
                out.lines = std::move(lines);
                return true;
            }
        }
        std::string pl = item.get_string("plainLyrics");
        if (!pl.empty()) {
            std::vector<NotchLyricLine> lines;
            std::istringstream iss(pl);
            std::string ln;
            int idx = 0;
            while (std::getline(iss, ln)) {
                while (!ln.empty() && (ln.back() == '\r' || ln.back() == ' ')) ln.pop_back();
                if (!ln.empty()) lines.push_back(NotchLyricLine{ static_cast<double>(idx++), ln, {}, false });
            }
            if (lyrics_has_actual_content(lines)) {
                out.found = true;
                out.synced = false;
                out.provider_id = "lrclib";
                out.provider_name = "LRCLIB";
                out.lines = std::move(lines);
                return true;
            }
        }
        return false;
    };

    if (!artist.empty()) {
        std::string path = "/api/get?artist_name=" + url_encode(artist) + "&track_name=" + url_encode(title);
        if (duration_sec > 5.0) path += "&duration=" + std::to_string(static_cast<int>(std::round(duration_sec)));
        std::string body = winhttp_get_text(L"lrclib.net", path, true, L"Accept: application/json\r\n", stop_flag);
        if (auto jv = parse_json(body); jv && jv->is_object()) {
            if (extract_from_item(*jv)) return out;
        }
    }

    std::string q = artist.empty() ? title : (artist + " " + title);
    std::string sbody = winhttp_get_text(L"lrclib.net", "/api/search?q=" + url_encode(q), true, L"Accept: application/json\r\n", stop_flag);
    if (auto jv = parse_json(sbody); jv && jv->is_array()) {
        // Prefer synced track matching title & closest duration
        const JsonValue* best_synced = nullptr;
        double best_diff = 1e12;
        const JsonValue* best_plain = nullptr;
        for (const auto& item : jv->as_array()) {
            if (!item.is_object()) continue;
            if (!lyrics_is_same_track(item.get_string("trackName"), title)) continue;
            bool has_s = !item.get_string("syncedLyrics").empty();
            double d = item.get_number("duration", 0.0);
            double diff = (duration_sec > 5.0 && d > 0.0) ? std::abs(d - duration_sec) : 0.0;
            if (has_s) {
                if (!best_synced || diff < best_diff) {
                    best_synced = &item;
                    best_diff = diff;
                }
            } else if (!best_plain && (!item.get_string("plainLyrics").empty() || item.get_bool("instrumental", false))) {
                best_plain = &item;
            }
        }
        if (best_synced && extract_from_item(*best_synced)) return out;
        if (best_plain && extract_from_item(*best_plain)) return out;
    }
    return out;
}

FetchedLyricsResult query_single_provider(
    const std::string& pid,
    const std::string& title,
    const std::string& artist,
    double duration_sec,
    const std::atomic<bool>& stop_flag
) {
    if (pid == "betterlyrics") return query_better_lyrics(title, artist, duration_sec, stop_flag);
    if (pid == "kugou") return query_kugou(title, artist, duration_sec, stop_flag);
    if (pid == "netease") return query_netease(title, artist, duration_sec, stop_flag);
    if (pid == "qqmusic") return query_qqmusic(title, artist, duration_sec, stop_flag);
    if (pid == "genius") return query_genius(title, artist, stop_flag);
    if (pid == "lrclib") return query_lrclib(title, artist, duration_sec, stop_flag);
    return {};
}

} // namespace

FetchedLyricsResult fetch_lyrics_via_providers(
    const std::string& track_key,
    const std::string& raw_title,
    const std::string& raw_artist,
    double duration_sec,
    const std::string& provider_id,
    const std::atomic<bool>& stop_flag
) {
    FetchedLyricsResult empty_out{};
    empty_out.track_key = track_key;
    empty_out.requested_provider_id = provider_id.empty() ? "auto" : provider_id;

    std::string title = clean_lyrics_title(raw_title);
    if (title.empty()) title = raw_title;
    std::string artist = clean_lyrics_artist(raw_artist);
    if (title.empty()) return empty_out;

    // Direct single-provider mode
    if (!provider_id.empty() && provider_id != "auto") {
        FetchedLyricsResult r = query_single_provider(provider_id, title, artist, duration_sec, stop_flag);
        r.track_key = track_key;
        r.requested_provider_id = provider_id;
        return r;
    }

    // Parallel race matching autoStrategy.ts:
    // Primary race: Better Lyrics (word), KuGou (word), NetEase (word), LRCLIB (fast synced fallback).
    auto is_word_timed_result = [](const FetchedLyricsResult& r) -> bool {
        return r.found && r.synced && lyrics_has_real_word_timing(r.lines);
    };
    auto is_synced_or_inst = [](const FetchedLyricsResult& r) -> bool {
        return r.found && (r.synced || r.instrumental);
    };

    auto run_parallel_race = [&](
        const std::vector<const char*>& pids,
        auto&& should_finish
    ) -> std::vector<FetchedLyricsResult> {
        const size_t n = pids.size();
        std::vector<FetchedLyricsResult> results(n);
        std::vector<bool> done(n, false);
        std::mutex mu;
        std::condition_variable cv;
        std::atomic<bool> race_cancel{ false };
        size_t remaining = n;

        std::vector<std::thread> workers;
        workers.reserve(n);
        for (size_t i = 0; i < n; ++i) {
            const char* pid = pids[i];
            workers.emplace_back([&, i, pid]() {
                tl_race_cancel = &race_cancel;
                FetchedLyricsResult r = query_single_provider(pid, title, artist, duration_sec, stop_flag);
                tl_race_cancel = nullptr;
                {
                    std::lock_guard<std::mutex> lk(mu);
                    results[i] = std::move(r);
                    done[i] = true;
                    --remaining;
                }
                cv.notify_one();
            });
        }

        {
            std::unique_lock<std::mutex> lk(mu);
            while (remaining > 0 && !stop_flag.load(std::memory_order_acquire)) {
                auto now = std::chrono::steady_clock::now();
                if (should_finish(results, done, now)) break;
                cv.wait_for(lk, std::chrono::milliseconds(40));
            }
        }

        race_cancel.store(true, std::memory_order_release);
        abort_lyrics_http_requests(&race_cancel);
        for (auto& t : workers) {
            if (t.joinable()) t.join();
        }
        return results;
    };

    using Clock = std::chrono::steady_clock;
    bool word_grace_started = false;
    Clock::time_point word_grace_deadline{};
    bool sync_grace_started = false;
    Clock::time_point sync_grace_deadline{};

    // Indices: 0 = betterlyrics, 1 = kugou, 2 = netease, 3 = lrclib
    auto primary = run_parallel_race(
        { "betterlyrics", "kugou", "netease", "lrclib" },
        [&](const std::vector<FetchedLyricsResult>& res, const std::vector<bool>& done, Clock::time_point now) -> bool {
            if (done[0] && is_word_timed_result(res[0])) return true;

            bool any_word = (done[1] && is_word_timed_result(res[1])) || (done[2] && is_word_timed_result(res[2]));
            if (any_word) {
                if (done[0]) return true;
                if (!word_grace_started) {
                    word_grace_started = true;
                    word_grace_deadline = now + std::chrono::milliseconds(350);
                }
                return now >= word_grace_deadline;
            }

            bool any_synced = false;
            for (size_t i = 0; i < res.size(); ++i) {
                if (done[i] && is_synced_or_inst(res[i])) {
                    any_synced = true;
                    break;
                }
            }
            if (any_synced) {
                if (done[0] && done[1] && done[2]) return true;
                if (!sync_grace_started) {
                    sync_grace_started = true;
                    sync_grace_deadline = now + std::chrono::milliseconds(900);
                }
                return now >= sync_grace_deadline;
            }
            return false;
        }
    );

    if (stop_flag.load(std::memory_order_acquire)) return empty_out;

    FetchedLyricsResult best_plain_fallback{};
    for (auto& r : primary) {
        if (is_word_timed_result(r)) {
            r.track_key = track_key;
            r.requested_provider_id = "auto";
            return r;
        }
    }
    for (auto& r : primary) {
        if (is_synced_or_inst(r)) {
            r.track_key = track_key;
            r.requested_provider_id = "auto";
            return r;
        }
        if (r.found && !best_plain_fallback.found) {
            best_plain_fallback = std::move(r);
        }
    }

    // Secondary race (only when primary found no synced/instrumental lyrics): QQ Music + Genius in parallel
    auto secondary = run_parallel_race(
        { "qqmusic", "genius" },
        [&](const std::vector<FetchedLyricsResult>& res, const std::vector<bool>& done, Clock::time_point) -> bool {
            return done[0] && res[0].found && res[0].synced;
        }
    );

    if (stop_flag.load(std::memory_order_acquire)) return empty_out;

    for (auto& r : secondary) {
        if (r.found && r.synced) {
            r.track_key = track_key;
            r.requested_provider_id = "auto";
            return r;
        }
        if (r.found && !best_plain_fallback.found) {
            best_plain_fallback = std::move(r);
        }
    }

    if (best_plain_fallback.found) {
        best_plain_fallback.track_key = track_key;
        best_plain_fallback.requested_provider_id = "auto";
        return best_plain_fallback;
    }
    return empty_out;
}

void abort_lyrics_http_requests(const std::atomic<bool>* stop_flag) {
    std::vector<std::shared_ptr<AsyncReqState>> to_signal;
    {
        std::lock_guard<std::mutex> lk(active_http_mu());
        auto& v = active_http_entries();
        for (const auto& entry : v) {
            if (!stop_flag || entry.stop_flag == stop_flag || entry.race_cancel == stop_flag) {
                if (entry.state) to_signal.push_back(entry.state);
            }
        }
    }
    for (const auto& st : to_signal) {
        if (st->cancel_event) SetEvent(st->cancel_event);
    }
}

} // namespace gili
