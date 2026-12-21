# ANTIGRAVITY.md - Gili Master Brain & Execution Guardrails

Dokumen ini adalah sumber kebenaran utama (Single Source of Truth) untuk repositori **Gili** (branch aktif: `feat/taskbar-cpp-sidecar`). Jika ada konflik dengan `GEMINI.md` atau dokumentasi lama, ikuti aturan di file ini.

---

## 0. Prime Directives (Anti-Melenceng)

1. **Dilarang Menebak Simbol atau Arsitektur:** Jangan mengarang nama struct Win32, field IPC, Tauri command, atau helper yang belum diverifikasi di file target.
2. **Kunci Scope Secara Ketat:** Hanya ubah file dan baris yang langsung berkaitan dengan tugas. Dilarang melakukan refactor massal, rename variabel di luar scope, mengubah format/indentasi file yang tidak disentuh, atau "sekalian merapikan" modul lain.
3. **Dilarang Diam-Diam Mengubah Perilaku:** Jangan menghapus fitur yang sudah ada, menonaktifkan test, menambahkan `@ts-ignore` / `#[allow(warnings)]`, atau mengganti logika asli dengan mock/fallback diam-diam hanya agar build lewat.
4. **Klarifikasi Sebelum Bertindak Jika Ambigu:** Jika prompt tidak menyebut layer (misalnya "ubah tampilan Notch" tanpa jelas apakah C++ native atau React fallback/settings) atau meminta perubahan besar lintas layer, tanyakan dulu dalam 1-2 kalimat singkat sebelum mengedit kode.
5. **Deklarasi Scope di Awal:** Sebelum menjalankan tool baca/edit pertama pada setiap task, tetapkan secara ringkas: Layer Target, File Target (maksimal 2-5 file), dan apakah ada dampak ke kontrak IPC.

---

## 1. Protokol Efisiensi Token & Anti-Rescan (HARD RULES)

1. **DILARANG Full Codebase Scan:**
   - Jangan menjalankan `list_dir` rekursif ke root atau mencari file satu per satu jika file sudah terdaftar di **Bagian 3 (Matriks Routing)**.
   - Setiap pencarian teks (`grep`/search) WAJIB dibatasi ke satu subfolder spesifik (contoh: `cpp-taskbar/src/notch/`, bukan root `.`).
2. **Pisahkan Layer Native vs WebView2 (Jebakan Duplikasi):**
   - Fitur Taskbar, Notch, dan Standby memiliki implementasi di **dua tempat**: Native C++ (`cpp-taskbar/src/`) dan React (`src/components/`).
   - Pada branch `feat/taskbar-cpp-sidecar`, **UI runtime utama Taskbar, Flyouts, Popovers, Notch, dan Standby berjalan di Native C++ (`cpp-taskbar/src/`)**.
   - Folder `src/` berfungsi untuk **Settings Window, MiniPlayer, Lyrics Share, AI Chat Window, dan Bridge Sinkronisasi ke Sidecar**.
   - Jangan membaca file UI React saat memperbaiki bug render C++, dan sebaliknya, kecuali memang sedang menyinkronkan state/setting lintas layer.
3. **Baca Parsial (Line Range Only):**
   - Untuk file > 250 baris, cari dulu nama fungsi/struct/class target, lalu baca hanya rentang baris yang dibutuhkan (sekitar 40-120 baris di sekitar target).
   - Jangan membaca ulang file yang isinya sudah masuk konteks percakapan saat ini, kecuali file tersebut baru saja diubah.
4. **Blacklist Permanen (DILARANG BACA / INDEX kecuali disebut eksplisit di prompt):**
   - Arsip lama: `docs/bug-hunt/`, `tests/bug-hunt/`, `Poni_Setup/`, `wmi_test/`
   - Aset statis: `public/`, `src-tauri/icons/`, `src-tauri/crates/gili-widgets/assets/`
   - File dump/scratch: `full_app.tsx`, `temp_app.tsx`, `jsx.txt`, `scheme.txt`, `test_bt.rs`, `test_bt.exe`, `test_bt.pdb`, `src-tauri/test.rs`, `src-tauri/src/test.rs`
   - Build & lockfiles: `node_modules/`, `target/`, `dist/`, `build/`, `package-lock.json`, `Cargo.lock`
5. **Dokumentasi Referensi (Baca Hanya Jika Relevan dengan Domainnya):**
   - `docs/widgets/ARSITEKTUR.md` (hanya untuk Desktop Widgets)
   - `docs/ai-router/STATUS.md` (hanya untuk AI Router)
   - `docs/perf-baseline.md` (hanya untuk optimasi performa/RAM)
   - `docs/navbar-taskbar-fix.md` (hanya untuk perilaku AppBar/Taskbar)

---

## 2. Arsitektur 5 Layer & Alur Data

| Layer | Root Path | Stack | Peran Utama |
| :--- | :--- | :--- | :--- |
| **1. Native UI Engine** | `cpp-taskbar/src/` | C++ / Win32 / DirectComposition / D2D / HLSL | Renderer native untuk Taskbar/Dock, Flyouts, Popovers, Notch, dan Standby dengan efek Liquid Glass. Berjalan sebagai Sidecar (Named Pipe) atau In-Proc DLL (`gili_ui_dll.cpp`). |
| **2. Core Backend** | `src-tauri/src/` | Rust / Tauri | Orchestrator OS: AppBar, windowing, tray, audio/SMTC, notifikasi, hotkey, AI native tools, lisensi Store, dan jembatan IPC ke C++. |
| **3. Desktop Widgets** | `src-tauri/crates/gili-widgets/` | Rust / Direct2D | Crate mandiri untuk widget desktop native (jam, cuaca, sholat, audio FFT, iCal, system monitor). |
| **4. WebView2 UI & Bridges** | `src/` | React / TypeScript / Tailwind | Settings Window, MiniPlayer, Lyrics Share, AI Chat Window, Modules Registry, dan bridge state ke Rust/Sidecar. |
| **5. Cloud AI Proxy** | `gili-free-proxy/` | TypeScript / Cloudflare Workers | Proxy API dan manajemen kuota AI gratis (`wrangler.toml`, `schema.sql`). |

**Alur Sinkronisasi Utama:**
- **Settings/Config berubah:** `src/components/settingsWindow/` -> `src/services/*Sidecar*.ts` -> Tauri command di `src-tauri/src/taskbar_sidecar*.rs` & `native_settings_sync.rs` -> IPC (`cpp-taskbar/src/ipc/protocol.cpp`) -> Renderer C++.
- **OS Event (Volume/Tray/Notif/SMTC/Display):** Watcher di `src-tauri/src/` (atau `notch_smtc_monitor.cpp` / `flyout_os_scanner.cpp` di C++) -> `taskbar_native_feeder.rs` -> C++ UI.

---

## 3. Matriks Routing Fitur ke File (Langsung ke Target)

Gunakan tabel ini untuk melompat langsung ke file tanpa mencari folder.

| Domain / Fitur | Native C++ (`cpp-taskbar/src/`) | Rust Backend (`src-tauri/src/`) | Frontend / Bridge (`src/`) |
| :--- | :--- | :--- | :--- |
| **Entry, Lifecycle & IPC** | `main.cpp`, `sidecar_app.cpp`, `gili_ui_dll.cpp`, `ipc/pipe_client.cpp`, `ipc/protocol.cpp`, `core/json_lite.cpp`, `core/crash_guard.cpp` | `lib.rs`, `main.rs`, `inproc_ui_host.rs`, `taskbar_sidecar.rs`, `taskbar_sidecar_store.rs`, `taskbar_native_feeder.rs`, `crash_guard.rs` | `services/taskbarSidecarBridge.ts`, `services/notchSidecarBridge.ts`, `utils/crossWindowSync.ts` |
| **Rendering, Glass & Anim** | `render/dcomp_host.cpp`, `render/liquid_glass_shader.cpp`, `render/surface_glass.cpp`, `render/backdrop_capture.cpp`, `render/window_backdrop_compositor.cpp`, `render/concave_ears.cpp`, `render/icon_cache.cpp`, `core/glass_math.cpp`, `anim/spring.cpp`, `anim/easing.h` | `window_backdrop.rs`, `composition_backdrop.rs`, `backdrop_blur.rs`, `window_dock_anim.rs`, `shared_sampler.rs`, `memory_optimizer.rs` | `utils/frostedGlass.ts`, `utils/iosMotion.ts`, `utils/colorUtils.ts` |
| **Taskbar / Dock Core** | `win32/dock_window.cpp`, `win32/monitor_manager.cpp`, `win32/capture_detector.cpp`, `win32/standalone_apps.cpp`, `layout/dock_layout.cpp`, `core/dock_items.h`, `core/types.h` | `navbar_appbar.rs`, `navbar_window.rs`, `taskbar_manager.rs`, `taskbar_safety.rs`, `taskbar_hotkey.rs`, `taskbar_logger.rs`, `display_topology.rs`, `windows_pinned_apps.rs`, `window_preview.rs`, `shell_surface_toggle.rs` | `services/navbarConfigService.ts`, `services/taskbarLaunchService.ts`, `services/taskbarSidecarIconResolver.ts`, `components/navbar/NavbarDock.tsx`, `utils/dockSpacing.ts` |
| **Taskbar Modules** | `core/dock_modules.cpp`, `widgets/core_widgets.cpp`, `widgets/module_widgets.cpp`, `widgets/module_batch_1..5.cpp`, `widgets/module_icons.cpp`, `widgets/module_visuals.cpp`, `widgets/module_visuals_media.cpp`, `widgets/overlay_popups.cpp` | `taskbar_sidecar_modules.rs` | `modules/registry.ts`, `modules/modules.catalog.json`, `modules/moduleAliases.ts`, `modules/moduleComponents.ts`, `modules/components/*NavbarModule.tsx`, `services/taskbarSidecarModuleSnapshots.ts` |
| **Flyouts & Popovers** | `flyouts/flyout_window.cpp`, `flyout_ipc.cpp`, `flyout_ui.cpp`, `flyout_math.cpp`, `flyout_start.cpp`, `flyout_search.cpp`, `flyout_quick_settings.cpp`, `flyout_volume.cpp`, `flyout_tray.cpp`, `flyout_notif_calendar.cpp`, `flyout_os_scanner.cpp`, `popovers/popover_router.cpp`, `popover_common.cpp`, `popover_batch_1..5.cpp` | `taskbar_sidecar_flyouts.rs`, `taskbar_flyout.rs`, `tray_apps.rs`, `windows_tray_overflow.rs`, `windows_start_search.rs`, `windows_app_indexer.rs`, `connectivity.rs`, `accessibility_toggles.rs` | `services/navbarPopupService.ts`, `components/navbar/groups/` |
| **Notch Core, Idle & Toast** | `notch/notch_window.cpp`, `notch_ipc.cpp`, `notch_geometry.cpp`, `notch_panel_frame.cpp`, `notch_liquid_glass.cpp`, `notch_backdrop_luma.cpp`, `notch_types.h`, `notch_tab_order.h`, `notch_lucide_icons.cpp`, `notch_app_logos.cpp`, `notch_idle_styles.cpp`, `notch_idle_glyphs.cpp`, `notch_idle_media_pills.cpp`, `notch_idle_toasts.cpp`, `notch_greeting_video.cpp`, `notch_notif_banner.cpp` | `taskbar_sidecar_notch.rs`, `toast_banners.rs`, `native_osd.rs` | `services/taskbarSidecarNotchSync.ts`, `services/tabConfigService.ts`, `utils/notchGeometry.ts`, `App.tsx`, `SecondaryNotchApp.tsx` |
| **Notch Media & Lyrics** | `notch/notch_media_panel.cpp`, `notch_media_artwork.cpp`, `notch_media_math.cpp`, `notch_media_queue_view.cpp`, `notch_smtc_monitor.cpp`, `notch_artwork_fetcher.cpp`, `notch_lyrics_fetcher.cpp`, `notch_lyrics_providers.cpp`, `notch_lyrics_parsers.cpp`, `notch_lyrics_inflate.cpp`, `notch_lyrics_renderer.cpp` | `media_lyrics_store.rs`, `native_audio.rs`, `audio_endpoints.rs`, `volume_watcher.rs` | `services/lyricsService.ts`, `services/lyrics/*`, `services/artworkService.ts`, `services/mediaLyricsStore.ts` |
| **Notch AI Chat & Router** | `notch/notch_ai_chat_panel.cpp`, `notch_ai_chat_types.h`, `notch_ai_markdown.cpp` | `native_ai_chat.rs`, `native_ai_tools.rs`, `ai_credentials.rs`, `ai_quota_monitor.rs`, `http_guard.rs` | `services/aiChatService.ts`, `services/aiRouterService.ts`, `services/aiModelRegistry.ts`, `services/aiNativeSync.ts`, `services/aiNotchTools.ts`, `services/aiBackgroundStreamService.ts`, `services/giliFreeService.ts`, `components/ui/aichat/`, `gili-free-proxy/src/` |
| **Notch Produktivitas** | `notch/notch_pomodoro_panel.cpp`, `notch_todo_panel.cpp`, `notch_todo_calendar.cpp`, `notch_notes_panel.cpp`, `notch_clipboard_panel.cpp`, `notch_quick_capture.cpp`, `notch_quick_nlp.cpp`, `notch_dropshelf_panel.cpp`, `notch_drop_target.cpp` | `shelf_server.rs`, `calendar_holidays.rs`, `native_stores.rs` | `services/pomodoroService.ts`, `services/shelfService.ts`, `services/shelfTransferService.ts`, `utils/todoUtils.ts`, `utils/dateNlpParser.ts`, `utils/noteUtils.ts` |
| **Notch Lifestyle & Sistem** | `notch/notch_prayer_panel.cpp`, `notch_prayer_subviews.cpp`, `notch_prayer_celestial.cpp`, `notch_water_panel.cpp`, `notch_water_subviews.cpp`, `notch_control_panel.cpp`, `notch_control_submenus.cpp`, `notch_volume_mixer_panel.cpp`, `notch_sysmon_panel.cpp`, `notch_notif_panel.cpp`, `notch_settings_panel.cpp`, `notch_settings_color_picker.cpp` | `system_monitor.rs`, `system_hardware.rs`, `system_quick_state.rs`, `gpu_telemetry.rs`, `notification_watcher.rs`, `windows_dnd.rs`, `privacy.rs`, `native_background_services.rs` | `services/prayerService.ts`, `services/waterService.ts`, `services/weatherService.ts`, `services/systemMetricsService.ts`, `services/notificationHistoryService.ts`, `services/habitHistoryService.ts` |
| **Standby Mode** | `standby/standby_window.cpp`, `standby_ipc.cpp`, `standby_clock_view.cpp`, `standby_media_view.cpp`, `standby_weather_view.cpp`, `standby_weather_icons.cpp`, `standby_widgets_left.cpp`, `standby_widgets_right.cpp`, `standby_wheel_gesture.cpp`, `standby_render_common.cpp` | `standby_window/mod.rs`, `native_bridge.rs`, `deep_eco.rs`, `idle_watcher.rs`, `window_ops.rs` | `services/standbyService.ts`, `utils/standbyDeepEcoGuard.ts`, `components/standby/` |
| **Desktop Widgets (D2D)** | - | `desktop_widgets_bridge.rs` + crate `src-tauri/crates/gili-widgets/src/` (`d2d_host/`, `widgets/group_a..e.rs`, `providers/`, `config.rs`, `layout.rs`, `spring.rs`) | `services/desktopWidgetsService.ts`, `components/ui/settings/desktopWidgets/` |
| **Settings, Theme & Pro** | `notch/notch_settings_panel.cpp`, `notch_settings_types.h`, `core/i18n.h` | `native_settings_sync.rs`, `store_license.rs`, `style_file_dialog.rs`, `migration.rs`, `legacy_store_migration.rs`, `install_repair.rs` | `components/settingsWindow/`, `components/ui/settings/`, `services/navbarStyleShareService.ts`, `services/taskbarProService.ts`, `services/settingsResetService.ts`, `services/i18n.ts`, `services/taskbarI18n.ts`, `hooks/useGiliProLicense.ts` |
| **WebView Windows Khusus** | - | `miniplayer_window.rs`, `lyrics_share.rs`, `qr_matrix.rs` | `components/miniplayer/`, `components/lyricsShare/`, `services/lyricsShareService.ts`, `utils/lyricsCardRenderer.ts` |

---

## 4. Kontrak Sinkronisasi Lintas Layer (Anti-Desync)

Jangan pernah mengubah hanya satu sisi jika fitur menyentuh kontrak lintas proses.

### A. Menambah / Mengubah Setting Baru
Pastikan semua titik berikut sinkron:
1. TypeScript type & persistence: `src/types/` + `src/services/navbarConfigService.ts` (atau service domain terkait).
2. UI Settings: `src/components/settingsWindow/` atau `src/components/ui/settings/`.
3. TS Bridge payload: `src/services/taskbarSidecarBridge.ts` atau `taskbarSidecarNotchSync.ts`.
4. Rust Deserializer & Forwarder: `src-tauri/src/taskbar_sidecar*.rs` & `native_settings_sync.rs`.
5. C++ Struct & IPC Parser: `cpp-taskbar/src/core/types.h` (atau `notch_settings_types.h`) + `cpp-taskbar/src/ipc/protocol.cpp`.

### B. Menambah / Mengubah Taskbar Module
1. Katalog & Registry TS: `src/modules/modules.catalog.json`, `src/modules/registry.ts`, `src/modules/moduleI18n.ts`.
2. Snapshot Feeder: `src/services/taskbarSidecarModuleSnapshots.ts` & `src-tauri/src/taskbar_sidecar_modules.rs`.
3. Renderer C++: `cpp-taskbar/src/core/dock_modules.cpp` + batch terkait (`widgets/module_batch_1..5.cpp`) + popover terkait (`popovers/popover_batch_1..5.cpp`, `popovers/popover_router.cpp`).

### C. Menambah / Mengubah Tauri Command
1. Implementasi fungsi `#[tauri::command]` di modul Rust terkait.
2. Registrasi command di `invoke_handler` pada `src-tauri/src/lib.rs`.
3. Cek permission di `src-tauri/capabilities/default.json` jika memakai API/plugin baru.

### D. Sinkronisasi i18n
Jika menambah teks UI baru, perbarui kamus bahasa yang sesuai:
- Settings/App: `src/services/i18n.ts`
- Taskbar/Modules: `src/services/taskbarI18n.ts`, `src/modules/moduleI18n.ts`
- Desktop Widgets: `src/components/ui/settings/desktopWidgets/desktopWidgetsI18n.ts`
- Native C++: `cpp-taskbar/src/core/i18n.h`

---

## 5. Standar Engineering, Larangan Keras & Safety Invariants

### A. Aturan Umum & UI (WAJIB)
1. **Single Responsibility Principle (SRP):** Pecah logika kompleks ke helper/subview/modul terpisah. Jangan menumpuk ratusan baris fitur baru ke satu file god-object.
2. **LARANGAN MUTLAK IKON SPARKLE:** Jangan pernah memakai ikon `Sparkles` / `Sparkle` (dari `lucide-react` atau library mana pun), SVG sparkle custom, glyph sparkle di C++, maupun emoji sparkle di tombol, komponen, widget, atau halaman settings mana pun.
3. **Gaya Teks & Kode Bersih:**
   - Dilarang menulis komentar basa-basi, boilerplate AI, atau catatan perubahan seperti `// Added by AI`.
   - Dilarang memakai tanda baca em-dash dekoratif di teks UI, label settings, komentar, maupun dokumentasi.
   - Hindari warna dekoratif berlebihan atau badge generik yang tidak sesuai desain iOS/macOS Liquid Glass Gili.

### B. Guardrail C++ / Win32 / DirectComposition (`cpp-taskbar/`)
- **Manajemen Resource (COM/GDI):** Semua pointer COM (`ID2D1*`, `IDWrite*`, `IDComposition*`, `IDXGI*`) dan handle Win32 (`HICON`, `HBITMAP`, `HDC`) wajib dibebaskan secara deterministik (RAII / `ComPtr` / cleanup di destructor). Dilarang memory/GDI handle leak di loop render.
- **DPI & Multi-Monitor:** Selalu bedakan koordinat DIP vs physical pixels. Gunakan `monitor_manager.cpp` dan DPI monitor target; jangan hardcode asumsi 100% scale (96 DPI).
- **Thread Safety:** Semua operasi HWND, DirectComposition commit, dan manipulasi state UI harus terjadi di UI thread. Operasi jaringan (lyrics, artwork) dan IPC blocking wajib di background thread dengan sinkronisasi mutex/PostMessage yang aman.
- **Parser JSON:** Perubahan protokol IPC harus kompatibel dengan `core/json_lite.cpp` (pastikan escaping string UTF-8 dan angka valid).

### C. Guardrail Rust / Tauri (`src-tauri/`)
- **Taskbar Safety Invariant:** Jangan pernah merusak mekanisme pemulihan taskbar bawaan Windows di `taskbar_safety.rs` dan `crash_guard.rs`. Jika aplikasi crash atau keluar tidak normal, taskbar Windows wajib kembali tampil.
- **Error Handling:** Hindari `.unwrap()` dan `.expect()` pada operasi OS, IPC, file I/O, atau network di kode produksi. Kembalikan `Result` atau tangani fallback dengan log yang jelas.
- **Non-Blocking:** Jangan jalankan operasi blocking (HTTP, scan disk, WMI, COM berat) langsung di main thread Tauri.

### D. Guardrail React / TypeScript (`src/`)
- **Strict Typing:** Hindari `any` baru. Perbarui interface di `src/types/` atau file types lokal.
- **Lifecycle Cleanup:** Setiap `addEventListener`, `setInterval`, `requestAnimationFrame`, dan Tauri `listen()` wajib memiliki cleanup di `useEffect`.
- **Persistence & A11y:** Gunakan `utils/debouncedStoreSave.ts` untuk penyimpanan yang sering berubah (slider/color picker). Hormati `hooks/usePrefersReducedMotion.ts` dan `hooks/useSystemTextScale.ts`.

---

## 6. Alur Eksekusi & Matriks Verifikasi

Setiap perubahan kode wajib ditutup dengan verifikasi sesuai layer yang disentuh (jangan jalankan seluruh test suite repo jika tidak perlu):

| Layer yang Diubah | Perintah / Target Verifikasi Wajib |
| :--- | :--- |
| **C++ (`cpp-taskbar/`)** | Jalankan build via `cpp-taskbar/scripts/build.ps1`. Jika menyentuh core/math/module render, jalankan target test `cpp-taskbar/tests/unit_tests.cpp` atau `module_render_autotest.cpp`. |
| **Rust Core (`src-tauri/src/`)** | Jalankan `cargo check` di folder `src-tauri/`. |
| **Desktop Widgets (`gili-widgets`)** | Jalankan `cargo check` / `cargo test` untuk crate `gili-widgets`. |
| **TypeScript / React (`src/`)** | Jalankan `npx tsc --noEmit`. Jika menyentuh logic util/service yang punya unit test, jalankan test terkait di `tests/` (`appLogoResolver.test.ts`, `dateNlp.test.ts`, `shortcuts.test.ts`, `waterService.test.ts`). |
| **Cloudflare Proxy (`gili-free-proxy/`)** | Cek typecheck TypeScript di folder `gili-free-proxy/`. |
| **E2E / Integration (Opsional/Besar)** | Hanya jalankan `scripts/test-automation.mjs` jika diminta atau saat mengubah alur inti taskbar/notch. |

**Format Laporan Akhir Setelah Edit:**
- Ringkas maksimal 5-8 baris: File yang diubah, akar masalah & perbaikan (1 kalimat per file), dan hasil verifikasi build/check. Tanpa narasi panjang.

---

## 7. Protokol Handover Sesi Chat (Hemat Token Jangka Panjang)

Jika sesi chat melewati 15 giliran atau mulai berpindah fitur:
1. Jangan lanjutkan di chat yang sudah membengkak.
2. Minta agen membuat blok **Handover** maksimal 8 poin:
   - Status saat ini (selesai vs belum)
   - Daftar file yang sudah diubah
   - Keputusan teknis / perubahan kontrak IPC
   - Bug/edge-case tersisa & langkah berikutnya
3. Buka chat baru dan tempel blok Handover tersebut sebagai prompt pembuka.