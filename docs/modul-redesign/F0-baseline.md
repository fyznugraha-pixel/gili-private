# F0: Persiapan dan Garis Dasar (Baseline)

Tanggal: 2026-11-15  
Branch kerja: `modul-redesign` (dibuat dari tag pengaman `modul-redesign-base` pada commit `a3b68c5`)  
Status F0: **SELESAI DI SANDBOX / HARNESS** (tangkapan layar SEBELUM lengkap lewat Chrome Playwright; metrik runtime desktop asli ditunda ke F3/F5 sesuai keputusan pemilik 2026-11-15)

---

## 1. Lingkungan Sistem dan Toolchain

Hasil inspeksi langsung pada mesin lokal:

| Komponen | Nilai Terukur | Penanda Verifikasi |
|---|---|---|
| OS | Microsoft Windows 11 Home Single Language, Versi `25H2`, Build `26200.9974` | Terukur dari sistem |
| CPU | 12th Gen Intel(R) Core(TM) i7-12700H | Terukur dari sistem |
| RAM | 15.68 GB | Terukur dari sistem |
| GPU 1 | Intel(R) Iris(R) Xe Graphics (Driver `31.0.101.4502`, 1920x1080 @ 144 Hz) | Terukur dari sistem |
| GPU 2 | NVIDIA GeForce RTX 3050 Laptop GPU (Driver `32.0.16.1091`) | Terukur dari sistem |
| Monitor & DPI | `\\.\DISPLAY1`, Bounds `1536x864`, WorkArea `1536x816`, Primary `True`, `AppliedDPI=120` (**125%**) | Terukur dari sistem |
| Skala Teks Windows | `TextScaleFactor = 100` (100%) | Terukur dari registry |
| WebView2 Runtime | `157.0.4341.46` | Terukur dari registry |
| Node / npm | `v24.15.0` / `11.12.1` | Terukur dari CLI |
| Rust (`rustc` / `cargo`) | `rustc 1.99.0 (b940084d7 2026-09-28)` / `cargo 1.99.0` | Terukur dari CLI |
| Tauri CLI | `tauri-cli 2.12.1` | Terukur dari CLI |
| Sesi Desktop Agen | `SessionId=5`, `DesktopName=exebox-U6J5EXAKOVYVK6I36KIMO4LF5V`, `Shell_TrayWnd=0` | Terukur (sandbox terisolasi) |
| Browser Capture Lokal | Chrome (`C:\Program Files\Google\Chrome\Application\chrome.exe`) via Python Playwright | Terverifikasi (`CHROME_OK`) |

---

## 2. Pengamanan Git dan Ruang Lingkup

- Snapshot perubahan sebelum redesain diamankan di `navbar-dock` pada commit `a3b68c5` (`chore(wip): snapshot navbar-dock before modul-redesign`), dengan `.env` tidak di-stage/commit.
- Tag pengaman lokal dibuat pada titik awal: `modul-redesign-base` (`a3b68c5`).
- Seluruh pekerjaan F0 dilakukan pada branch terpisah `modul-redesign`.
- Cakupan sesuai keputusan pemilik (2026-11-15): **40 modul katalog** pada `src/modules/modules.catalog.json` (`16` Produktif, `12` Sistem, `8` Media & estetika, `4` Gaya hidup). Enam grup builtin dock tidak masuk cakupan.

---

## 3. Status Build dan Unit Test Baseline

| Pemeriksaan | Perintah | Hasil | Penanda |
|---|---|---|---|
| TypeScript check | `npx tsc --noEmit` | Lulus (exit code `0`) | Terukur |
| Frontend bundle build | `npm run build` (`tsc && vite build`) | Lulus (`942 modules transformed`, `4.57s`) | Terukur |
| Isolasi harness dari produksi | Pengecekan berkas aset `dist/assets/` | Tidak ada chunk `DevModuleGalleryHarness` (`import.meta.env.DEV` tree-shaken) | Terukur |
| Rust unit test | `cargo test --manifest-path src-tauri/Cargo.toml --lib` | Lulus (`38 passed, 0 failed`, `0.13s`) | Terukur |
| Rust debug binary build | `cargo build --manifest-path src-tauri/Cargo.toml` | Lulus pada commit awal `a3b68c5` (`dev` profile, `1m 22s`) | Terukur |

---

## 4. Ukuran Bundel Front-End Baseline (`dist/`)

Diukur setelah `npm run build` (`vite v8.3.2`) dengan harness dev-only aktif di `src/main.tsx` pada 2026-11-15:

- Total berkas di `dist/`: `359` berkas, total disk `9,074.18 KiB` (dihitung `bytes / 1024`)
- Total JavaScript (`.js`): `2,434.22 KiB`
- Total CSS (`.css`): `248.89 KiB` (`index-Dqisol8K.css`: Vite `254.86 kB`, gzip `35.29 kB`)
- Total Fonts (`.woff` + `.woff2` Inter): `216.12 KiB`
- Total chunk JS modul Navbar (prefix `*NavbarModule*`, `*ExtraModules*`, `Navbar*`, dll.): `28` berkas, `535.45 KiB` (belum termasuk CSS global)

Chunk utama terkait tampilan dock & modul:

| Berkas Chunk | Ukuran Vite (kB / gzip) |
|---|---|
| `dist/assets/index-Dqisol8K.css` | `254.86 kB` (`gzip: 35.29 kB`) |
| `dist/assets/index-DIlnBUci.js` | `243.60 kB` (`gzip: 75.57 kB`) |
| `dist/assets/App-DCjrjZtp.js` | `217.69 kB` (`gzip: 59.80 kB`) |
| `dist/assets/NavbarModuleUnifiedPreview-BLzpw3dl.js` | `144.06 kB` (`gzip: 12.56 kB`) |
| `dist/assets/NavbarSettingsTab-DrMZLBB4.js` | `102.43 kB` (`gzip: 24.62 kB`) |
| `dist/assets/NavbarDock-we9VJ49x.js` | `64.60 kB` (`gzip: 21.05 kB`) |
| `dist/assets/ProductivityExtraModules-DEIHO2wr.js` | `54.17 kB` (`gzip: 12.78 kB`) |
| `dist/assets/SystemExtraModules-Dk6wyX29.js` | `30.31 kB` (`gzip: 6.86 kB`) |
| `dist/assets/MediaLifestyleExtraModules-Dovxk-m3.js` | `21.12 kB` (`gzip: 6.62 kB`) |
| `dist/assets/NavbarApp-DjtEDos6.js` | `9.72 kB` (`gzip: 3.47 kB`) |
| `dist/assets/NavbarPopoverShell-CrZwai00.js` | `6.74 kB` (`gzip: 2.89 kB`) |

---

## 5. Inventaris Tangkapan Layar SEBELUM (`docs/modul-redesign/sebelum/`)

Diambil melalui `src/components/navbar/DevModuleGalleryHarness.tsx` (`?window=module-gallery`) menggunakan Chrome headless Playwright + mock IPC `__TAURI_INTERNALS__` dan data contoh sintetik (`P8`). Semua tangkapan layar berikut berstatus **`[BELUM DIVERIFIKASI DI DESKTOP ASLI]`** karena dirender di preview Chrome sandbox, bukan di overlay WebView2/DWM Windows asli.

| Subfolder | Jumlah | Cakupan |
|---|---|---|
| `docs/modul-redesign/sebelum/solid_normal/` | `40` PNG | `01_acara_berikutnya.png` s.d. `40_istirahat_mata.png` (ringkas & lengkap berdampingan, tema Solid, data contoh) |
| `docs/modul-redesign/sebelum/liquid_normal/` | `40` PNG | `01_acara_berikutnya.png` s.d. `40_istirahat_mata.png` (ringkas & lengkap berdampingan, tema Liquid di latar gelap, data contoh) |
| `docs/modul-redesign/sebelum/hover/` | `40` PNG | `01_acara_berikutnya.png` s.d. `40_istirahat_mata.png` (keadaan hover pemicu modul lengkap pada tema Solid) |
| `docs/modul-redesign/sebelum/empty_error/` | `40` PNG | `01_acara_berikutnya.png` s.d. `40_istirahat_mata.png` (keadaan kosong, luring, dan simulasi IPC error pada tema Solid) |
| `docs/modul-redesign/sebelum/sheets/` | `8` PNG | Lembar matriks penuh 40 modul: DPI 100/150%, Skala Teks 100/150%, Liquid Dark/Light/Busy, Empty/Error |
| **Total** | **`168` PNG** | `40` modul ter-render, `0` error boundary, `0` page error |

Daftar lembar matriks pada `docs/modul-redesign/sebelum/sheets/`:

1. `01_solid_normal_dpi100_scale100.png` (Solid, DPI 100%, Skala teks 100%)
2. `02_solid_normal_dpi150_scale100.png` (Solid, DPI 150% / `dpr=1.5`, Skala teks 100%)
3. `03_solid_normal_dpi100_scale150.png` (Solid, DPI 100%, simulasi Skala teks 150%)
4. `04_solid_normal_dpi150_scale150.png` (Solid, DPI 150%, simulasi Skala teks 150%)
5. `05_liquid_dark_dpi100_scale100.png` (Liquid di latar gelap, DPI 100%)
6. `06_liquid_light_dpi100_scale100.png` (Liquid di latar terang, DPI 100%)
7. `07_liquid_busy_dpi100_scale100.png` (Liquid di latar belang kontras tinggi/ramai, DPI 100%)
8. `08_empty_error_solid_dpi100_scale100.png` (Solid keadaan kosong / error IPC, DPI 100%)

### Pengamatan Awal Kondisi Baseline dari Lembar SEBELUM `[BELUM DIVERIFIKASI DI DESKTOP ASLI]`

- **Pemotongan teks pada skala 100%**: `2` modul (`catat_cepat`, `kutipan_harian`) terdeteksi memotong teks pada kondisi normal.
- **Pemotongan/overflow pada simulasi skala teks 150%**: meningkat menjadi `14` modul pada DPI 100% dan `15` modul pada DPI 150% (`acara_berikutnya`, `to_do_fokus`, `catat_cepat`, `clipboard`, `output_audio`, `sedang_diputar`, `jam_dunia`, `peluncur_cepat`, `gpu_suhu`, `kutipan_harian`, `baterai_perangkat`, `kalkulator_konverter`, `jadwal_kelas`, `text_snippet`, `kualitas_udara`).
- **Konsistensi visual awal (catatan bukti untuk F1)**: warna aksen belum seragam (ungu, oranye/amber, hijau, merah, cyan, serta bilah pelangi multi-warna); modul `text_snippet` tetap menampilkan `Snippet kosong` dengan format seed minimal; modul `kalkulator_konverter` menampilkan teks berbahasa Inggris `15% of 240 = 36` pada mode bahasa Indonesia; modul `cuaca` dan `kualitas_udara` berhenti di teks `Memuat cuaca...` / `Memuat` saat offline tanpa klik refresh; label redup pada latar `liquid_light` dan `liquid_busy` kehilangan kontras di beberapa modul.

---

## 6. Metrik Runtime dan Kinerja Desktop Asli

| Metrik | Nilai Saat Ini | Status Verifikasi |
|---|---|---|
| CPU idle aplikasi (`gili.exe` + tree `msedgewebview2.exe`) dengan navbar penuh 40 modul | Belum diukur untuk build v5.0.0 | `[BELUM DIVERIFIKASI DI DESKTOP ASLI]` |
| Memori Working Set WebView2 dengan 40 modul aktif | Belum diukur untuk v5.0.0 (`docs/perf-baseline.md` v4.3.2 historis mencatat ~272.05 MB) | `[BELUM DIVERIFIKASI DI DESKTOP ASLI]` |
| FPS animasi interaksi & frame time | Belum diukur di WebView2 Windows | `[BELUM DIVERIFIKASI DI DESKTOP ASLI]` |
| Tampilan Liquid (DWM Acrylic/Mica), skala teks OS asli, dan DPI per-monitor | Ditunda ke gerbang verifikasi F3/F5 bersama pemilik sesuai keputusan `A2` | `[BELUM DIVERIFIKASI DI DESKTOP ASLI]` |

---

## 7. Sumber Desain Referensi di Repositori

- `navbar DOCK desain.html` (tercantum di `.gitignore`)
- `40 fungsinal modul.md`
- `prompt navbar.md`
- `docs/text-scale/T1-diagnosis.md`
- `docs/perf-baseline.md`
