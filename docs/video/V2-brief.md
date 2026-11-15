# BRIEF KREATIF & STORYBOARD VIDEO PERKENALAN GILI (V2 - TIKTOK 9:16 - GERBANG KERAS)

Brief ini disusun khusus untuk target **TikTok vertikal (`9:16`, `1080 x 1920 px`)**, memakai **gaya bahasa Gen Z Jaksel yang santai dan gak kaku** pada seluruh teks layar maupun deskripsi, serta mengunci **aturan mutlak UI asli Gili 100% tanpa membuat UI baru**.

**Status Dokumen**: Menunggu review & kunci dari pemilik (`LANJUT V3` atau `lanjut`). Belum ada adegan Remotion (`V3`/`V4`) yang dibangun di tahap ini.

---

## MANDAT WAJIB PEMILIK (`2026-11-15`)

Tiga arahan utama pemilik yang berlaku penuh pada brief ini hingga render final:
1. **Format Utama TikTok `9:16` (`1080 x 1920 px`)**: Didesain *native* untuk layar HP vertikal TikTok (bukan video horizontal yang dipaksa kecil di tengah layar).
2. **Aturan Ketat Kesamaan UI 100% (`ZERO UI BARU`)**:
   - **Dilarang keras mendesain ulang, menyederhanakan, atau menggambar UI rekaan baru** untuk keperluan video.
   - Setiap layar Gili di video **WAJIB memakai komponen JSX, kelas Tailwind, token CSS, SVG ikon, proporsi, padding, warna, shadow, radius, dan tata letak asli dari kode `src/` serta artboard resmi Gili** (`src/styles/moduleTokens.css`, `src/styles/taskbarTheme.css`, `UI Redesign/UI Redesain.html`, `scratch/artboard78.html`, `scratch/artboard83.html`, `scratch/artboards_dock/`).
   - Untuk UI yang lebih lebar dari zona aman 868 px (seperti **Taskbar Dock** penuh atau dialog **Add Module** / **Settings**), UI tetap dirender **100% utuh sesuai bentuk aslinya**, lalu ditampilkan lewat **gerakan kamera halus (zoom-out, pan horizontal, atau scroll pan vertikal)** agar tetap jelas di layar HP tanpa mengubah struktur UI Gili sedikit pun.
   - Penyesuaian yang diizinkan di dalam komponen UI asli **hanya** mengganti isi teks pribadi/hak cipta dengan data fiktif netral demi aturan P4 (`WiFi-Studio-5G`, `"Layar Tenang - Studio Gili"`, `"Brief_Desain.pdf"`, jadwal & nama contoh netral) tanpa menyentuh layout maupun styling komponennya.
3. **Bahasa Caption & Deskripsi Gen Z Jaksel**: Seluruh teks di layar (*on-screen kinetic text*), subtitle, deskripsi adegan, dan caption postingan memakai bahasa **Gen Z Jaksel yang santai, natural, to-the-point, dan gak kaku**, sementara label bawaan di dalam UI Gili tetap **100% asli aplikasi**.

---

## 1. Penonton dan Platform

### Target Penonton TikTok
- Pengguna Windows 11/10 (mahasiswa, pekerja kreatif, developer, pencinta *desk setup* estetik) yang aktif scroll TikTok mencari cara bikin tampilan Windows lebih *clean*, rapi, dan fungsional tanpa ganti OS.

### Paket Varian Keluaran
| Varian | Rasio & Resolusi | FPS | Durasi | Platform | Fungsi |
|---|---|---|---|---|---|
| **Video Utama (`TikTok9x16`)** | `9:16` (`1080 x 1920 px`) | `60 fps` (atau `30 fps`) | **`96 detik`** (`5.760 frame`) | **TikTok**, Reels, Shorts | Full showcase santai dari Notch atas layar sampai Taskbar Dock bawah + 40 modul + 6 flyout + Solid vs Liquid. |
| **Cutdown Cepat (`TikTok30s`)** | `9:16` (`1080 x 1920 px`) | `30 fps` / `60 fps` | `30 detik` | TikTok FYP / Reels | Highlight kilat 30 detik fitur paling nge-hook buat penonton dengan tempo super cepat. |
| **Teaser (`TikTok15s`)** | `9:16` (`1080 x 1920 px`) | `30 fps` | `15 detik` | Iklan pendek / pinned post | Hook cepat 15 detik: masalah desktop -> Notch -> File Shelf QR -> Dock + Liquid -> CTA bio. |
| **Cadangan Horizontal (`Desktop16x9`, Opsional)** | `16:9` (`1920 x 1080 px`) | `60 fps` | `96 detik` | Website / GitHub *(jika dibutuhkan)* | Render dari himpunan komponen asli yang sama via prop `format="16x9"`. |

---

## 2. Alur Cerita (`a` sampai `j`) - Vibes Gen Z Jaksel, Tetap UI Asli 100%

Narasi ngalir mulus secara fisik dari **ujung atas layar (Notch)** terus turun sampai ke **ujung bawah layar (Taskbar Dock)**:

- **a. Hook (`00:00 - 00:04`, 4 dtk)**: Gak pakai intro panjang. Detik ke-1 langsung *call-out* desktop Windows yang berantakan, lalu kapsul hitam Notch asli Gili nongol di atas layar: *"Desktop Windows lo masih berantakan gini? Bikin jadi clean pake Gili."*
- **b. Notch: Ringkas, Hover, Diperluas (`00:04 - 00:11`, 7 dtk)**: Kapsul `compact` asli (`52 x 7 px`) di-zoom makro biar kelihatan jelas di HP. Pas kursor nyentuh, langsung respon `80 ms` dan mekar pakai `smoothSpring` (`680 x 292 px`, radius `32 px`) menggunakan komponen Notch asli dari `src/App.tsx` & `NotchSurface.tsx` (plus sebut bisa dipasang di atas atau bawah layar).
- **c. Control Center & System Monitor (`00:11 - 00:18`, 7 dtk)**: Pakai tampilan asli `ControlCenterPanel.tsx` & `SystemMonitorPanel.tsx`. Dari toggle Wi-Fi, Bluetooth, brightness, mode fokus, langsung geser kamera halus ke grafik real CPU (`28%`), RAM (`54%`), dan jaringan.
- **d. Media, Lirik & Mini Player (`00:18 - 00:27`, 9 dtk)**: Pakai komponen asli `MediaExpandedPanel.tsx`, `WordFillLyricsLine.tsx`, lalu beralih ke `MiniPlayerApp.tsx` (`MiniPlayerBarMode` / `MiniPlayerCardMode`). Lagu contoh fiktif `"Layar Tenang - Studio Gili"` dengan lirik buatan sendiri jalan sinkron, terus nyusut jadi Mini Player ringkas biar kerjaan tetep lega.
- **e. File Shelf P2P Laptop dan HP (`00:27 - 00:36`, 9 dtk)**: Pakai panel asli `DropShelfPanel.tsx` & `DropShelfTransferModal.tsx`. Tarik berkas contoh `"Brief_Desain.pdf"` ke notch `drop_shelf`, keluar QR code LAN Wi-Fi lokal asli Gili (`/d/{token}` & `/u/{token}`), scan dari HP dan file langsung masuk 100% tanpa kabel atau upload cloud.
- **f. Pengingat & Quick To-Do (`00:36 - 00:43`, 7 dtk)**: Pakai `WaterNotchToast.tsx` / `NotchNotifications.tsx` & `QuickTodoNotchCard.tsx`. Toast pengingat minum air dan quick to-do checklist muncul ringkas di Notch, lalu kamera **meluncur vertikal ke bawah layar** ngenalin Taskbar Dock.
- **g. Taskbar Dock: Gaya, Galeri 40 Modul, Preset & Urutan (`00:43 - 01:00`, 17 dtk, 2 adegan)**:
  - **S07 (`6 dtk`)**: Pakai `NavbarDock.tsx` + preview `NavbarShapeCard.tsx` & `NavbarBehaviorCard.tsx`. Tunjukin transisi real dari **Nempel (`anchored`)** ke **Melayang (`floating`)**, sambil nunjukin **lebar dock yang auto-resize ngikutin jumlah app** (`2 -> 6 -> 10` app seperti `artboard_852ca636`) pakai pan kamera horizontal yang halus, plus **Auto-Hide**.
  - **S08 (`11 dtk`)**: Pakai modal **Add Module asli 100%** (`AddModuleDialog.tsx`, sama persis dengan UI 5 pill tab `Semua 40`, `Productivity 16`, `System 12`, `Media & Aesthetic 8`, `Lifestyle 4`, dan kartu `Icon | Full | + Add`), `NavbarPresetsModal.tsx`, dan `NavbarModulesOrderCard.tsx` (drag-to-reorder). Kamera melakukan pan pelan nyorot 4 modul asli di Dock: `SystemNavbarModule` (`Pantau Sistem`), `GpuTempNavbarModule` (`GPU & Suhu` NVML), `AudioOutputPanel` (`Output Audio`), dan `PomodoroNavbarModule`.
- **h. 6 Jendela Sistem Bertema (`01:00 - 01:12`, 12 dtk)**: Pakai komponen asli `TaskbarFlyoutApp.tsx`: `StartMenuView`, `SearchView`, `TrayFlyoutView`, `QuickSettingsView`, `SoundOutputMixerView`, dan `NotificationsCalendarView`. Karena ukuran asli tiap flyout memang ramping & vertikal (`~360-440 px`), keenamnya tampil **100% utuh persis aslinya** diperbesar bersih di layar HP masing-masing `2.0 detik`!
- **i. Solid vs Liquid Glass (`01:12 - 01:21`, 9 dtk)**: Pakai susunan asli **`scratch/artboard83.html`** yang di desain resminya **memang sudah menumpuk vertikal**: **Solid** (hitam pekat, kontras maksimal, hemat daya) di atas, **Liquid** (kaca bening blur + highlight atas) di tengah, dan **Ikut notch** di bawah! Kamera cukup pan halus tanpa perlu ubah desain UI apa pun.
- **j. Ekstra Cerdas & Penutup (`01:21 - 01:36`, 15 dtk, 2 adegan)**:
  - **S11 (`7 dtk`, Opsional)**: Pakai `QuickAiChatNotchCard.tsx` (`Ctrl+Alt+A`, `520 px` muat penuh di zona aman HP) + tampilan multi-monitor asli `MonitorSelector.tsx` / dual-screen. *(Jika pemilik pilih dipadatkan tanpa S11, total durasi disesuaikan ke `90 dtk` pas).*
  - **S12 (`8 dtk`)**: Desktop super clean dengan Notch atas & Dock bawah asli, logo SVG resmi `public/gili-icons/gili-icon-small.svg`, satu kalimat penutup, dan CTA santai cek link bio / pin komentar.

---

## 3. Peta Sumber UI Asli 100% & Daftar Adegan (`96 Detik` @ `60 fps`)

**Total Terhitung**: **`96 detik` = `5.760 frame` pada `60 fps`** *(atau `90 detik` / `5.400 frame` jika `S11` tidak ikut)*.

### Ringkasan Perhitungan Durasi per Bagian
| Bagian | Kode Adegan | Durasi (detik) | Frame (`60 fps`) | Persentase |
|---|---|---|---|---|
| 1. Hook & Notch Inti | `S01` - `S02` | `11 dtk` | `660 frame` | `11.5%` |
| 2. Ekosistem Notch Atas (Kendali, Media, Shelf, Reminder) | `S03` - `S06` | `32 dtk` | `1.920 frame` | `33.3%` |
| 3. Ekosistem Taskbar Dock Bawah (Gaya, 40 Modul, 6 Flyout) | `S07` - `S09` | `29 dtk` | `1.740 frame` | `30.2%` |
| 4. Tema, Ekstra Cerdas & Penutup CTA | `S10` - `S12` | `24 dtk` | `1.440 frame` | `25.0%` |
| **Total Video Utama (`TikTok9x16`)** | **`S01` - `S12`** | **`96 dtk`** | **`5.760 frame`** | **`100.0%`** |

---

### Tabel Shot List Rinci (`9:16` `1080 x 1920`, UI Asli Gili 100%, Copy Gen Z Jaksel)

| ID | Waktu & Durasi | Sumber UI Asli Gili (Wajib Sama 100%) | Framing Kamera `9:16` & Animasi | Teks Layar (Gen Z Jaksel, Kata demi Kata) | Transisi & Efek Suara (SFX) |
|---|---|---|---|---|---|
| **S01** | `00:00 - 00:04`<br>`4 dtk` (`240f`) | Frame desktop Windows + taskbar lama meredup, lalu `NotchSurface.tsx` keadaan `compact` (`52 x 7 px`) dari `src/App.tsx`. | Desktop utuh sedikit redup; *snap zoom-in* (0.96 -> 1.04) fokus ke tepi atas muncul kapsul Notch asli. | `Desktop Windows lo masih berantakan gini?`<br>*(detik 2.0)* **Bikin jadi clean pake Gili.** | **Transisi:** Match zoom ke atas. **SFX:** Sub-bass drop halus + soft pulse di 2.0s. |
| **S02** | `00:04 - 00:11`<br>`7 dtk` (`420f`) | `NotchSurface.tsx`, `NotchEars.tsx`, `PanelNavHeader.tsx`, dan state Notch `compact -> hover (80ms) -> expanded (680x292 r32)` dari `src/App.tsx`. | Makro Notch asli (`skala ~1.20x` muat pas lebar aman `868 px`) + kursor animasi + *tilt-down* +30 px pas panel mekar via `smoothSpring`. | Eyebrow: **NOTCH ATAS LAYAR**<br>**Standby super slim. Hover dikit, langsung kebuka smooth.** | **Transisi:** Slide tab internal `200 ms`. **SFX:** Tactile hover tick (`5.0s`), spring pop open (`6.4s`). |
| **S03** | `00:11 - 00:18`<br>`7 dtk` (`420f`) | `ControlCenterPanel.tsx`, `IosTile.tsx`, `IosSlider.tsx`, lalu `SystemMonitorPanel.tsx` (CPU/RAM/Wi-Fi). | Notch terbuka `1.20x` utuh; pan horizontal pelan dari ubin toggle kiri ke sparkline CPU/RAM kanan biar semua angka kebaca jelas di HP. | Eyebrow: **CONTROL CENTER**<br>**Atur Wi-Fi, volume, sampai cek CPU & RAM? Tinggal klik di atas.** | **Transisi:** Klik tab Media (`slide 200 ms`). **SFX:** 2x switch clicks (`12.4s`, `14.0s`), tab blip (`15.2s`). |
| **S04** | `00:18 - 00:27`<br>`9 dtk` (`540f`) | `MediaExpandedPanel.tsx`, `WordFillLyricsLine.tsx`, `AudioVisualizer.tsx`, dan `MiniPlayerApp.tsx` (`MiniPlayerBarMode`). | Zoom-in ke blok lirik & equalizer saat play lagu fiktif, lalu mundur (`1.06 -> 0.98`) pas UI menciut jadi Mini Player asli di detik `24`. | Eyebrow: **MEDIA & MINI PLAYER**<br>**Lirik jalan bareng lagunya. Mau fokus? Tinggal shrink jadi Mini Player.** | **Transisi:** Drag file contoh dari kanan masuk ke Notch. **SFX:** Play chime (`19.0s`), collapse whoosh (`24.0s`). |
| **S05** | `00:27 - 00:36`<br>`9 dtk` (`540f`) | `DropShelfPanel.tsx` (keadaan `drop_shelf`) + `DropShelfTransferModal.tsx` (QR LAN lokal `shelf_server.rs`). | Notch QR kode asli di bagian atas, lalu kamera *tilt-down* ke halaman web terima berkas `/d/{token}` asli pada preview layar HP di bawahnya. | Eyebrow: **FILE SHELF QR**<br>**Kirim file laptop ke HP tinggal drag ke atas & scan QR. No ribet, no cloud.** | **Transisi:** Panel Shelf tutup -> toast notif turun. **SFX:** Drop lock (`28.2s`), QR chime (`30.4s`), done bell (`34.2s`). |
| **S06** | `00:36 - 00:43`<br>`7 dtk` (`420f`) | `WaterNotchToast.tsx`, `NotchNotifications.tsx`, dan `QuickTodoNotchCard.tsx`. | Tampilan asli toast & Quick To-Do di atas (`y: 440-960`), lalu di `500 ms` akhir kamera **sapu vertikal turun menyusuri wallpaper** ke Dock bawah. | Eyebrow: **REMINDER & TO-DO**<br>**Notif pengingat & quick to-do, auto muncul pas lo butuh.** | **Transisi:** Sapuan kamera vertikal ke bawah layar. **SFX:** Notif ping (`36.8s`), checkbox pop (`39.8s`), sweep whoosh (`42.5s`). |
| **S07** | `00:43 - 00:49`<br>`6 dtk` (`360f`) | `NavbarDock.tsx` + gaya `anchored` / `floating` (`NavbarShapeCard.tsx`) & lebar adaptif 2->6->10 ikon (`artboard_852ca636`) + Auto-Hide (`NavbarBehaviorCard.tsx`). | Karena Dock asli melebar horizontal, kamera Zoom `1.25x` + *horizontal glide* halus menyusuri Dock sambil nunjukin telinga cekung Nempel vs Melayang & Auto-Hide. | Eyebrow: **GILI TASKBAR DOCK**<br>**Mau style nempel atau floating? Lebarnya auto ngepasin app lo.** | **Transisi:** Modal Add Module asli naik. **SFX:** Dock snap (`44.2s`), accordion ticks (`46.0-47.8s`). |
| **S08** | `00:49 - 01:00`<br>`11 dtk` (`660f`) | Modal **`AddModuleDialog.tsx`** asli 100% (4 kategori + card `Icon / Full / + Add`), `NavbarPresetsModal.tsx`, `NavbarModulesOrderCard.tsx`, plus `SystemNavbarModule`, `GpuTempNavbarModule`, `AudioOutputPanel`, `PomodoroNavbarModule`. | 49-54s: Frame menampilkan UI asli `AddModuleDialog` apa adanya dengan *camera scroll/pan* halus melintasi kartu. 54-60s: Zoom & *pan* melintasi kapsul aktif di Dock bawah. | `49s`: **Ada 40 modul siap pasang. Tinggal pilih preset, drag urutan, langsung jadi.**<br>`54s`: **Pantau CPU, suhu GPU, audio, sampai Pomodoro di satu bar.** | **Transisi:** Klik Start di Dock kiri. **SFX:** Grid shuffle (`50.5s`, `52.0s`), snap pops (`54.5s`, `57.0s`). |
| **S09** | `01:00 - 01:12`<br>`12 dtk` (`720f`) | Seluruh 6 view asli `src/components/taskbarFlyout/views/`: `StartMenuView`, `SearchView`, `TrayFlyoutView`, `QuickSettingsView`, `SoundOutputMixerView`, `NotificationsCalendarView`. | Setiap flyout asli (`~360-440 px`) tampil **utuh 100% tanpa crop/ubah layout**, diperbesar bersih (`1.5x`) satu per satu tiap `2.0 dtk` di zona tengah aman. | Label cepat: **Start / Search / Tray / Quick Settings / Mixer / Kalender**<br>**Start, Search, Tray, Quick Settings, Mixer, sampai Kalender: semuanya nyatu.** | **Transisi:** Wipe membuka perbandingan Solid vs Liquid. **SFX:** 6 micro UI pops sinkron beat 100 BPM. |
| **S10** | `01:12 - 01:21`<br>`9 dtk` (`540f`) | Tampilan asli **`scratch/artboard83.html`** & `taskbarTheme.css` (`Solid`, `Liquid`, dan `Ikut notch` di atas wallpaper gradien `artboard83`). | Susunan asli `artboard83` yang bertingkat vertikal (Solid di atas, Liquid di tengah, Ikut notch di bawah) tampil asli dengan pan kamera pelan ke kiri-kanan memperlihatkan kilau kaca & blur. | **Tim Solid yang pekat & ringan, atau tim Liquid Glass yang bening estetik?** | **Transisi:** Fade ke latar Obsidian Sapphire bersih. **SFX:** Glass shimmer lembut (`74.5s`, `77.5s`). |
| **S11** | `01:21 - 01:28`<br>`7 dtk` (`420f`) | *(Opsional)* `QuickAiChatNotchCard.tsx` (`520 px`, `Ctrl+Alt+A`) + `MonitorSelector.tsx` & dual-monitor Notch preview. | Kartu asli `QuickAiChat` (`520 px` muat utuh!) di zona atas-tengah, lalu *zoom-out* lembut memperlihatkan Notch aktif pada dua monitor. | Eyebrow: **AI SHORTCUT & DUAL MONITOR**<br>**Tekan Ctrl+Alt+A langsung keluar AI Chat. Setup multi-monitor juga aman.** | **Transisi:** Menciut tenang ke penutup. **SFX:** Keystroke click (`81.5s`) + synth swell (`85.0s`). |
| **S12** | `01:28 - 01:36`<br>`8 dtk` (`480f`) | `NotchSurface.tsx` (`compact` di atas) + `NavbarDock.tsx` (di bawah zona aman) + logo vektor resmi `public/gili-icons/gili-icon-small.svg`. | Desktop bersih simetris di tengah zona aman `x: 72..940, y: 220..1560`, diam mantap di 2.5 detik terakhir supaya CTA gampang dibaca. | **Gili**<br>**Dari notch atas sampai taskbar dock bawah. Setup Windows lo, naik level.**<br>CTA: **Mau cobain di Windows lo? Cek link di bio atau pin komentar.** | **Akhir:** Fade to black `400 ms`. **SFX:** Resolusi chord penutup + chime (`92.5s`). |

> **Catatan Durasi**: Kalau pemilik memilih **tanpa `S11` (7 dtk)** agar video fokus murni Notch s.d. Dock, tinggal tambah `+1.0 dtk` di Hook/Penutup -> total pas **`90 detik`** (`5.400 frame @ 60fps`), tetap tepat di dalam target `90 sampai 120 detik`.

---

## 4. Bahasa Visual (Tetap Setia pada Token Asli Gili)

- **Aturan Dasar**: Kanvas hitam `#000000` / obsidian `#090a0d`, permukaan Solid asli `#111114` / `#0f0f0f`, aksen tunggal biru Gili `#3882F6` / `#2F7BFF`. Warna semantik (`#34C3A0` Wi-Fi, `#A78BFA` GPU, `#F5B531` Memori/Reminder) **hanya dipakai persis di dalam komponen UI asli Gili**.
- **Wallpaper**: `Dark Sapphire Glow` (`artboard78.html`) untuk semua adegan normal, dan `Vibrant Glass Backdrop` (`artboard83.html`) **khusus di `S10`** supaya efek *frosted blur* Liquid Glass langsung kontras di layar HP.
- **Tipografi Overlay Video**: Font **Inter** (sama dengan font UI Gili), bobot `700` untuk teks kinetik layar agar sinkron satu keluarga visual dengan komponen Gili. Ukuran teks kinetik utama `46 - 56 px` (di kanvas `1080 x 1920`), maksimal 2 baris supaya gampang dibaca pas scroll cepat.
- **Gerak & Larangan**: Semua gerak UI meniru fisika spring & easing asli (`smoothSpring 290/24/0.76`, `iosSpring 322/34/1`, `--mod-ease-out 200-350 ms`). **Dilarang** neon, glitch, transisi putar 3D, stok footage orang, data pribadi asli, lagu/lirik berhak cipta, logo aplikasi pihak ketiga komersial, serta ikon `public/icons/macos/` (P4).

---

## 5. Audio dan Suara (Pilihan untuk Pemilik)

- **Opsi (a) - Rekomendasi Default: BGM Minimalis + UI SFX + Teks Kinetik Gen Z Jaksel (Tanpa VO)**:
  - Cocok buat gaya tontonan TikTok yang sering ditonton sambil *mute* maupun pakai audio, mempertahankan kesan tenang & premium Gili, dan gampang bikin cutdown `30s`/`15s`.
- **Opsi (b) - Dengan Voiceover (VO) Santai Gaya Jaksel**:
  - Pakai narasi suara manusia bergaya ngobrol santai sekitar ~170-185 kata, disertai BGM ducking `-12 dB`.
- **Sumber Musik & SFX (P4)**: File audio di repo aplikasi (`public/notif-sound/*.mp3` & `public/azan2.mp3`) tidak dipakai karena tanpa dokumen lisensi komersial video. BGM tempo **`100 BPM`** disediakan oleh pemilik atau dipilih dari sumber `CC0` / bebas royalti terverifikasi dan dicatat di [CREDITS.md](file:///d:/kerjaan/projek-ndiri/island/docs/video/CREDITS.md); SFX UI dibuat deterministik/sintesis bersih.
- **Ducking & Beat Sync**: Transisi bab & 6 flyout `S09` dikunci ke ketukan bar musik (`100 BPM`, 1 bar = `2.4s`), dengan *micro-ducking* `-3 dB` selama `250 ms` pada aksen SFX utama.

---

## 6. Naskah Lengkap Teks Layar, Subtitle & Caption TikTok (Gen Z Jaksel)

Seluruh teks di bawah bebas tanda pisah panjang/em dash (aturan P6) dan memakai 100% data contoh fiktif bersih (P4):

### A. Teks Layar & Subtitle per Adegan (`96 Detik`)
| Adegan | Teks Layar (Gen Z Jaksel) | Subtitle `.srt` (Penjelas Santai) | Data Contoh Fiktif (P4) |
|---|---|---|---|
| **S01** (`00:00-00:04`) | `Desktop Windows lo masih berantakan gini?`<br>`Bikin jadi clean pake Gili.` | `Kalau desktop Windows lo kerasa penuh dan kaku, Gili bikin setup lo langsung clean.` | Desktop redup tanpa file pribadi. |
| **S02** (`00:04-00:11`) | `NOTCH ATAS LAYAR`<br>`Standby super slim. Hover dikit, langsung kebuka smooth.` | `Notch di atas layar diem super tipis, tapi pas lo hover dikit langsung kebuka smooth.` | `10:24`, `Sen, 12 Okt`, `Baterai 92%`. |
| **S03** (`00:11-00:18`) | `CONTROL CENTER`<br>`Atur Wi-Fi, volume, sampai cek CPU & RAM? Tinggal klik di atas.` | `Gak usah ribet buka Settings berlapis, Wi-Fi sampai monitor CPU dan RAM ada semua di sini.` | `WiFi-Studio-5G`, `CPU 28%`, `RAM 54%`. |
| **S04** (`00:18-00:27`) | `MEDIA & MINI PLAYER`<br>`Lirik jalan bareng lagunya. Mau fokus? Tinggal shrink jadi Mini Player.` | `Lagi play musik, liriknya ikut jalan sinkron. Mau fokus kerja tinggal ciutkan jadi Mini Player.` | `"Layar Tenang - Studio Gili"`, lirik buatan sendiri. |
| **S05** (`00:27-00:36`) | `FILE SHELF QR`<br>`Kirim file laptop ke HP tinggal drag ke atas & scan QR. No ribet, no cloud.` | `Drag aja file ke atas layar, scan QR dari HP di Wi-Fi yang sama, file langsung pindah no ribet.` | `Brief_Desain.pdf (2.4 MB)`. |
| **S06** (`00:36-00:43`) | `REMINDER & TO-DO`<br>`Notif pengingat & quick to-do, auto muncul pas lo butuh.` | `Pengingat minum air sampai quick to-do nongol singkat di notch tanpa ganggu window utama.` | `"Minum Air • 14:00"`, `"Finalisasi slide presentasi"`. |
| **S07** (`00:43-00:49`) | `GILI TASKBAR DOCK`<br>`Mau style nempel atau floating? Lebarnya auto ngepasin app lo.` | `Di bagian bawah, Dock Gili gantiin taskbar Windows. Bisa nempel atau floating, lebarnya auto ngikut.` | 2 -> 6 -> 10 ikon netral. |
| **S08** (`00:49-01:00`) | `Ada 40 modul siap pasang. Tinggal pilih preset, drag urutan, langsung jadi.`<br>`Pantau CPU, suhu GPU, audio, sampai Pomodoro di satu bar.` | `Galeri 40 modul tinggal klik, gonta-ganti preset, atur urutan, sampai pantau GPU dan timer Pomodoro.` | Kategori asli Add Module (`Semua 40`, `GPU 48C`, `24:59`). |
| **S09** (`01:00-01:12`) | `Start / Search / Tray / Quick Settings / Mixer / Kalender`<br>`Start, Search, Tray, Quick Settings, Mixer, sampai Kalender: semuanya nyatu.` | `Keenam jendela sistem bawaan Dock pakai satu bahasa visual yang konsisten dan clean.` | Kalender netral tanpa nama asli; mixer generik. |
| **S10** (`01:12-01:21`) | `Tim Solid yang pekat & ringan, atau tim Liquid Glass yang bening estetik?` | `Bandingin langsung tampilan Solid hitam pekat sama Liquid Glass yang bening blur, bisa ikut notch juga.` | Tampilan asli `artboard83`. |
| **S11** (`01:21-01:28`) | `AI SHORTCUT & DUAL MONITOR`<br>`Tekan Ctrl+Alt+A langsung keluar AI Chat. Setup multi-monitor juga aman.` | `Shortcut global Ctrl+Alt+A langsung panggil AI Chat, plus multi-monitor tetep ke-handle rapi.` | Prompt contoh: `"Ringkas target hari ini"`. |
| **S12** (`01:28-01:36`) | `Gili`<br>`Dari notch atas sampai taskbar dock bawah. Setup Windows lo, naik level.`<br>`Mau cobain di Windows lo? Cek link di bio atau pin komentar.` | `Gili untuk Windows: dari notch sampai taskbar dock, semua link unduh dan komunitas ada di bio.` | Tautan resmi konfirmasi pemilik. |

### B. Draft Caption Postingan TikTok (Siap Pakai saat Upload)
> `Desktop Windows lo kerasa gitu-gitu aja? Kenalin Gili: dari notch di atas sampai taskbar dock di bawah, semuanya dibuat clean & fungsional. Ada Control Center, lirik musik + Mini Player, File Shelf QR tanpa kabel, 40 modul dock, sampai 6 flyout sistem. Lo tim Solid atau tim Liquid Glass nih? Cek link di bio buat cobain! #WindowsSetup #SetupMinimalis #GiliWindows #ProductivityTools #TechIndonesia`

*(Catatan opsional EN: kamus teks terstruktur memungkinkan ekspor subtitle `.srt` EN tanpa ubah adegan).*

---

## 7. Spesifikasi Teknis & Zona Aman TikTok (`1080 x 1920`)

| Parameter | Video Utama (`TikTok9x16`) | Cutdown (`TikTok30s` / `TikTok15s`) |
|---|---|---|
| **Dimensi & Rasio** | `1080 x 1920 px` (`9:16`) | `1080 x 1920 px` (`9:16`) |
| **FPS** | **`60 fps`** (`5.760` frame; gerak UI spring halus) | `30 fps` (`900f` / `450f`) atau `60 fps` |
| **Codec & Warna** | `H.264 High`, `yuv420p`, `Rec.709`, `crf 16-17` (`12-16 Mbps`) | `H.264 High`, `yuv420p`, `Rec.709`, `crf 18` (`10-12 Mbps`) |
| **Audio** | `AAC-LC`, `48 kHz`, Stereo, `256-320 kbps` | `AAC-LC`, `48 kHz`, Stereo, `256 kbps` |

- **Area Aman (`Safe Zone`) TikTok**:
  - Atas `0..220 px` bebas untuk top bar & search TikTok.
  - Kanan `940..1080 px` (`margin 140 px`) bebas dari tombol Like, Komentar, Bookmark, Share.
  - Bawah `1560..1920 px` (`margin 360 px`) bebas untuk username, caption 3 baris, & bar musik.
  - Kiri `0..72 px` (`margin 72 px`).
  - **Zona Konten Aktif**: **`868 x 1340 px`** (`x: 72..940`, `y: 220..1560`), terbagi menjadi Zona Teks Kinetik (`y: 230..400`) dan Panggung UI Gili Asli (`y: 420..1510`).

---

## 8. Arsitektur Teknis `V3`: Cara Menjaga UI 100% Sama Persis di Remotion

Untuk menjamin aturan pemilik (**"UI HARUS SAMA 100%, JANGAN MEMBUAT UI BARU"**) terpenuhi tanpa celah di langkah `V3` nanti:

1. **Mengimpor/Memasang Komponen & CSS Asli Gili Secara Langsung di `video/`**:
   - `video/` mengonfigurasi Tailwind CSS v3 + stylesheet asli `src/styles/moduleTokens.css`, `src/styles/taskbarTheme.css`, dan token font `Inter`.
   - `video/` **tidak menggambar ulang UI dari nol**, melainkan mengimpor langsung komponen React asli `src/components/*` & `src/modules/components/*` (atau markah HTML/CSS eksak dari `scratch/artboard83.html` / `UI Redesain.html` untuk papan pembanding desain) memakai **shim `@tauri-apps/api` statis & adapter props deterministik** agar bisa dirender headless oleh Remotion tanpa backend Rust aktif dan tanpa mengubah satu baris pun file di `src/` (aturan P5).
2. **Kendali Animasi Deterministik (`useCurrentFrame()`)**:
   - Properti transisi berbasis `useCurrentFrame()`, `spring()`, dan `interpolate()` Remotion membungkus transformasi/pembesaran frame luar serta menyuntikkan progress animasi ke komponen Gili dengan parameter pegas asli (`290/24/0.76`, `322/34/1`, `cubic-bezier(0.22, 1, 0.36, 1)`) sehingga **zero flicker** dan **100% identik** bentuk visualnya dengan aplikasi berjalan.
3. **Verifikasi Banding Berdampingan (Wajib di `V3` & `V4`)**:
   - Setiap komponen UI Gili di Remotion wajib dicek berdampingan dengan tangkapan layar asli / artboard Gili sebelum dirender ke adegan.
4. **Satu Kode untuk 4 Output (`TikTok9x16`, `TikTok30s`, `TikTok15s`, dan `Desktop16x9` opsional)**:
   - Diatur via konfigurasi kamera (`zoom`, `panX`, `panY` pada panggung asli) dan `TIMELINE_PRESETS` (`TikTok30s`: `S01 2.5s + S02 3.5s + S04 4s + S05 4.5s + S07/08 5.5s + S09 3.5s + S10 3.5s + S12 3s = 30.0s`; `TikTok15s`: `S01 2s + S02 2.5s + S05 2.5s + S07/08 3s + S10 2.5s + S12 2.5s = 15.0s`), **tanpa duplikasi kode komponen adegan**.

---

## 9. Bahan yang Masih Kurang & 4 Keputusan untuk Mengunci `V2`

### Bahan Kurang
1. **Trek Musik Latar (BGM) ~96 detik**: Menunggu file dari pemilik atau izin mencari trek `CC0` / royalti-aman untuk dicatat di [CREDITS.md](file:///d:/kerjaan/projek-ndiri/island/docs/video/CREDITS.md).
2. **Tautan Link Bio & Akun Tujuan (`S12`)**: URL unduh resmi utama (`GitHub Releases` / `Microsoft Store` / web jika ada) & handle sosial resmi pemilik (TikTok / Discord / Telegram).
3. **File Voiceover (Opsional)**: Hanya jika memilih Opsi Suara `(b)`.
4. **Penyesuaian Ikon Aplikasi Pihak Ketiga di Dock (P4)**: Di `PinnedAppsGroup` / `macOS/appIcons`, pastikan ikon app yang tampil di Dock video memakai ikon generik/netral yang aman hak cipta (sesuai P4) atau konfirmasi pemilik ikon mana yang boleh tampil.

### 4 Keputusan yang Perlu Jawaban Pemilik (`LANJUT V3`)
1. **Audio**: Pakai **Opsi (a)** BGM + UI SFX + teks kinetik Gen Z Jaksel (rekomendasi TikTok), atau **Opsi (b)** pakai narasi suara (VO)? Musiknya dari kamu atau kami carikan yang `CC0`/aman?
2. **Kejujuran Fitur (`S03`, `S07`, `S08`, `S09`)**: Setuju bahasa Dock pakai **"Nempel (`anchored`), Melayang (`floating`), lebar auto ngikutin app + Auto-Hide"**, pisahin `System Monitor` (CPU/RAM/Wi-Fi) sama modul Dock `GPU & Suhu` (NVML), dan hanya nyorot modul yang benar-benar berfungsi penuh (`Pantau Sistem`, `GPU & Suhu`, `Output Audio`, `Pomodoro`, `To-Do Fokus`, `Clipboard`, `Mode Fokus`, `Sedang Diputar`)?
3. **Adegan `S11` (`96 dtk` vs `90 dtk`)**: Mau masukin **AI Shortcut (`Ctrl+Alt+A`) & Multi-Monitor (`S11`, total 96 dtk)**, atau dipadetin fokus Notch s.d. Dock aja (**total `90 dtk`**)?
4. **CTA Link Bio (`S12`), Bahasa Inggris, & Cadangan `16:9`**: Tautan unduh & akun komunitas apa yang disebut di akhir video? Perlu bikin versi subtitle Bahasa Inggris juga gak, dan apakah masih butuh ekspor cadangan `16:9` selain TikTok `9:16`?

---

**Gerbang Keras `V2`**: Cek storyboard visual `9:16` dengan mapping UI asli 100% dan teks Gen Z Jaksel di [V2-storyboard.html](file:///d:/kerjaan/projek-ndiri/island/docs/video/V2-storyboard.html). Kalau sudah pas, balas 4 jawaban di atas + ketik **`LANJUT V3`** (atau **`lanjut`**) untuk mengunci `V2`!
