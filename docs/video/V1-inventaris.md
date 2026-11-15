# INVENTARIS FITUR DAN BAHAN VISUAL GILI (LANGKAH V1)

Dokumen ini disusun secara baca saja (read-only) sebagai sumber kebenaran faktual untuk perencanaan kreatif (`V2`) dan pembangunan adegan Remotion (`V3` ke atas). Seluruh status dan klaim mengacu langsung pada kode sumber di repositori (commit dasar `105755c` pada branch `video-gili`), papan desain `.html` / `.dc.html`, serta tangkapan layar aplikasi pada `docs/modul-redesign/sesudah/f3/`.

Catatan metodologi dan batasan pengamatan: saat audit `V1` dijalankan pada 2026-11-15, biner hasil kompilasi tersedia di `src-tauri/target/release/gili.exe` (`21.628.416` byte), namun tidak ada proses `gili.exe` yang dijalankan secara otomatis tanpa pengawasan agar tidak mengubah visibilitas taskbar host maupun memicu konflik pintasan keyboard global. Perilaku interaksi diverifikasi dari alur kode frontend (`src/`), backend Rust Win32 (`src-tauri/src/`), papan desain, serta tangkapan layar UI nyata (`docs/modul-redesign/sesudah/f3/`).

---

## 1. Definisi Klasifikasi Status

| Label | Makna di Dokumen & Video |
|---|---|
| `BERFUNGSI` | Terimplementasi lengkap di antarmuka dan backend/penyimpanan, aman ditampilkan sebagai fitur tersedia saat ini. |
| `SEBAGIAN` | Komponen UI berjalan, namun memiliki batas teknis nyata (misal sensor estimasi korelatif, hanya untuk GPU tertentu, visualisasi non-FFT, atau penyelarasan token visual bertahap). Hanya boleh diklaim sebatas bagian yang benar-benar aktif. |
| `HANYA DESAIN` | Hanya muncul di papan mockup desain, tidak ada opsi atau fitur padanannya di aplikasi. Tidak boleh diklaim tersedia tanpa persetujuan pemilik dan label "segera hadir". |

---

## 2. Inventaris Lengkap Fitur Gili

### 2.1 Notch (Overlay Utama Atas / Bawah / Samping)

| Fitur & Perilaku | Status | Lokasi Bukti Kode / Desain | Batas & Catatan Jujur |
|---|---|---|---|
| **Keadaan Ringkas (`compact`)** berupa strip tipis (`52x7 px` horizontal / `7x52 px` vertikal saat normal) termasuk auto-compact saat browser/aplikasi dimaksimalkan | `BERFUNGSI` | `src/App.tsx` (L4925-4926, L5082-5089, L5706-5725) | Dapat dipicu kembali dengan hover `80 ms` (`startCompactHoverTimer(80)`) atau klik |
| **Keadaan Diam (`idle`) & Layar Diam Kustom 15 Widget** untuk slot kiri, tengah, kanan (`battery`, `clock`, `date`, `cpu`, `ram`, `netspeed`, `smart`, `ping`, `weather`, `todo`, `prayer`, `fps`, `notifications`, `shelf`, `none`) + Mascot Idle | `BERFUNGSI` | `src/components/ui/IdleLayoutSetting.tsx` (L25-72), `src/components/ui/IdleMascot.tsx`, `src/App.tsx` (L5032-5097) | Ukuran tinggi default `32 px` (`compact` `28 px`, `large` `36 px`), lebar adaptif |
| **Hover Peek & Klik Ekspansi** pada Notch idle/media/pomodoro/todo + auto-collapse saat kursor keluar (`350 ms`) | `BERFUNGSI` | `src/App.tsx` (L5454-5566), `startCollapseTimer(350)` | Otomatis dinonaktifkan pada mode fokus `Gaming` |
| **Keadaan Diperluas Multi-Tab (`ExpandedTab`)** dengan 13 tab dapat diatur + Settings (`quick_control`, `media_expanded`, `ai_chat`, `todo`, `mini_note`, `drop_shelf`, `pomodoro`, `water_reminder`, `prayer_reminder`, `sys_monitor`, `clipboard`, `volume_mixer`, `notif_center`, `settings`) | `BERFUNGSI` | `src/App.tsx` (L1406, L4876-4965, L5058-5067), `src/services/tabConfigService.ts` | Lebar default `680 px` (`652` compact, `740` large), tinggi `292 px` atas / `330 px` bawah |
| **Dua Bentuk Notch & Telinga Cekung SVG** (`Island` melayang kapsul vs `Dock` menempel tepi layar dengan SVG ears + 8 posisi tepi layar) | `BERFUNGSI` | `src/utils/notchGeometry.ts`, `src/components/ui/NotchSurface.tsx`, `src/components/ui/NotchEars.tsx` | 8 posisi: `top-left`, `top`, `top-right`, `left`, `right`, `bottom-left`, `bottom`, `bottom-right` |
| **Drag-and-Drop Langsung ke Notch** untuk otomatis memasukkan file ke `File Shelf` | `BERFUNGSI` | `src/App.tsx` (L5568-5605, L5682-5703) | Otomatis membuka tab `drop_shelf` setelah file dijatuhkan |
| **Notch Multi-Monitor (`SecondaryNotchApp`)** untuk menampilkan notch di monitor kedua atau beralih monitor | `BERFUNGSI` | `src/main.tsx`, `src/SecondaryNotchApp.tsx`, `src-tauri/src/lib.rs` (`get_available_monitors`, `set_target_monitor`) | Tersedia shortcut `Ctrl+Shift+M` untuk pindah monitor |
| **Animasi Sambutan Startup (`GreetingNotification`)** dengan video logo Gili gelap & terang | `BERFUNGSI` | `src/components/ui/GreetingNotification.tsx`, `public/logo-greating.mp4`, `public/gili-greating-light.mp4` | Animasi masuk 2 tahap (compact logo lalu melebar ke teks sapaan) |
| **Mode Penjaga Kamera & Mikrofon (`privacy`)** indikator aktif di idle bar | `BERFUNGSI` | `src-tauri/src/privacy.rs` (`IMFSensorActivityMonitor` Win32 + fallback Registry), `src-tauri/src/lib.rs` (`get_privacy_status`) | Deteksi aktif di taskbar maupun idle slot Notch |

### 2.2 Control Center & Sub-Halamannya

| Fitur & Perilaku | Status | Lokasi Bukti Kode / Desain | Batas & Catatan Jujur |
|---|---|---|---|
| **Slider Volume Master & Kecerahan Layar** + mode kecerahan (`auto`, `manual`, `reading`) | `BERFUNGSI` | `src/components/ui/ControlCenterPanel.tsx`, `src-tauri/src/lib.rs` (`set_master_volume`, `set_brightness`, `set_brightness_mode`) | Efek bunyi umpan balik per langkah slider (`playVolumeTick`) |
| **Submenu Wi-Fi Interaktif** (daftar jaringan, kekuatan sinyal, sambung dengan kata sandi, putus koneksi, status Ethernet) | `BERFUNGSI` | `src/components/ui/control-center/WifiSubmenu.tsx`, `src-tauri/src/connectivity.rs` | Papan desain menampilkan estimasi latency ms per SSID tambahan |
| **Submenu Bluetooth & Toggle Mobile Hotspot** | `BERFUNGSI` | `src/components/ui/control-center/BluetoothSubmenu.tsx`, `src-tauri/src/connectivity.rs` (`get_bluetooth_status`, `toggle_bluetooth`, `toggle_hotspot`) | Bergantung dukungan adapter Bluetooth / Mobile Hotspot Windows |
| **Pemilih Mode Notifikasi / Fokus** (`Normal`, `DND`, `Gaming`, `Sleep`) | `BERFUNGSI` | `src/components/ui/ControlCenterPanel.tsx` (L40-48), `src-tauri/src/windows_dnd.rs`, `src-tauri/src/toast_banners.rs` | Mengatur Windows DND & visibilitas banner |
| **Pintasan Alat Cepat & Aksi Daya** (Snipping, Clipboard, To-Do, File Shelf, Volume Mixer, Lock, Sleep, Restart, Shutdown) | `BERFUNGSI` | `src/components/ui/ControlCenterPanel.tsx`, `src-tauri/src/lib.rs` (`system_power_action`) | Menu daya menampilkan konfirmasi sebelum eksekusi |

### 2.3 Media, Lirik, dan Floating Mini Player

| Fitur & Perilaku | Status | Lokasi Bukti Kode / Desain | Batas & Catatan Jujur |
|---|---|---|---|
| **Kontrol Media Sistem Windows (SMTC)** putar/jeda, selanjutnya/sebelumnya, seek bar, cover album, dan antrean | `BERFUNGSI` | `src/components/ui/MediaExpandedPanel.tsx`, `MediaQueueView.tsx`, `src-tauri/src/lib.rs` (`smtc_action`, `smtc_seek`) | Mendukung Spotify, Chrome/YouTube, VLC, Apple Music, dan pemutar lain via Windows SMTC (hindari logo pihak ketiga di video per P4) |
| **Lirik Real-Time Multi-Provider & Karaoke Word-Fill** (6 sumber: `BetterLyrics`, `QQMusic`, `LRCLIB`, `Genius`, `Netease`, `KuGou` + offset sinkronisasi) | `BERFUNGSI` | `src/services/lyrics/index.ts`, `WordFillLyricsLine.tsx`, `src-tauri/src/media_lyrics_store.rs` | Wajib menggunakan lirik fiktif atau netral buatan sendiri di video (P4) |
| **Idle Media Pill & Idle Lyrics di Notch** menampilkan judul/artis ringkas atau baris lirik aktif di bilah atas | `BERFUNGSI` | `src/App.tsx` (L6021-6105), `src/components/ui/IdleLyrics.tsx` | Otomatis mengecil saat pause lewat timer `3000 ms` |
| **Floating Mini Player Terpisah** dengan **Mode Card** dan **Mode Bar** + lirik tersinkronisasi + magnet snap ke Notch (`check_notch_proximity`) | `BERFUNGSI` | `src/components/miniplayer/MiniPlayerApp.tsx`, `MiniPlayerCardMode.tsx`, `MiniPlayerBarMode.tsx`, `src-tauri/src/miniplayer_window.rs` | Buka/tutup cepat lewat `Ctrl+Alt+M` atau tombol dari panel media |
| **Visualizer Equalizer Media** (`AudioVisualizer.tsx`) | `SEBAGIAN` | `src/components/ui/AudioVisualizer.tsx` (L25-35), `src/index.css` (`@keyframes eqPulse`) | Bar menari sinkron terhadap status `isPlaying` SMTC memakai animasi CSS `eqPulse`, bukan pembacaan frekuensi spektrum FFT audio mentah |

### 2.4 File Shelf (Rak File & Transfer LAN HP ke Laptop)

| Fitur & Perilaku | Status | Lokasi Bukti Kode / Desain | Batas & Catatan Jujur |
|---|---|---|---|
| **Rak File Sementara (Stash, Drag-In, Drag-Out)** ke Explorer/browser/chat via `@crabnebula/tauri-plugin-drag` | `BERFUNGSI` | `src/components/ui/DropShelfPanel.tsx`, `src-tauri/src/lib.rs` (`set_shelf_drag`, `pick_files_dialog`, `copy_file_to_clipboard`) | Mendukung tarik masuk ke Notch atau pilih dialog, seret keluar, dan pratinjau |
| **Transfer File LAN P2P Lintas HP dan Laptop via QR Code** (`start_shelf_send` & `start_shelf_receive`) | `BERFUNGSI` | `src/components/ui/shelf/DropShelfTransferModal.tsx`, `src/services/shelfTransferService.ts`, `src-tauri/src/shelf_server.rs` (L1781-1885) | Menjalankan server HTTP lokal di jaringan Wi-Fi/LAN yang sama (`/d/{token}` untuk kirim ke HP, `/u/{token}` untuk terima dari HP), token berlaku `300` detik dengan progress event real-time |

### 2.5 Fitur Produktivitas, AI Chat, Pengingat, dan Notifikasi (Termasuk Fitur Tambahan di Luar Daftar Prompt)

| Fitur & Perilaku | Status | Lokasi Bukti Kode / Desain | Batas & Catatan Jujur |
|---|---|---|---|
| **AI Chat di Notch + Quick AI Chat (`Ctrl+Alt+A`)** dengan Smart Model Router (`T0/T1/T2`), BYOK di Windows Credential Manager, Capture Konteks Jendela, Notch Tools, dan Estimasi Biaya | `BERFUNGSI` | `src/components/ui/aichat/AiChatPanel.tsx`, `QuickAiChatNotchCard.tsx`, `src/services/aiRouterService.ts`, `src/services/aiNotchTools.ts`, `src-tauri/src/ai_credentials.rs`, `docs/ai-router/STATUS.md` | **Catatan sub-opsi**: mode gratis bawaan `gili-free` (`15` chat/hari) pada `src/services/giliFreeService.ts` hanya aktif jika variabel `VITE_GILI_FREE_URL` dikonfigurasi saat build |
| **To-Do List, Kalender Tenggat & Quick To-Do (`Ctrl+Alt+T`)** lengkap dengan pengingat jatuh tempo dan pengulangan | `BERFUNGSI` | `src/components/ui/TodoListPanel.tsx`, `TodoCalendarView.tsx`, `QuickTodoNotchCard.tsx`, `src/hooks/useTodoReminders.ts` | Disimpan lokal di penyimpanan aplikasi Gili (bukan sinkronisasi Google Calendar / Microsoft To Do) |
| **Timer Pomodoro Penuh** dengan kait ke tugas To-Do, pill timer saat idle, kartu alert selesai sesi, bunyi selesai, dan opsi bisu notifikasi saat fokus | `BERFUNGSI` | `src/components/ui/PomodoroPanel.tsx`, `src/hooks/usePomodoro.ts`, `src/components/ui/NotchNotifications.tsx` | 4 preset durasi & pengaturan otomatis sesi berikutnya |
| **Catat Cepat (`MiniNotePanel`) & Quick Note (`Ctrl+Shift+N`)** | `BERFUNGSI` | `src/components/ui/MiniNotePanel.tsx`, `src/App.tsx` (L5826-5849) | Mendukung pin catatan, warna kartu, dan riwayat lokal |
| **Clipboard History + OCR Ekstraksi Teks Gambar Windows** | `BERFUNGSI` | `src/components/ui/ClipboardPanel.tsx`, `src-tauri/src/lib.rs` (`read_clipboard_text`, `read_clipboard_image`, `extract_image_text`, `extract_clipboard_text`) | Memakai mesin OCR Windows (`Windows.Media.Ocr`), aman didemokan dengan teks contoh fiktif (P4) |
| **Water Tracker (Pengingat Minum Air)** dengan kapsul target harian, riwayat harian/mingguan, perayaan streak, dan toast pengingat | `BERFUNGSI` | `src/components/ui/water/*` (`WaterCapsuleView`, `WaterHistoryView`, `WaterStreakView`, `WaterSettingsView`, `WaterNotchToast`) | Semua data konsumsi tersimpan lokal (`waterService.ts`) |
| **Pengingat Jadwal Sholat & Adzan** dengan kota preset / koordinat, API Aladhan + kalkulasi fallback offline, countdown idle, dan toast waktu sholat | `BERFUNGSI` | `src/components/ui/prayer/*`, `src/services/prayerService.ts`, `public/azan2.mp3` | Catat: audio `/azan2.mp3` perlu dicek hak lisensi sebelum dipakai dalam campuran audio video (P4) |
| **Notifikasi di Notch & Notification Center** (7 varian toast: greeting, volume/brightness, clipboard, small, medium, multiline, tumpukan beruntun + riwayat notifikasi + 6 suara MP3 + upload suara kustom) | `BERFUNGSI` | `src/components/ui/NotchNotifications.tsx`, `NotificationCenterPanel.tsx`, `public/notif-sound/*.mp3`, `src/services/customSoundStorage.ts` | Klik notifikasi dapat mengaktifkan aplikasi tujuan; suara notif pihak ketiga dicek lisensinya sebelum masuk video |
| **Monitor Sistem (`SystemMonitorPanel` di Notch)** | `SEBAGIAN` | `src/components/ui/SystemMonitorPanel.tsx`, `src-tauri/src/shared_sampler.rs`, `src-tauri/src/system_monitor.rs` (L186-367) | **Kejujuran teknis (P2)**: Penggunaan CPU %, RAM (`GlobalMemoryStatusEx`), jumlah proses, proses teratas, dan Down/Up Wi-Fi Mbps adalah pembacaan OS nyata (`BERFUNGSI`). Namun `cpu_speed_ghz`, `cpu_temp_c`, variasi per-core, serta angka GPU di panel ini memakai rumus estimasi korelatif dari beban CPU (`system_monitor.rs` L321-345). Gunakan modul Dock `gpu_suhu` untuk menunjukkan sensor GPU NVIDIA NVML asli |
| **Pintasan Keyboard Global yang Dapat Disesuaikan (`shortcuts.ts`)** | `BERFUNGSI` | `src/services/shortcuts.ts` (L24-98), `KeyboardShortcutsCard.tsx` | `Ctrl+Alt+G` (Notch), `Ctrl+Alt+T` (Quick Task), `Ctrl+Shift+N` (Quick Note), `Ctrl+Shift+D` (Show/Hide), `Ctrl+Shift+M` (Ganti Monitor), `Ctrl+Alt+M` (Mini Player), `Ctrl+Alt+A` (Quick AI Chat) |

### 2.6 Taskbar Dock (`Navbar`) & Ekosistem 40 Modul

| Fitur & Perilaku | Status | Lokasi Bukti Kode / Desain | Batas & Catatan Jujur |
|---|---|---|---|
| **Gaya Taskbar Dock: `Nempel` (`anchored`) & `Melayang` (`floating`)** | `BERFUNGSI` | `src/types/navbar.ts`, `src/components/settingsWindow/navbar/NavbarShapeCard.tsx`, `src/components/navbar/NavbarDock.tsx` | Dalam mode `Solid + Anchored`, dock memakai kurva telinga SVG menyatu ke tepi layar |
| **Istilah `"Navbar Gili, auto layout"` pada Papan Desain** | `HANYA DESAIN` (Sebagai opsi pengaturan terpisah) / Perilaku bawaan lebar otomatis | `scratch/artboards_dock/artboard_852ca636-9a91-4faf-b61e-418e8df3aeea_852ca636.html` (`MINIMAL: 2 aplikasi`, `DEFAULT: 6 aplikasi`, `PENUH: 10 aplikasi, bar melebar otomatis`) | **Penyelarasan istilah P2**: Di kode aplikasi, `NavbarShape` hanya berisi `anchored` (nempel) dan `floating` (melayang). Artboard desain berjudul `auto layout` memperagakan kemampuan bar Dock **melebar otomatis mengikuti isi modul/aplikasi** dan adanya opsi **`Auto-Hide`** (`normal` / `maxsize`) di `NavbarBehaviorCard.tsx`. Video **tidak boleh** menyebut ada opsi bentuk ke-3 bernama "Mode Auto Layout" sebagai pilihan UI terpisah |
| **4 Posisi Tepi Layar & 3 Tema Ikon + Efek Pembesaran Hover (`Magnify`)** | `BERFUNGSI` | `src/types/navbar.ts`, `NavbarPositionCard.tsx`, `NavbarIconThemeCard.tsx`, `NavbarDock.tsx` | Posisi: `bottom`, `top`, `left`, `right`. Tema ikon: `fluent`, `windows`, `ios` |
| **Sembunyikan Taskbar Windows Asli + Watchdog & Kill Switch Pemulih** | `BERFUNGSI` | `src-tauri/src/taskbar_manager.rs`, `src-tauri/src/taskbar_safety.rs` (L58-259) | Proses watchdog memulihkan taskbar Windows otomatis bila Gili berhenti atau kill-switch dipicu |
| **Daftar Aplikasi Tersemat & Jendela Berjalan + Live Thumbnail Preview** | `BERFUNGSI` | `src/components/navbar/groups/PinnedAppsGroup.tsx`, `WindowPreviewCard.tsx`, `src-tauri/src/window_preview.rs`, `windows_pinned_apps.rs` | Menampilkan pratinjau jendela hidup saat hover ikon |
| **Galeri 40 Modul Taskbar (`AddModuleDialog`), Urutan Seret-dan-Lepas (`Drag-to-Reorder`), & Preset (3 Bawaan + Kustom)** | `BERFUNGSI` | `src/components/settingsWindow/navbar/AddModuleDialog.tsx`, `NavbarModulesOrderCard.tsx`, `NavbarPresetsModal.tsx`, `NavbarDock.tsx` (L151-317), `docs/modul-redesign/sesudah/f3/add_module_preview_id.png` | Preset bawaan: `Preset Fokus Kuliah`, `Preset Pantau Sistem`, `Preset Estetik Minimal`, ditambah simpan preset pengguna sendiri |

#### Audit Status Lengkap 40 Modul Taskbar (`src/modules/modules.catalog.json`)

Catatan keselarasan visual F3/F4 (terverifikasi pada `docs/modul-redesign/STATUS.md` dan screenshot `docs/modul-redesign/sesudah/f3/sheets/01_solid_normal_dpi100_scale100.png` serta `05_liquid_dark_dpi100_scale100.png`): seluruh `40` modul memiliki komponen React aktif di `src/modules/components/` lengkap dengan mode ringkas (`compact`) dan penuh (`full`) + popover, namun baru **`4` modul** yang sudah diselaraskan ke token F2 pada fase F3 (`pantau_sistem`, `jaringan`, `mode_fokus`, `sedang_diputar`), sedangkan **`36` modul lain** masih menggunakan styling generasi sebelumnya (berfungsi penuh di aplikasi, menunggu penyelarasan visual bertahap di F4). Dari sisi fungsi & sumber data nyata:

| No | ID Modul | Nama (ID) | Kategori | Sumber Data & Backend Nyata | Status Fungsional | Catatan Kejujuran (P2) |
|---|---|---|---|---|---|---|
| 01 | `acara_berikutnya` | Acara berikutnya | Produktif | `localStorage` | `BERFUNGSI` | Acara tersimpan lokal di Gili, bukan sinkronisasi kalender eksternal |
| 02 | `to_do_fokus` | To-Do fokus | Produktif | `localStorage` terhubung dengan To-Do utama | `BERFUNGSI` | Penyimpanan lokal Gili |
| 03 | `pomodoro` | Pomodoro | Produktif | `localStorage` + timer lokal | `BERFUNGSI` | Sinkron dengan sesi Pomodoro |
| 04 | `catat_cepat` | Catat cepat | Produktif | `localStorage` | `BERFUNGSI` | Catatan ringkas cepat dari Dock |
| 05 | `clipboard` | Clipboard | Produktif | `invoke("read_clipboard_text")` + listener `clipboard-update` | `BERFUNGSI` | Membaca riwayat clipboard Windows nyata |
| 06 | `water_tracker` | Water tracker | Produktif | `localStorage` via modul air | `BERFUNGSI` | Log harian lokal |
| 07 | `pantau_sistem` | Pantau sistem | Sistem | `clear_temp_files`, `trigger_task_manager` + metrik | `BERFUNGSI` | Sudah selaras token F2/F3 |
| 08 | `jaringan` | Jaringan | Sistem | `get_wifi_status`, ping listener + `fetch` uji | `BERFUNGSI` | Sudah selaras token F2/F3 |
| 09 | `baterai_daya` | Baterai & daya | Sistem | `invoke("get_system_power_info")` | `BERFUNGSI` | Data daya Windows nyata |
| 10 | `output_audio` | Output audio | Sistem | `get_audio_endpoints`, `set_default_audio_endpoint` | `BERFUNGSI` | Pindah perangkat audio Windows secara langsung |
| 11 | `desktop_virtual` | Desktop virtual | Sistem | `get_virtual_desktop_state`, `switch_to_virtual_desktop` | `BERFUNGSI` | Registry + Win32 switching Windows 10/11 |
| 12 | `mode_fokus` | Mode fokus | Sistem | `get_windows_dnd`, `set_windows_dnd`, `set_windows_banners_hidden` | `BERFUNGSI` | Sudah selaras token F2/F3 |
| 13 | `sedang_diputar` | Sedang diputar | Media & estetika | `useNavbarMediaState` (`get_current_media_state`, `smtc_action`, `smtc_seek`) | `BERFUNGSI` | Sudah selaras token F2/F3 |
| 14 | `cuaca` | Cuaca | Media & estetika | `fetchLiveWeather` (Open-Meteo API + geocoding + cache) | `BERFUNGSI` | Butuh koneksi internet untuk pembaruan |
| 15 | `jam_dunia` | Jam dunia | Media & estetika | Intl TimeZone + `localStorage` | `BERFUNGSI` | Akurat terhadap jam sistem |
| 16 | `visualizer` | Visualizer | Media & estetika | Listener `media-update` (status play/pause nyata) | `SEBAGIAN` | Merespons status putar Windows nyata, tetapi tinggi bar memakai `Math.random()` (`MediaLifestyleExtraModules.tsx` L62), bukan spektrum FFT audio nyata |
| 17 | `kalender_mini` | Kalender mini | Produktif | Render kalender interaktif bulanan | `BERFUNGSI` | Penunjuk tanggal & navigasi bulan |
| 18 | `streak_kebiasaan` | Streak kebiasaan | Produktif | `localStorage` | `BERFUNGSI` | Penghitung kebiasaan harian lokal |
| 19 | `tangkap_layar` | Tangkap layar | Produktif | `invoke("trigger_fullscreen_screenshot")` | `BERFUNGSI` | Menjalankan tangkap layar sistem |
| 20 | `peluncur_cepat` | Peluncur cepat | Produktif | `trigger_file_explorer`, `trigger_task_manager`, `localStorage` | `BERFUNGSI` | Shortcut cepat Explorer, Task Manager, Terminal, dll |
| 21 | `gpu_suhu` | GPU & suhu | Sistem | `invoke("get_gpu_telemetry")` (`gpu_telemetry.rs`) | `SEBAGIAN` | Suhu/beban/VRAM terpakai real aktif via `nvml.dll` pada GPU **NVIDIA**. Pada Intel/AMD iGPU jatuh ke WMI (`Win32_VideoController`) dengan label suhu/beban `N/A` |
| 22 | `penyimpanan` | Penyimpanan | Sistem | `invoke("get_storage_drives")`, `trigger_file_explorer` | `BERFUNGSI` | Pembacaan partisi drive Windows nyata |
| 23 | `kontrol_media` | Kontrol media | Media & estetika | `get_current_media_state`, `smtc_action` | `BERFUNGSI` | Kontrol langsung Prev/Play/Pause/Next SMTC |
| 24 | `kutipan_harian` | Kutipan harian | Media & estetika | Daftar kutipan bawaan + `localStorage` | `BERFUNGSI` | Offline |
| 25 | `privasi_kamera_mic` | Privasi kamera & mic | Sistem | `invoke("get_privacy_status")` + listener `privacy-update` | `BERFUNGSI` | Win32 MediaFoundation sensor monitor + Registry |
| 26 | `mixer_suara` | Mixer suara | Sistem | `get_master_volume`, `get_audio_sessions`, `set_app_volume`, `set_app_mute` | `BERFUNGSI` | Kontrol volume Windows per aplikasi (WASAPI) |
| 27 | `baterai_perangkat` | Baterai perangkat | Sistem | `invoke("get_bluetooth_status")` | `BERFUNGSI` | Menampilkan level baterai perangkat Bluetooth jika OS melaporkan |
| 28 | `hotspot_vpn` | Hotspot & VPN | Sistem | `get_hotspot_status`, `toggle_hotspot`, `get_vpn_status` | `BERFUNGSI` | Deteksi adaptor VPN Win32 & toggle Mobile Hotspot |
| 29 | `hitung_mundur` | Hitung mundur | Produktif | `localStorage` + preset tanggal cepat | `BERFUNGSI` | Penghitung target tanggal lokal |
| 30 | `kalkulator_konverter` | Kalkulator & konverter | Produktif | Kalkulasi ekspresi + konversi mata uang/suhu (`currencyService.ts`) | `BERFUNGSI` | Kurs via `open.er-api.com` dengan fallback offline |
| 31 | `waktu_layar` | Waktu layar | Produktif | `invoke("get_windows_screen_time")` + reset offset lokal | `SEBAGIAN` | Mengukur waktu aktif sesi Windows, bukan pelacakan durasi rinci per-aplikasi |
| 32 | `jadwal_kelas` | Jadwal kelas | Produktif | `localStorage` | `BERFUNGSI` | Jadwal tersimpan lokal |
| 33 | `text_snippet` | Text snippet | Produktif | `localStorage` + salin ke clipboard | `BERFUNGSI` | Snippet template lokal |
| 34 | `drop_zone_mini` | Drop Zone mini | Produktif | `pick_files_dialog`, `trigger_notch_action` | `BERFUNGSI` | Terhubung langsung ke File Shelf Notch |
| 35 | `suara_ambient` | Suara ambient | Media & estetika | Web Audio synthesizer prosedural (`ambientSoundEngine.ts`) | `BERFUNGSI` | Berjalan 100% lokal tanpa file suara berlisensi |
| 36 | `progres_hari` | Progres hari | Media & estetika | Perhitungan progres jam kerja / 24 jam | `BERFUNGSI` | Kalkulasi waktu real-time |
| 37 | `waktu_sholat` | Waktu sholat | Gaya hidup | Aladhan API + kalkulasi lokal (`prayerService.ts`) | `BERFUNGSI` | Sinkron dengan jadwal sholat |
| 38 | `kualitas_udara` | Kualitas udara | Gaya hidup | `fetchLiveAirQuality` (Open-Meteo Air Quality API) | `BERFUNGSI` | Butuh koneksi internet untuk pembaruan AQI |
| 39 | `check_in_mood` | Check-in mood | Gaya hidup | `localStorage` | `BERFUNGSI` | Pencatatan suasana hati harian lokal |
| 40 | `istirahat_mata` | Istirahat mata | Gaya hidup | Aturan timer 20-20-20 + `localStorage` | `BERFUNGSI` | Pengingat lokal istirahat mata |

### 2.7 Jendela Sistem Bertema (`TaskbarFlyoutApp`)

Seluruh 6 tampilan flyout dipicu melalui `toggle_taskbar_flyout` di window khusus `taskbar_flyout` serta dapat diaktifkan/nonaktifkan per jenisnya melalui flag `useGiliStartMenu`, `useGiliSearch`, `useGiliTray`, `useGiliQuickSettings`, `useGiliVolume`, `useGiliNotifications` (`src/types/navbar.ts`):

| Halaman Flyout | Status | Lokasi Bukti Kode | Catatan Jujur (P2) |
|---|---|---|---|
| **Start Menu Bertema (`StartMenuView`)** | `BERFUNGSI` | `src/components/taskbarFlyout/views/StartMenuView.tsx`, `src-tauri/src/windows_start_search.rs` (`get_start_menu_apps`, `get_start_app_icons`) | Mengindeks aplikasi Start Menu & ikon Windows asli + aplikasi tersemat |
| **Pencarian Aplikasi & Berkas Terbaru (`SearchView`)** | `BERFUNGSI` | `src/components/taskbarFlyout/views/SearchView.tsx`, `src-tauri/src/windows_start_search.rs` (`get_recent_files`) | Cari aplikasi Start Menu & file terbaru |
| **Pengaturan Cepat (`QuickSettingsView`)** | `BERFUNGSI` | `src/components/taskbarFlyout/views/QuickSettingsView.tsx`, `connectivity.rs`, `system_quick_state.rs`, `accessibility_toggles.rs` | Wi-Fi, Bluetooth, Hotspot, Airplane Mode, Battery Saver, Night Light, Aksesibilitas Windows, Kecerahan, Volume |
| **Suara & Volume Mixer + Output (`SoundOutputMixerView`)** | `BERFUNGSI` | `src/components/taskbarFlyout/views/SoundOutputMixerView.tsx`, `src-tauri/src/lib.rs`, `audio_endpoints.rs` | Mengatur endpoint output default, status Spatial Audio, master volume, dan volume per aplikasi |
| **Notifikasi, Kalender & Timer Fokus (`NotificationsCalendarView`)** | `BERFUNGSI` | `src/components/taskbarFlyout/views/NotificationsCalendarView.tsx` | Riwayat notifikasi, mode DND, kalender bulanan, dan sesi fokus terpadu |
| **Tray Latar Belakang (`TrayFlyoutView`)** | `SEBAGIAN` | `src/components/taskbarFlyout/views/TrayFlyoutView.tsx`, `src-tauri/src/tray_apps.rs` | Menampilkan daftar aplikasi latar belakang berjalan beserta ikonnya melalui Win32 `EnumProcesses` & pencocokan daftar proses populer (`KNOWN_TRAY_PROCESSES`), **bukan** membaca langsung area overflow ikon tray Explorer Windows (`Shell_TrayWnd`) |

### 2.8 Tema Solid & Liquid, Pengaturan, dan Skema Distribusi

| Fitur & Perilaku | Status | Lokasi Bukti Kode / Desain | Batas & Catatan Jujur |
|---|---|---|---|
| **Tema `Solid` vs `Liquid Glass` + Mode Gelap & Terang + Adaptif Desktop** | `BERFUNGSI` | `src/utils/frostedGlass.ts` (`PRESET_SOLID`, `PRESET_LIQUID_GLASS`), `src-tauri/src/backdrop_blur.rs` (`sync_notch_acrylic`), `src-tauri/src/navbar_window.rs` (`get_desktop_luminance`), `src/styles/taskbarTheme.css`, `src/styles/moduleTokens.css`, `src/components/ui/FrostedGlassOverlay.tsx` | Di Windows nyata, mode Liquid mengombinasikan tint kalibrasi + grain/bevel dengan Win32 Acrylic blur asli di belakang window transparan (`useNativeAcrylic`) |
| **Jendela Pengaturan Terpisah 10 Seksi (`SettingsWindowApp`)** | `BERFUNGSI` | `src/components/settingsWindow/SettingsSidebar.tsx` (`tabs`, `appearance`, `idle`, `navbar`, `general`, `notifications`, `shortcuts`, `system`, `about`, `support`), `SettingsWindowApp.tsx` | Dibagi dalam 4 kelompok: `island`, `taskbar`, `preferences`, `info` |
| **Kebijakan Fitur Dual-Channel (NSIS Free vs Store IAP `gili_taskbar_pro`)** | `BERFUNGSI` | `src-tauri/src/store_license.rs`, `src/services/taskbarProService.ts`, `TaskbarProBanner.tsx` | Versi installer NSIS (`.exe`) membuka Taskbar Dock secara gratis (`nsis_free`), sedangkan build Microsoft Store (MSIX) membatasi Taskbar Dock lewat pembelian in-app `gili_taskbar_pro`. Klaim harga/unduhan di video harus memperhatikan jalur distribusi yang disetujui pemilik |

---

## 3. Inventaris Bahan Visual, Token Desain, dan Lisensi Aset

### 3.1 Papan Desain HTML yang Ada di Repositori

| Lokasi | Jumlah & Isi | Status Kelayakan Reuse | Catatan Privasi & Hak (P4) |
|---|---|---|---|
| `UI Redesign/UI Redesain.html` | Bundler `.dc.html` berisi **21 papan desain**: To-Do (`3`), Control Center (`3`: Utama, Wi-Fi, Mode Notifikasi), File Shelf (`3`: Kosong, Berisi, Saat Diseret), Pengingat/Tenggat (`3`), Notifikasi (`3`: Auto Layout, Beruntun, Clipboard), Pomodoro (`4`), Monitor Sistem (`2`: Ringkasan, CPU) | Tinggi (berbasis React DOM + inline styles) | Memuat data dummy realistis (`KostAnil_5G`, `Maura`, `Dinda`, `Rafi`, `Telkom University`, `Tubes SIA BAB 1`) yang **WAJIB** diganti data fiktif netral sebelum dirender di video (P4) |
| `scratch/artboards_dock/` & `scratch/artboard*.html` | **18+ papan** khusus Taskbar Dock (`Navbar Gili, nempel`, `floating`, `hover`, `pengaturan`, `auto layout`, `contoh preset`, `galeri tambah modul`, `Gili Settings, Navbar`) | Tinggi untuk referensi struktur & CSS | Beberapa papan berisi CSS `radial-gradient` latar gelap/ungu-jingga yang dapat dipakai ulang |
| `scratch/board105..109_unpacked.html` | Papan UI AI Chat modern (`Hubungkan AI Modern`, `AI Chat Kosong Modern`, `Dropdown Model`) | Sedang-Tinggi | Hapus/samarkan logo model komersial jika bertentangan dengan P4 bila tidak dibutuhkan sebagai fokus |
| `ui-references/` | 4 folder referensi khusus: `Quick-todo UI/`, `water-reminder UI/` (`42..49` kapsul dark/light, streak, riwayat harian/mingguan, pengaturan), `audio output UI/`, `volume mixer/` | Tinggi (beberapa sudah didekompresi di `rendered/` dan `clean_*.html`) | Hanya sebagai acuan gaya dan struktur visual |
| `docs/modul-redesign/sesudah/f3/` | Tangkapan layar aplikasi nyata pasca-F3 (`add_module_preview_id.png`, `sheets/01_solid_normal_dpi100_scale100.png` s.d. `08_liquid_light_dpi125_scale100.png`) | Referensi verifikasi piksel | Bukti akurat kesenjangan visual sementara antara 4 modul F3 vs 36 modul F4 |

### 3.2 Token Desain Terverifikasi (Dari Kode Gili & Papan Desain)

#### A. Palet Warna & Permukaan (`src/styles/moduleTokens.css`, `src/styles/taskbarTheme.css`, `src/utils/frostedGlass.ts`, `UI Redesign/UI Redesain.html`)
- **Solid Gelap**:
  - Latar utama dock (`--taskbar-bg` / `--taskbar-surface`): `#111114` (papan Control Center Utama memakai `#000000` untuk body Notch + `#17171c` untuk kartu dalam + `#08080b` / `#101015` / `#121216` pada subkartu).
  - Permukaan kapsul modul (`--mod-surface`): `#0f0f0f` (hover `#1c1d24`, active `rgba(255, 255, 255, 0.14)`, border `rgba(255, 255, 255, 0.09)`).
  - Latar kanvas desain (`UI Redesain.html`): `#1b1b20` (gelap) dan `#faf9f5` (terang pada wrapper artboard).
- **Liquid Gelap (`[data-taskbar-theme="liquid"]`)**:
  - Preset inti (`frostedGlass.ts` `PRESET_LIQUID_GLASS`): `opacity: 0.78`, `blur: 68`.
  - Token modul (`--mod-surface`): `rgba(11, 13, 19, 0.72)`, `--mod-surface-hover`: `rgba(18, 21, 30, 0.84)`, `--mod-popover-bg`: `rgba(17, 19, 26, 0.90)`, border `rgba(255, 255, 255, 0.16)`.
- **Mode Terang (`data-taskbar-light="true"`)**:
  - Solid Terang: `--mod-surface: #ffffff`, `--mod-text: #111827`, `--mod-text-muted: #52525b`, border `rgba(15, 23, 42, 0.10)`.
  - Liquid Terang: `--mod-surface: rgba(255, 255, 255, 0.84)`, `--mod-surface-hover: rgba(241, 245, 249, 0.94)`.
- **Warna Aksen & Semantik (`NAVBAR_ACCENT_COLORS` + `moduleTokens.css` + Monitor Sistem)**:
  - Aksen primer UI: `#3882F6` / `#2563eb` (mode terang `#1d4ed8`), tint `rgba(56, 130, 246, 0.16)` hingga `0.22`.
  - Semantik status & kategori Monitor Sistem (`SystemMonitorPanel.tsx` L100-103 & `moduleTokens.css`):
    - CPU / Ok-Info: `#3882F6`
    - GPU / Aksen Ungu: `#A78BFA`
    - Wi-Fi / Ok-Hijau: `#34C3A0` (modul F2 `--mod-status-ok: #67cfa3`)
    - Memori / Peringatan: `#F5B531` (modul F2 `--mod-status-warn: #e9b95b`)
    - Bahaya / Error: `#f48f8f`

#### B. Radius, Bayangan, dan Tipografi
- **Border Radius**:
  - Kontrol dalam: `8px` (`--mod-radius-control`), Kapsul modul: `12px` (`--mod-radius-capsule`), Popover & kartu Control Center: `16px` (`--mod-radius-popover`), Dock melayang: `24px` (`--taskbar-surface-radius`), Notch diperluas: `32px` (Island penuh `32px` keempat sudut; Dock menempel atas `0 0 32px 32px`), Notch idle: `12px` hingga `16px` (`Math.round(idleHeight / 2)`), Kapsul penuh: `9999px`.
- **Box Shadow (`taskbarTheme.css`)**:
  - Inset bevel halus: `inset 0 1px 0 rgba(255, 255, 255, 0.08), inset 0 0 0 1px rgba(255, 255, 255, 0.04)`.
- **Tipografi (`moduleTokens.css`, `main.tsx`)**:
  - Keluarga font: `Inter` (`400`, `500`, `600`, `700`), skala modul `--mod-fs-xs: 0.6875rem` (`11px`), `--mod-fs-sm: 0.75rem` (`12px`), `--mod-fs-md: 0.8125rem` (`13px`), `--mod-fs-lg: 0.9375rem` (`15px`), `--mod-fs-xl: 1.25rem` (`20px`), `--mod-fs-2xl: 1.75rem` (`28px`). Gunakan `tabular-nums` pada angka metrik dan jam agar tidak bergetar.

#### C. Kurva & Durasi Animasi Nyata Aplikasi
- **Framer Motion Spring (`src/utils/iosMotion.ts`)**:
  - `smooth`: `stiffness: 322, damping: 34, mass: 1`
  - `snappy`: `stiffness: 438, damping: 36, mass: 1`
  - `bouncy`: `stiffness: 247, damping: 22, mass: 1`
  - `press`: `stiffness: 600, damping: 32, mass: 0.6`
  - Notch dynamic spring (`src/App.tsx` L5072-5074): default `stiffness: 290, damping: 24, mass: 0.76`; snappy `380 / 27 / 0.68`; bouncy `260 / 19 / 0.78`.
  - Dock icon spacing spring (`NavbarDock.tsx` L746): `stiffness: 380, damping: 34, mass: 0.6`.
- **Transisi CSS / Easing**:
  - `--mod-ease-out`: `cubic-bezier(0.22, 1, 0.36, 1)` dengan durasi `--mod-dur-fast: 150ms`, `--mod-dur-mid: 200ms`, `--mod-dur-value: 220ms`, serta dock surface transition `350ms cubic-bezier(0.22, 1, 0.36, 1)`.
  - `tabVariants` (`src/App.tsx` L5197-5212): masuk `200ms` geser X `16px` (`ease: [0.22, 1, 0.36, 1]`), keluar `80ms`.
  - Hover trigger dari `compact` ke preview/expand: `80ms`; auto-collapse setelah kursor pergi: `350ms`.

#### D. Wallpaper, Video Intro, Ikon, & Audio Bawaan
- **Wallpaper Gradien di Papan Desain (Bebas Hak Cipta, Cocok Langsung untuk Remotion)**:
  - *Dark Sapphire Glow* (`scratch/artboard78.html`): `radial-gradient(ellipse at 50% 100%, #12306a 0%, #070b16 55%, #04060c 100%)`
  - *Vibrant Glass Backdrop* (`scratch/artboard83.html`, ideal untuk memamerkan tema Liquid Glass): komposisi 5 radial gradient (`#ff7a55`, `#6155ff`, `#e24fa9`, `#19b7ff`, `#1c1d52`) di atas `linear-gradient(135deg, #3b2f7a, #4a3a9a 55%, #6a3f9c)`
  - *Notch Accent Top Glow* (`scratch/board105_unpacked.html`): `radial-gradient(90% 45% at 12% 0%, rgba(56, 130, 246, 0.25), rgba(0, 0, 0, 0) 70%)`
- **Ikon & Logo Milik Gili (`public/gili-icons/`)**:
  - `gili-icon.svg`, `gili-app-icon.svg`, `gili-app-icon-dark.svg`, beserta variasi PNG `16` hingga `512 px`. Aman penuh untuk branding video.
- **Ikon & Logo yang Terkena Batasan P4 (Hindari di Video & Thumbnail)**:
  - `public/icons/macos/*.webp` (39 ikon dari `WhiteSur-icon-theme`, berlisensi **GPL-3.0** pada `public/icons/macos/LICENSE.txt` dan menyerupai merek OS pihak ketiga).
  - `public/logo/*` (Spotify, Netflix, WhatsApp, Discord, Chrome, Instagram, dll.). Sebaiknya diganti ikon generik `lucide-react` / ikon abstrak di video perkenalan agar patuh penuh pada protokol P4.
- **Audio & Video di `public/`**:
  - `public/logo-greating.mp4` (`372.060 B`) & `public/gili-greating-light.mp4` (`315.872 B`): animasi intro logo Gili asli.
  - `public/notif-sound/*.mp3` (6 efek suara notifikasi) & `public/azan2.mp3`: asal dan lisensi berkas MP3 eksternal belum terdokumentasi di `CREDITS.md` (jangan dipakai sebagai suara video sebelum asal-usulnya dikonfirmasi atau diganti efek suara bebas royalti terverifikasi).

---

## 4. Evaluasi Kelayakan Memakai Ulang Komponen UI Gili di Remotion

### 4.1 Perbandingan Teknis: Reuse Langsung vs Adaptasi Komponen Gili vs Membangun Ulang

| Pendekatan | Kelebihan | Kendala di Remotion (`4.0.543`) | Kesimpulan |
|---|---|---|---|
| **A. Mengimpor Komponen `src/` Langsung Tanpa Adaptasi** | Kode tunggal tanpa duplikasi | **Tidak dapat langsung berjalan bersih**: mayoritas komponen memanggil `invoke()` / `listen()` Tauri (`@tauri-apps/api`), mengandalkan `localStorage`, memakai `framer-motion` (berbasis wall-clock, berisiko berkedip pada multi-tab headless Chrome Remotion), CSS `transition`/`setInterval`, serta `Math.random()` (`VisualizerNavbarModule`). Akibatnya render tidak deterministik (`P8`) | Ditolak untuk impor mentah |
| **B. Ekstrak Markup & Style Nyata + Komponen Presentasional murni + Shim Remotion** | Identik secara visual 1:1 dengan desain Gili (`hex`, radius, proporsi SVG telinga `notchGeometry.ts` & `NotchEars.tsx`, token `moduleTokens.css` & `taskbarTheme.css`, bahkan JSX subkomponen murni seperti `MediaArtworkThumb`, `WordFillLyricsLine`, `WaterCapsuleView`, `SystemMonitorPanel` setelah data di-inject lewat props), serta 100% deterministik karena seluruh gerak digerakkan oleh `useCurrentFrame()` + `spring()`/`interpolate()` Remotion | Memerlukan lapisan tipis adaptor props / data fiktif (P4) untuk mengganti `invoke()` dan menghapus `transition-all` / `animate-*` CSS agar tidak meleset antar frame | **DIREKOMENDASIKAN** |
| **C. Membangun Ulang Sepenuhnya dari Nol** | Bebas dari ketergantungan Tauri | Berisiko melenceng di proporsi telinga Notch (`NotchEars`), shadow bevel kaca, maupun detail subkomponen yang sudah matang di `UI Redesain.html` dan `src/` | Hanya dipakai untuk elemen penghubung video (kursor, teks kinetik, kerangka layar) |

### 4.2 Resep Reuse Konkret untuk Fase `V3` & `V4`

1. **Reuse langsung token & utilitas murni Gili (salin ke `video/src/theme/`)**:
   - `notchGeometry.ts` (matematika kurva SVG telinga Notch & Dock nempel), `frostedGlass.ts` (nilai `opacity` & `blur` Solid vs Liquid), `moduleTokens.css`, `taskbarTheme.css`, serta daftar parameter pegas `iosMotion.ts` (dikonversi ke `spring({ frame, fps, config: { stiffness, damping, mass } })` milik Remotion).
2. **Reuse struktur JSX komponen Gili & papan `.dc.html` dalam komponen video terisolasi (`video/src/components/`)**:
   - Gunakan struktur DOM dan nilai CSS persis dari komponen nyata (`ControlCenterPanel`, `DropShelfPanel`, `MediaExpandedPanel`, `NavbarDock`, `AddModuleDialog`, `QuickSettingsView`, `SoundOutputMixerView`) dan papan `UI Redesain.html` (terutama papan To-Do, File Shelf, Pomodoro, Monitor Sistem), dengan seluruh `data` dipasok lewat `props` deterministik dan **data contoh fiktif netral** (memenuhi P2 & P4).
   - Untuk `AudioVisualizer` / `VisualizerNavbarModule`: ganti `Math.random()` dan CSS `@keyframes eqPulse` dengan fungsi gelombang deterministik berbasis `frame` (`Math.sin(frame * ... + barIndex)`).
   - Perhatian khusus **Liquid Glass di Chromium Remotion**: karena tidak ada jendela desktop Windows DWM asli di belakang webview headless Remotion, efek `backdrop-filter: blur(48px..68px)` bekerja nyata di Remotion asalkan wallpaper kanvas (gradien `artboard83.html` atau jendela aplikasi mockup) diletakkan langsung di layer DOM di belakang Notch/Dock (`V3`).

---

## 5. Daftar Fitur dengan Nilai Jual Tertinggi untuk Video

Urutan di bawah disusun berdasarkan daya tarik visual langsung dalam `2 sampai 4 detik` di layar sekaligus keselarasan alur cerita dari **atas layar (Notch)** menuju **bawah layar (Taskbar Dock)**:

1. **Transformasi Notch Halus: Strip Ringkas -> Hover -> Panel Penuh (`52x7 px` ke `680x292 px`)**: Dalam 3 detik penonton langsung paham gagasan inti Gili di desktop Windows. Gerak pegas SVG telinga menempel (`dock`) dan kapsul melayang (`island`) sangat fotogenik.
2. **Media, Lirik Karaoke Word-Fill, & Snap Floating Mini Player**: Lirik berjalan halus di Notch lalu saat diperluas menampilkan artwork + antrean + Mini Player melayang (Bar & Card) yang bisa ditarik lepas di layar.
3. **File Shelf dengan Drag-Drop Langsung & Transfer HP-Laptop via QR Code (LAN P2P)**: Tarik file ke puncak layar untuk menyimpannya, pindai QR dari HP tanpa kabel atau akun cloud. Sangat mudah dicerna secara visual.
4. **Control Center & Quick Cards Global Shortcut (`Ctrl+Alt+A`, `Ctrl+Alt+T`, `Ctrl+Shift+N`)**: Menjadikan Notch pusat kendali instan untuk Wi-Fi, Bluetooth, Volume, Brightness, Mode Fokus, To-Do, Catatan, dan AI Chat Smart Router tanpa meninggalkan pekerjaan.
5. **Pengingat Kontekstual (Pomodoro, To-Do Deadline, Air Minum, Jadwal Sholat) + Notifikasi Ringkas Beruntun**: Memperlihatkan nilai guna harian tanpa mengganggu fokus.
6. **Taskbar Dock Adaptif (`Nempel` vs `Melayang`) + 40 Modul & Preset**: Pergeseran mulus antara gaya menempel ke tepi layar dan melayang, ditambah penyisipan modul dari Galeri `Add Module` dengan gaya Ringkas (`Icon`) atau Penuh (`Full`).
7. **6 Jendela Sistem Bertema Terpadu (Start, Search, Pengaturan Cepat, Suara & Mixer, Notifikasi & Kalender, Tray)**: Menunjukkan bahwa seluruh tepi bawah Windows ikut serasi, bukan sekadar launcher ikon biasa.
8. **Perbandingan Tema `Solid` (Gelap & Terang) vs `Liquid Glass` Bersebelahan**: Penutup visual yang kuat dan minimalis di atas latar warna-warni agar efek blur, bevel kaca, dan keterbacaan kontras terlihat nyata dalam sekejap.

---

## 6. Keputusan & Konfirmasi yang Dibutuhkan Sebelum `V2` (Brief & Storyboard)

1. **Istilah "Auto Layout" pada Taskbar Dock**: Karena `artboard_852ca636` ("auto layout") hanya studi lebar adaptif dan di kode opsinya hanya `Nempel (anchored)` serta `Melayang (floating)` plus `Auto-Hide`, apakah disetujui untuk memperkenalkan **Nempel, Melayang, Lebar Adaptif Otomatis, dan Auto-Hide** secara akurat alih-alih menyebut mode ketiga?
2. **Fitur dengan label `SEBAGIAN` (`SystemMonitorPanel` temp/GPU estimasi, `TrayFlyoutView`, `36 dari 40` modul menunggu F4)**: Apakah di video utama fokus menampilkan komponen yang **100% nyata/F3** (`CPU/RAM/Wi-Fi` Monitor Sistem, `GPU & Suhu` via modul NVML, serta `4+` modul sorotan yang sudah seragam F2 dan modul produktivitas yang matang), atau perlu penandaan khusus lain?
3. **Klaim Fitur Tambahan di Luar Daftar Prompt**: Bolehkah memasukkan **AI Chat + Smart Model Router (`Ctrl+Alt+A`)**, **Quick To-Do / Quick Note via hotkey**, dan **Multi-Monitor Notch** sebagai bagian narasi fitur unggulan Gili (karena statusnya `BERFUNGSI`), dan apakah mode **Gili AI Gratis (15/hari)** ikut disebut atau cukup **BYOK + Smart Router** saja?
4. **Konteks Distribusi / Ajakan Bertindak (`CTA`)**: Apakah video ditujukan untuk unduhan **installer gratis NSIS (`.exe`)** yang menyertakan Taskbar Dock gratis penuh, atau juga menyinggung **Microsoft Store** (yang menerapkan `gili_taskbar_pro` untuk Taskbar Dock)?
