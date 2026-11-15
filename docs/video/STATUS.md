# STATUS PROYEK VIDEO GILI (REMOTION)

Dokumen serah terima status proyek video perkenalan Gili (protokol P7). Setiap awal sesi baru wajib membaca instruksi utama proyek video dan berkas ini terlebih dahulu. Persetujuan pemilik tidak boleh disimpulkan dari berkas ini; setiap langkah baru menunggu persetujuan pemilik sesuai protokol P1 yang berlaku.

---

## Ringkasan Status Saat Ini

- **Branch Git**: `video-gili` (dibuat dari `modul-redesign` commit `abb0a51`)
- **Langkah Selesai**:
  - `V0` (Persiapan proyek Remotion, struktur folder, font Inter resmi, dan uji render 3 detik)
  - `V1` (Inventaris fitur, klasifikasi status jujur `BERFUNGSI`/`SEBAGIAN`/`HANYA DESAIN`, bahan visual, kelayakan reuse, dan nilai jual utama pada `docs/video/V1-inventaris.md`)
  - `V2` (Brief kreatif & storyboard `docs/video/V2-brief.md` + `docs/video/V2-storyboard.html`, disetujui pemilik lewat `lnjut`)
  - `V3` (Sistem dasar video: token, preset 9:16 & 16:9, `LaptopScreenFrame`, komponen dasar, shim deterministik Tauri/Windows, komponen UI asli Gili Solid & Liquid, serta komposisi uji `V3SystemTest` & `V3SystemTest16x9`)
  - `V4` (Video `60 detik` / `3600 frame @ 60 fps` 9 chapter fitur lengkap Gili + `SoundtrackLayer` BGM/SFX 30 cue dalam `V4Pioneer` & `V4Pioneer16x9`, layout `9:16` Remotion UI Top-Full `1080px` + Copy Gen Z Jaksel di Bawah, transisi kontinyu bebas kedip hitam)
  - `V5` (Ekspansi `96.00 detik` / `5760 frame @ 60 fps` `13` chapter interaktif lengkap Gili dalam `V5Main9x16` & `V5Desktop16x9`, ditambah varian cutdown `TikTok30s` & `TikTok15s`: interaksi mengetik live di `Quick To-Do` NLP, `Quick Note` -> `Mini Note`, `Quick AI` -> `AiChatPanel`, `Pomodoro`, `Clipboard History`, `Jadwal Sholat`, serta kustomisasi live `SettingsWindowApp` yang sinkron ke Notch & Dock)
- **Langkah Aktif**: `V5` (`V5Main9x16` `9:16` & `V5Desktop16x9` `16:9` durasi `96.00s`) selesai dirender ulang dari bundle final, terverifikasi penuh (`LULUS UJI RENDER [TERVERIFIKASI]`), beserta subtitle `docs/video/subtitles/gili-96s-id.srt` dan `docs/video/subtitles/gili-96s-en.srt`.
- **Status Kode Aplikasi Gili**: Tidak diubah sama sekali (`src/` dan `src-tauri/` utuh bersih, protokol P5)

---

## Peta Langkah

| Langkah | Nama | Status | Tanggal Selesai | Catatan |
|---|---|---|---|---|
| V0 | Persiapan | LULUS [TERVERIFIKASI] | 2026-11-15 | Uji render 3 detik `V0Test` dan font Inter terverifikasi dari frame PNG (`105755c`) |
| V1 | Inventaris Fitur dan Bahan Visual (Baca Saja) | LULUS | 2026-11-15 | Dokumen `docs/video/V1-inventaris.md` lengkap mencakup seluruh area Notch s.d. Taskbar Dock + 40 modul + 6 flyout + fitur tambahan (`53bf01e`) |
| V2 | Brief Kreatif dan Storyboard (Gerbang Keras) | DISETUJUI & DIKUNCI | 2026-11-15 | Brief `9:16` (`1080x1920 @ 60fps`), 100% UI asli Gili, dan copy Gen Z Jaksel pada `docs/video/V2-brief.md` & `docs/video/V2-storyboard.html` disetujui pemilik (`46c143d`, `lnjut`) |
| V3 | Sistem Dasar Video | LULUS [TERVERIFIKASI] | 2026-11-15 | Token, komponen dasar (`LaptopScreenFrame`, `ScreenFrame`, `CameraStage`, `AnimatedCursor`, `KineticHeadline`), komponen UI asli Gili (`Solid` & `Liquid`, 6 flyout, 40+ modul), `tsc=0`, `eslint=0`, 8 PNG (`9:16` & `16:9`) tanpa 404, serta MP4 480 frame `V3SystemTest` terverifikasi (`32c9acf`) |
| V4 | Adegan Perintis & Ekspansi 1 Menit Continuous (Gerbang Keras) | LULUS [TERVERIFIKASI] | 2026-11-15 | 9 chapter fitur lengkap (`3600f` / `60.01s` @ `60fps`), layout `9:16` Top-Full UI + Copy Bawah (`PioneerSplitLayout`), transisi kontinyu tanpa kedip hitam, 7 aset audio WAV prosedural CC0 (`30` cue SFX + BGM looping), serta `out/v4-pioneer-9x16.mp4` (`20,490,318` byte) terverifikasi |
| V5 | Produksi Final `96s` Continuous Interaktif (`9:16` & `16:9`) + Subtitle & Copy | LULUS UJI RENDER [TERVERIFIKASI] | 2026-11-15 | `13` chapter interaktif (`5760f` / `96.00s` @ `60fps`, `55` cue SFX) dalam `V5Main9x16` (`out/v5-tiktok-96s-9x16.mp4`, `24,894,649` byte) & `V5Desktop16x9` (`out/v5-desktop-16x9.mp4`, `21,765,790` byte), `tsc=0`, `eslint=0`, audio PCM `0` clipped (`-0.62` dBFS peak), `8` + `6` still MP4 lolos inspeksi visual, plus `gili-96s-id.srt` / `gili-96s-en.srt` & docs |

---

## Keputusan Pemilik Beserta Tanggal

- **2026-11-15 (V0)**: Inisiasi proyek video perkenalan Gili berbasis Remotion (`remotion@4.0.543`) dengan protokol P1 sampai P8, dimulai dari langkah `V0`.
- **2026-11-15 (Pembaruan Protokol P1)**: Pemilik memberi persetujuan `LANJUT V1` dan melonggarkan aturan kalimat persetujuan P1: jika pemilik menjawab `lanjut`, agen boleh langsung memproses langkah berikutnya `V(x+1)` tanpa menuntut ketikan persis `LANJUT Vx`. Gerbang keras (`V2` dan `V4`) tetap menunggu konfirmasi sebelum melampauinya.
- **2026-11-15 (Mulai V2)**: Pemilik menjawab `LANJUT` untuk menyusun brief & storyboard `V2`. Empat butir keputusan teknis/aset dibawa ke Bagian 9 `docs/video/V2-brief.md` dan daftar keputusan `docs/video/V2-storyboard.html`.
- **2026-11-15 (Mandat V2 - TikTok 9:16)**: Pemilik menetapkan format utama video untuk TikTok vertikal `9:16` (`1080 x 1920 px`, `60 fps`), dilengkapi rencana cutdown `30 detik` dan `15 detik`.
- **2026-11-15 (Mandat V2 - Aturan Ketat 100% UI Asli Gili)**: Pemilik mewajibkan tampilan UI di video 100% identik dengan UI asli aplikasi Gili (tidak boleh membuat UI baru, menyederhanakan, atau mendesain ulang komponen; layar lebar diadaptasi lewat virtual camera pan/zoom/scroll dan hanya mengganti teks sensitif/pribadi menjadi dummy netral).
- **2026-11-15 (Mandat V2 - Bahasa Gen Z Jaksel)**: Pemilik menetapkan seluruh teks kinetik di layar, caption TikTok, dan deskripsi/naskah memakai bahasa Gen Z Jaksel yang santai dan tidak kaku (label internal UI asli Gili tetap utuh sesuai aplikasi).
- **2026-11-15 (Mulai V3 + Permintaan Bingkai Laptop)**: Pemilik menyetujui lanjut ke `V3` (`lnjut`) dan meminta penambahan bingkai layar laptop agar notch dan dock tampil dalam konteks layar Windows utuh (`LaptopScreenFrame`), bukan notch melayang sendirian.
- **2026-11-15 (Mandat V4 - Ekspansi 1 Menit, Top-Full UI, dan Transisi Kontinyu Bebas Kedip Hitam)**: Pemilik meminta perluasan durasi ke `1 menit` (`3600` frame), eksplorasi penuh fitur Gili (Notch Control Center, System Monitor, Media Karaoke Lyrics & Mini Player, Drag File Shelf + QR LAN P2P, Water Toast + Quick To-Do + Quick AI Chat, Taskbar Dock Solid/Liquid & Auto-Fit, Galeri `40+` Modul, `6` System Flyout, serta Tema Solid Obsidian vs Liquid Glass), layout `9:16` Remotion Top-Full (`y=96..1086`) dengan teks di bawah (`y=1128`), serta penyambungan gerakan kamera/cursor/UI langsung tanpa kedip hitam di pergantian scene.
- **2026-11-15 (Mandat V5 - Interaksi Mengetik Live, Eksplorasi Satu Per Satu, & Full Settings Window)**: Pemilik memberi lampu hijau (`gas`) serta meminta interaksi mengetik langsung di Quick To-Do, Quick Note, dan AI Chat beserta panel pendukungnya dan kustomisasi penuh di Settings Window, dengan izin memperpanjang durasi lebih dari 1 menit agar setiap fitur tercakup maksimal satu per satu (`96.00s` / `5760 frame @ 60fps`).

---

## Lingkungan dan Dependensi Terverifikasi (`V0`)

- **Remotion**: `4.0.543` (`remotion@4.0.543`, `@remotion/cli@4.0.543`, `@remotion/google-fonts@4.0.543`, terverifikasi lewat `npx remotion versions`)
- **React / Tooling**: `react@19.3.1`, `react-dom@19.3.1`, `typescript@5.9.3`, `eslint@10.12.0`
- **Node / npm**: Node `v24.15.0`, npm `11.12.1`
- **FFmpeg**: Bundled Remotion `n7.1` pada `video/node_modules/@remotion/compositor-win32-x64-msvc/ffmpeg.exe` (terkompilasi dengan `libx264`, `libx265`, `h264_nvenc`, `hevc_nvenc`, `aac`, `libopus`, `loudnorm`, `silencedetect`; `ffmpeg` global di PATH belum terpasang)
- **Browser Renderer**: Chrome Headless Shell `158.0.8127.2` (terpasang otomatis saat uji render pertama)
- **Perangkat Keras**: CPU `12th Gen Intel(R) Core(TM) i7-12700H` (14 core, 20 thread), GPU `NVIDIA GeForce RTX 3050 Laptop GPU` dan `Intel(R) Iris(R) Xe Graphics`, RAM `15.68 GB`

---

## Perintah Kerja dan Render (`video/`)

Seluruh perintah dijalankan dari direktori `video/`:

```powershell
# Verifikasi sinkronisasi versi paket Remotion
npx remotion versions

# Pemeriksaan lint dan tipe TypeScript
npx eslint src
npx tsc --noEmit

# Pratinjau interaktif Remotion Studio
npx remotion studio

# Render uji V0 (3 detik, 1920x1080, 60 fps, H.264)
npx remotion render V0Test out/v0-test.mp4 --is-production=false

# Ekstrak frame PNG titik awal, tengah, dan akhir
npx remotion still V0Test out/frames/element-000.png --frame=0 --is-production=false
npx remotion still V0Test out/frames/element-090.png --frame=90 --is-production=false
npx remotion still V0Test out/frames/element-179.png --frame=179 --is-production=false

# Bundle Rspack + Tailwind v3 dan render uji V3 (9:16 dan 16:9)
npx remotion bundle src/index.ts --out-dir=out/bundle
npx remotion still out/bundle V3SystemTest out/v3-frames-9x16/f075-cc.png --frame=75 --overwrite
npx remotion still out/bundle V3SystemTest16x9 out/v3-frames-16x9/f075-cc.png --frame=75 --overwrite
npx remotion render out/bundle V3SystemTest out/v3-test-9x16.mp4 --overwrite
```

---

## Hasil Uji Render V0 (`V0Test`) [TERVERIFIKASI]

- **Komposisi**: `V0Test` (`video/src/scenes/V0TestScene.tsx`)
- **Resolusi & FPS**: `1920x1080`, `60 fps`, `180 frame` (`00:00:03.00`)
- **Codec & Bitrate**: `h264 (avc1 / 0x31637661)`, `yuv420p(progressive)`, `485 kb/s` video (`493 kb/s` total)
- **Waktu Render**: Cold first-run (termasuk unduhan Chrome Headless Shell `131.1 Mb`) `51.30 detik` (`51295 ms`); warm render `10.61 detik` (`10610 ms`)
- **Ukuran Berkas MP4**: `video/out/v0-test.mp4` (`184,946 byte` / `184.9 kB`, diabaikan di git sesuai `video/.gitignore`)
- **Bukti Frame PNG Tersimpan di Git**:
  - `docs/video/v0-frames/element-000.png` (`48,066 byte`, frame `0` / `0.00s`)
  - `docs/video/v0-frames/element-090.png` (`119,437 byte`, frame `90` / `1.50s`)
  - `docs/video/v0-frames/element-179.png` (`119,971 byte`, frame `179` / `2.98s`)
- **Bukti Font Inter**: Pemeriksaan visual pada frame PNG membuktikan seluruh bobot `400`, `500`, `600`, `700` beserta glif khas Inter (`a` dan `g` bertingkat dua, ekor horizontal `Q`, angka `0123`/`4567`/`8901`/`2026`, serta metrik `tabular-nums` pada penanda waktu `0.00s` hingga `2.98s`) tampil tajam dan berbeda bobotnya.

---

## Hasil Uji Render V3 (`V3SystemTest` & `V3SystemTest16x9`) [TERVERIFIKASI]

- **Komposisi Utama**: `V3SystemTest` (`1080x1920`, `60 fps`, `480 frame` / `00:00:08.00`) dan varian parametrik `V3SystemTest16x9` (`1920x1080`, `60 fps`, `480 frame`)
- **Validasi Kode**: `npx tsc --noEmit` keluar kode `0`, `npx eslint src` keluar kode `0`, `npx remotion bundle src/index.ts --out-dir=out/bundle` keluar kode `0`
- **Waktu Render MP4 (`V3SystemTest`)**: `97.23 detik` (codec `h264`, `concurrency 8x`)
- **Ukuran Berkas MP4**: `video/out/v3-test-9x16.mp4` (`2,834,335 byte` / `2.7 MiB`, tampilan CLI `2.8 MB`, diabaikan di git sesuai `video/.gitignore`)
- **Bukti Frame PNG Terverifikasi (tanpa HTTP 404 maupun error runtime)**:
  - `video/out/v3-frames-9x16/f020-idle.png`, `f075-cc.png`, `f180-media.png`, `f300-dock.png`, `f420-flyouts.png`
  - `video/out/v3-frames-16x9/f075-cc.png`, `f300-dock.png`, `f420-flyouts.png`
- **Cakupan Komponen Asli Terverifikasi**: `LaptopScreenFrame` (bezel + window kerja abstrak + top Notch + bottom Dock), morphing Notch (`compact` ke `idle_media` ke `ControlCenterPanel` dalam `PanelFrame`), `MediaExpandedPanel` (Liquid Glass + lirik), `DropShelfPanel`, `QuickTodoNotchCard`, `WaterNotchToast`, 3 varian `NavbarDock` (`solidAnchored`, `solidFloating`, `liquidFloating`), modal `AddModuleDialog` (40 modul), dan 6 system flyout (`Start`, `QuickSettings`, `AudioMixer`, `NotificationsCalendar`, `Search`, `Tray`) dalam tema Solid dan Liquid.

---

## Hasil Uji Render V4 (`V4Pioneer` `60 Detik Continuous Top-Full`) [TERVERIFIKASI]

- **Komposisi Utama**: `V4Pioneer` (`1080x1920`, `60 fps`, `3600 frame` / `00:01:00.01`) serta varian parametrik `V4Pioneer16x9` (`1920x1080`, `60 fps`, `3600 frame`)
- **9 Chapter Terintegrasi (`V4PioneerScene.tsx`)**:
  1. `S01HookScene` (`0..240f`): Desktop berantakan menuju bersih bersama Gili Notch + Dock
  2. `S02NotchScene` (`240..570f`): Notch hover -> Control Center (DND Fokus, Hotspot, brightness)
  3. `S03MediaSysScene` (`570..1080f`): Monitor Sistem real-time -> Media & lirik sinkron -> Mini Player melayang
  4. `S04ShelfScene` (`1080..1530f`): Drag berkas ke Drop Shelf -> Kirim & terima LAN QR P2P
  5. `S05ProductivityScene` (`1530..1980f`): Water Toast -> Quick To-Do (`Ctrl+Alt+T`) -> Quick AI (`Ctrl+Alt+A`) -> sweep ke Dock
  6. `S07DockScene` (`1980..2400f`, `S06` di timeline): Dock Anchored/Floating, auto-fit width, dan Liquid Glass blur
  7. `S07ModulesGalleryScene` (`2400..2820f`): Galeri `AddModuleDialog` (`Semua 40`, `Sistem 12`, `Produktif 16`) + Dock widget padat
  8. `S08FlyoutsScene` (`2820..3240f`): Semua `6` flyout sistem (`Start`, `Search`, `Quick Settings`, `Volume Mixer`, `Notifikasi & Kalender`, `System Tray`)
  9. `S09FinaleScene` (`3240..3600f`): Komparasi Solid Obsidian vs Liquid Glass + Laptop Liquid Finale & CTA
- **Arsitektur Layout & Kontinuitas**:
  - `PioneerSplitLayout`: Mode `9:16` menempatkan showcase Remotion/Gili penuh selebar `1080px` di atas (`y=96..1086`) dan teks Gen Z Jaksel di bawah (`y=1128`, lebar `876px` di atas batas caption TikTok).
  - Transisi Bebas Kedip Hitam: Wrapper fade-to-black `SceneTransition` dihapus dari adegan perintis; ukuran stage `1080x960 @ 0.96`, kamera `zoom`/`panX`/`panY`, posisi `AnimatedCursor`, `Notch`, `Dock`, slider `displayLevelOverride`, dan `vibrantMix` wallpaper `GiliWallpaper` disambungkan persis pada ke-8 batas transisi (`240, 570, 1080, 1530, 1980, 2400, 2820, 3240`), beserta pre-roll awal `FeatureBadge`/`KineticHeadline` saat `delayFrames=0`.
- **Validasi Kode & Bundle**: `npx tsc --noEmit` keluar kode `0`, `npx eslint src` keluar kode `0`, `npx remotion bundle src/index.ts --out-dir=out/bundle --log=error` keluar kode `0`, serta zero em-dash/en-dash (`[\u2013\u2014]`) pada `video/src/` & `docs/video/`.
- **Metrik MP4 Final (`video/out/v4-pioneer-9x16.mp4`)**:
  - **Codec & Stream Video**: `h264 (avc1)`, `yuv420p(progressive)`, `1080x1920`, `60 fps`, `2401 kb/s` video (`2731 kb/s` total), `--crf=16`
  - **Durasi & Ukuran**: `00:01:00.01`, `20,490,318` byte (`19.54 MiB`), waktu render `1182.31` detik (`exit=0`)
  - **Stream Audio Terverifikasi**: `aac (mp4a)`, `48000 Hz`, `stereo`, `317 kb/s`, `5,761,024` sampel PCM 16-bit, Peak `-6.82 dB`, RMS `-32.23 dB`, `0` clipped samples
  - **Inspeksi Visual**: 10 still pasangan batas transisi (`f0240`, `f0569/570`, `f1529/1530`, `f1979/1980`, `f2400`, `f2820`, `f3240`) + 8 frame ekstrak langsung dari MP4 (`4s`, `12s`, `22s`, `25.5s`, `33s`, `43s`, `54s`, `58s`) lolos pemeriksaan visual tanpa kedip hitam atau teks terpotong.

---

## Hasil Render Final V5 (`V5Main9x16` & `V5Desktop16x9`, `96 Detik Continuous Interaktif`) [TERVERIFIKASI]

- **Komposisi Utama**:
  - `V5Main9x16` (`1080x1920`, `60 fps`, `5760 frame` / `00:01:36.00`) -> `video/out/v5-tiktok-96s-9x16.mp4`
  - `V5Desktop16x9` (`1920x1080`, `60 fps`, `5760 frame` / `00:01:36.00`) -> `video/out/v5-desktop-16x9.mp4`
  - Tersedia juga varian cutdown (`TikTok30s` / `TikTok15s`) dan komposisi warisan (`V4Pioneer`, `V3SystemTest`, `V0Test`) utuh.
- **13 Chapter Terintegrasi (`V5ExtendedScene.tsx`, `0..5760f`)**:
  1. `S01HookScene` (`0..240f`): Desktop berantakan menuju ekosistem Notch & Dock Gili
  2. `S02NotchScene` (`240..570f`): Notch hover ke Control Center
  3. `S03MediaSysScene` (`570..1080f`): Monitor Sistem -> Media & Lirik Sinkron -> Mini Player melayang
  4. `S04ShelfScene` (`1080..1530f`): File Shelf drag & transfer LAN P2P via QR
  5. `S05QuickTodoScene` (`1530..1920f`): Water Toast -> Quick To-Do (`Ctrl+Alt+T`) mengetik natural `"Review UI Gili besok 14:00"`, simpan & centang
  6. `S06QuickNoteScene` (`1920..2280f`): Quick Note (`Ctrl+Shift+N`) pilih label coral + pin -> morph mulus ke papan Mini Note
  7. `S07AiChatScene` (`2280..2730f`): Quick AI (`Ctrl+Alt+A`) prompt live + Gili Action -> morph mulus ke panel penuh `AiChatPanel` multi-provider
  8. `S08DailyToolsScene` (`2730..3300f`): Pomodoro (`0..185`) -> Clipboard History `"Studio"` (`185..385`) -> Jadwal Sholat otomatis (`385..570`)
  9. `S09SettingsWindowScene` (`3300..4140f`): `SettingsWindowApp` live di desktop (`Tampilan & Gaya` Notch ke Island, Liquid Glass & Blur `68%`, `Tab & Navigasi` `13` tab, `Layar Diam (Idle)`, `Umum & Perilaku` sapaan `"Faiz Dev"`, `Pintasan Keyboard`, `Taskbar` Live Preview -> sweep ke Dock)
  10. `S07DockScene` (`4140..4560f`): Taskbar Dock Anchored vs Floating, auto-width, Liquid Glass
  11. `S07ModulesGalleryScene` (`4560..4980f`): Galeri `AddModuleDialog` (`Semua`, `Sistem`, `Produktif`) + Dock widget padat
  12. `S08FlyoutsScene` (`4980..5400f`): `6` flyout sistem seragam (`Start`, `Search`, `Quick Settings`, `Volume Mixer`, `Notifikasi & Kalender`, `System Tray`)
  13. `S09FinaleScene` (`5400..5760f`): Solid Obsidian vs Liquid Glass + CTA finale
- **Audio & Subtitle V5**:
  - `55` cue SFX (`V5_EXTENDED_SFX_CUES`, frame `108` sampai `5576`) + `bgm-gili-100bpm.wav` (`5x` loop `19.20s`, auto-ducking & fade-out).
  - Subtitle SRT: `docs/video/subtitles/gili-96s-id.srt` & `docs/video/subtitles/gili-96s-en.srt` (`27 cue`, `00:00:00,000 --> 00:01:36,000`).
- **Validasi Kode & Bundle**: `npx tsc --noEmit` keluar kode `0`, `npx eslint src` keluar kode `0`, `npx remotion bundle src/index.ts --out-dir=out/bundle --overwrite` keluar kode `0`, dan `0` em-dash/en-dash (`[\u2013\u2014]`) pada `video/src/` & `docs/video/`.
- **Metrik MP4 Final `V5Main9x16` (`video/out/v5-tiktok-96s-9x16.mp4`)**:
  - **Codec & Stream**: `h264 (avc1)`, `yuv420p(progressive)`, `1080x1920`, `60 fps`, `1744 kb/s` video (`2074 kb/s` total), `--crf=18`
  - **Durasi & Ukuran**: `00:01:36.00`, `24,894,649` byte
  - **Audio PCM 16-bit (`48000 Hz` stereo)**: `aac (mp4a)`, `317 kb/s`, `9,216,035` sampel, `PEAK=30496` (`-0.62` dBFS), `RMS=-32.42` dBFS, `CLIPPED=0`
  - **Stills Ekstrak MP4 Lolos Inspeksi**: `15s`, `30s`, `36s` (Mini Note penuh), `43.2s` (AiChatPanel penuh), `58s` (SettingsWindowApp), `72s` (Dock), `88s` (Flyout), `94s` (Finale)
- **Metrik MP4 Final `V5Desktop16x9` (`video/out/v5-desktop-16x9.mp4`)**:
  - **Codec & Stream**: `h264 (avc1)`, `yuv420p(progressive)`, `1920x1080`, `60 fps`, `1483 kb/s` video (`1813 kb/s` total), `--crf=18`
  - **Durasi & Ukuran**: `00:01:36.00`, `21,765,790` byte
  - **Audio PCM 16-bit (`48000 Hz` stereo)**: `aac (mp4a)`, `317 kb/s`, `9,216,035` sampel, `PEAK=30496` (`-0.62` dBFS), `RMS=-32.42` dBFS, `CLIPPED=0`
  - **Stills Ekstrak MP4 Lolos Inspeksi**: `30s`, `36s`, `44s`, `58s`, `72s`, `94s`
