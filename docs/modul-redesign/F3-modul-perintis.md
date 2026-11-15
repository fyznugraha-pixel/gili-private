# F3: Modul Perintis dan Lapisan Token Bersama

> Status: Selesai di sandbox verifikasi, siap pratinjau desktop asli sebelum masuk `F4` (`GERBANG KERAS`).  
> Branch kerja: `modul-redesign`. Dilarang menghapus fitur atau melakukan `git push` tanpa izin pemilik.

## 1. Tujuan dan Cakupan F3

Langkah `F3` menerapkan bahasa desain terkunci dari `F2` pada infrastruktur token/primitif bersama dan **4 modul perintis** dari 4 pola arketipe berbeda tanpa mengubah fungsi, perintah Tauri IPC, izin, atau pintasan keyboard:

| # | ID Modul | Nama | Pola F2 | File Terkait | Commit |
|---|---|---|---|---|---|
| 8 | `jaringan` | Jaringan | `P1` Nilai Tunggal & Telemetri | [NetNavbarModule.tsx](file:///d:/kerjaan/projek-ndiri/island/src/modules/components/NetNavbarModule.tsx) | `cd2621b` |
| 7 | `pantau_sistem` | Pantau sistem | `P3` Data Cepat & Sparkline | [SystemNavbarModule.tsx](file:///d:/kerjaan/projek-ndiri/island/src/modules/components/SystemNavbarModule.tsx) | `8c71a2c` |
| 12 | `mode_fokus` | Mode fokus | `P7` Kontrol Cepat & Split | [FocusNavbarModule.tsx](file:///d:/kerjaan/projek-ndiri/island/src/modules/components/FocusNavbarModule.tsx) | `27b4f89` |
| 13 | `sedang_diputar` | Sedang diputar | `PK-A` Media & Visual | [MediaNavbarModule.tsx](file:///d:/kerjaan/projek-ndiri/island/src/modules/components/MediaNavbarModule.tsx), [media/](file:///d:/kerjaan/projek-ndiri/island/src/modules/components/media/useNavbarMediaState.ts) | `39df524` |

## 2. Infrastruktur Bersama yang Ditambahkan (`8a694ef`, `1c90f4f`)

1. **Token Tipografi, Jarak, Radius, Warna, dan Gerak (`rem`-scaled)**
   - [moduleTokens.css](file:///d:/kerjaan/projek-ndiri/island/src/styles/moduleTokens.css) (diimpor melalui [index.css](file:///d:/kerjaan/projek-ndiri/island/src/index.css)):
     - Skala tipografi 6 tingkat berbasis `rem` (`--mod-fs-xs` s.d. `--mod-fs-2xl`: setara `11, 12, 13, 15, 20, 28 px` pada dasar `16 px` dan ikut membesar proporsional saat skala teks sistem `150%`).
     - Tinggi minimal kapsul `min-height: 2.5rem` (`40 px` pada `100%`, `60 px` pada `150%`), radius bertingkat (`--mod-radius-capsule`, `--mod-radius-popover`, `--mod-radius-tile`, `--mod-radius-control`, `--mod-radius-pill`).
     - Pasangan token tema lengkap untuk **Solid Gelap**, **Liquid Gelap**, **Solid Terang**, dan **Liquid Terang** via atribut `data-taskbar-theme` dan `data-taskbar-light`.
     - Dukungan `@media (prefers-reduced-motion: reduce)` yang mematikan roll angka (`.gili-mod-val-roll`) dan bar equalizer (`.animate-eq-bar`), serta memangkas durasi variabel CSS menjadi `0.01ms`.
2. **Sinkronisasi Aksen Dinamis (`NavbarApp` dan Harness)**
   - [navbarAccentTokens.ts](file:///d:/kerjaan/projek-ndiri/island/src/utils/navbarAccentTokens.ts): memetakan seluruh 6 warna aksen preset `NAVBAR_ACCENT_COLORS` serta fallback hex kustom ke `--mod-accent-fill`, `--mod-accent-text`, `--mod-accent-ink`, dan `--mod-accent-tint` dengan kontras teks terang/gelap terjaga (`>= 4.81:1` sesuai verifikasi F2).
   - Disambungkan ke root dokumen oleh [NavbarApp.tsx](file:///d:/kerjaan/projek-ndiri/island/src/components/navbar/NavbarApp.tsx) dan disimulasikan lengkap oleh [DevModuleGalleryHarness.tsx](file:///d:/kerjaan/projek-ndiri/island/src/components/navbar/DevModuleGalleryHarness.tsx).
3. **Primitif Modul & Cangkang Popover**
   - [ModuleSurface.tsx](file:///d:/kerjaan/projek-ndiri/island/src/modules/components/primitives/ModuleSurface.tsx), [ModuleText.tsx](file:///d:/kerjaan/projek-ndiri/island/src/modules/components/primitives/ModuleText.tsx), [ModuleDataViz.tsx](file:///d:/kerjaan/projek-ndiri/island/src/modules/components/primitives/ModuleDataViz.tsx), [ModulePopoverPrimitives.tsx](file:///d:/kerjaan/projek-ndiri/island/src/modules/components/primitives/ModulePopoverPrimitives.tsx): kapsul tombol tunggal, grup tombol terpisah (bebas bersarang untuk screen reader), switch aksen terkalibrasi, tumpukan 2 baris label `tabular-nums` + roll transisi saat nilai berubah, sparkline SVG `1.5 px` halus, serta tombol & meter datar untuk isi popover.
   - [NavbarPopoverShell.tsx](file:///d:/kerjaan/projek-ndiri/island/src/modules/components/NavbarPopoverShell.tsx) dan [triggerA11y.ts](file:///d:/kerjaan/projek-ndiri/island/src/utils/triggerA11y.ts): memperbarui header, pemisah hairline, pengalih tampilan `Ikon` / `Panjang`, dan ring fokus `:focus-visible` ke token `--mod-*`.

## 3. Ringkasan Perubahan Visual & Kode pada 4 Modul Perintis

- **`jaringan` (`P1`)**: Mengganti warna hijau neon terang dengan `--mod-status-ok` terdesaturasi, memakai `ModuleLabelStack` berangka `tabular-nums`, dan menstandarkan popover menjadi header bersih `Jaringan` + titik status SSID (`Gili-Studio-5G` atau `Wi-Fi mati`) + grid 3 metrik datar (`Unduh`, `Unggah`, `Ping`) + dua tombol aksi (`Uji Ping`, `Wi-Fi`).
- **`pantau_sistem` (`P3`)**: Menghapus pill sudut `bg-emerald-500` yang menonjol keluar pada tampilan ringkas (diganti cip inline rapi di dalam kapsul) serta mengganti batang titik tebal pada tampilan panjang dengan garis sparkline `1.5 px` bergradien halus. Popover menyajikan `ModulePopoverMeter` datar untuk `CPU` dan `RAM`, baris proses terberat, `Bersihkan Temp`, dan `Task Mgr`.
- **`mode_fokus` (`P7`)**: Memisahkan pemicu popover dan `ModuleSwitch` dalam `ModuleSplitGroup` tanpa tombol bersarang. Saat aktif, mode ringkas mendapat tint permukaan aksen halus + titik aksen, sedangkan mode panjang memusatkan aksen pada switch dan ikon agar area aksen tetap di bawah `10%`.
- **`sedang_diputar` (`PK-A`)**: Menghapus gradien merah muda-ungu AI generik pada tile fallback & bilah progres. Diganti latar tile netral adaptif tema, bilah progres tipis `1.5 px` berwarna `--mod-accent-ink` solid di tepi bawah kapsul saat memutar, split tombol putar/jeda tersendiri, dan pemecahan hook/komponen modular di [src/modules/components/media/](file:///d:/kerjaan/projek-ndiri/island/src/modules/components/media/useNavbarMediaState.ts) agar setiap berkas tetap ramping dan terpisah tanggung jawabnya.

## 4. Hasil Pengujian Kualitas Q1 sampai Q10 (Sandbox Chrome Playwright)

Seluruh verifikasi otomatis dijalankan di Windows Chrome headless lewat `capture_f3_after.py` pada mode data contoh dan mode kosong/luring `[BELUM DIVERIFIKASI DI DESKTOP ASLI]`:

| Gerbang | Kriteria | Hasil Terukur | Status |
|---|---|---|---|
| `Q1` Paritas Fungsional | Interaksi & IPC modul perintis | Switch `mode_fokus` memicu `set_windows_dnd` + `set_windows_banners_hidden` (`aria-checked` `true` -> `false`); kontrol putar/jeda `sedang_diputar` memicu `smtc_action` (`aria-pressed` `true` -> `false`); popover `pantau_sistem` menjalankan `clear_temp_files` (`Bebas 128 MB`), tombol `Ikon` mengirim `broadcast_navbar_config_update`, `Escape` menutup dialog; popover `jaringan` menampilkan `Gili-Studio-5G` + hasil `Uji Ping` (`ms`) | **LULUS (Sandbox)** |
| `Q2` Minimalisme & Tanpa Potongan | Ketertiban jumlah font, elemen, nol overflow | Maksimal **2** ukuran font terbaca per slot bar (`13px` dan `11px`), nol garis berlebih; seluruh 8 matriks tema/skala memiliki `docOverflow: false` dan `issues: []` | **LULUS** |
| `Q3` Ketahanan Skala Teks & DPI | DPI `100%`, `150%`, `200%` & skala teks `100%`, `150%` | Seluruh 4 modul perintis membesar proporsional lewat `rem` pada `scale=1.5` dan `dpr=1.5`/`2.0` tanpa pemotongan (`scrollWidth <= clientWidth`) | **LULUS (Sandbox)** `[BELUM DIVERIFIKASI DI DESKTOP ASLI]` |
| `Q4` Kontras & Tema Ganda | Solid & Liquid pada latar gelap, terang, ramai | Diverifikasi visual pada `05_liquid_dark`, `06_liquid_light`, `07_liquid_busy`; label, titik status, dan kontrol terbaca tegas di kedua tema | **LULUS (Sandbox)** `[BELUM DIVERIFIKASI DI DESKTOP ASLI]` |
| `Q5` Konsistensi & Nama | Ikona Lucide seragam `1.75`, ejaan Indonesia tenang | Header popover bebas pemotongan (`Jaringan`, `Mode Fokus`), nol em dash (`\u2014`) dan nol en dash (`\u2013`) pada seluruh kode F3 | **LULUS** |
| `Q6` Gerak & Kinerja | Animasi halus, prefers-reduced-motion, bundel | Rata-rata frame animasi `6.95 ms` (`144 fps`, `maxFrameMs: 7.10 ms`) selama simulasi pembaruan sparkline/nilai; `prefers-reduced-motion: reduce` mengubah `--mod-dur-fast` menjadi `0.01ms` | **LULUS (Sandbox)** `[BELUM DIVERIFIKASI DI DESKTOP ASLI]` |
| `Q7` Privasi Data | Tanpa data pribadi asli di tangkapan layar/dokumen | Memakai data contoh (`Gili-Studio-5G`, `Senja di Pelabuhan`, `Efek Rumah Kaca`, metrik sintetis) | **LULUS** |
| `Q8` Aksesibilitas & Keyboard | Tanpa tombol bersarang, `aria-label`, ring fokus | `nested: []`, `missingLabels: []`, focus pada switch & kontrol memunculkan `outline: solid 2px` | **LULUS** |
| `Q9` Stabilitas Konsol & Runtime | Error konsol dan halaman | `console_errors: []`, `page_errors: []` setelah perbaikan mock `plugin:store|get` | **LULUS** |
| `Q10` Ukuran Bundel & Build | Dibandingkan garis dasar F0 | `dist/` total `9,301,849` byte (`9,083.84 KiB` vs F0 `9,074.18 KiB`, selisih `+9.66 KiB`); CSS `260.68 kB` (gzip `36.53 kB` vs F0 `35.29 kB`); TS `0` error; Vite `951 modules` (`2.88s`); Rust unit test `38 passed, 0 failed` | **LULUS** |

## 5. Penemuan Selama Verifikasi Visual & Perbaikan

1. **Bug double-toggle pada `useNavbarMediaState.ts`**: Panggilan `setMedia` setelah `await invoke("smtc_action")` berpotensi membalik state dua kali apabila event `"media-update"` datang sebelum promise selesai. Diperbaiki dengan pembaruan optimistik sebelum `invoke` lalu rollback hanya jika `invoke` gagal.
2. **Pemotongan judul popover `jaringan` & `mode_fokus`**: Tangkapan layar awal memperlihatkan judul `"Jaringan (Gili-St..."` dan `"Mode Fokus (Ja..."` terpotong oleh kontrol `Ikon | Panjang`. Diringkas menjadi judul bersih `"Jaringan"` (dengan baris status SSID di badan popover) dan `"Mode Fokus"`, lalu diverifikasi ulang bebas potongan pada tangkapan layar sesudah.
3. **Ikon `+ +` ganda di Pengaturan Taskbar (`3c9d57b`)**: Tombol tambah modul pada [NavbarModulesOrderCard.tsx](file:///d:/kerjaan/projek-ndiri/island/src/components/settingsWindow/navbar/NavbarModulesOrderCard.tsx) sebelumnya merender ikon `<Plus />` di samping teks `"+ Add module"` sehingga muncul ganda (`+ + Add module`). Ikon ekstra dihapus dan diverifikasi lewat tangkapan layar tombol [add_module_order_btn_en.png](file:///d:/kerjaan/projek-ndiri/island/docs/modul-redesign/sesudah/f3/add_module_order_btn_en.png).
4. **Sinkronisasi pratinjau katalog Add Module (`modules.catalog.json` & `moduleI18n.ts`)**: Dialog Tambah Modul membaca cuplikan HTML statis (`previewHtml`, `tileHtml`, `pillHtml`) di [modules.catalog.json](file:///d:/kerjaan/projek-ndiri/island/src/modules/modules.catalog.json) melalui [localizePreviewHtml](file:///d:/kerjaan/projek-ndiri/island/src/modules/moduleI18n.ts) alih-alih komponen React live. Keempat entri F3 (`pantau_sistem`, `jaringan`, `mode_fokus`, `sedang_diputar`) telah disinkronkan 1:1 dengan desain F3 beserta terjemahan EN/ID (`"Focus"` / `"Active · muted"` dan `"Fokus"` / `"Aktif · bisu"`), lalu diverifikasi via Chrome Playwright (`console_errors: []`, `page_errors: []`) pada [add_module_preview_en.png](file:///d:/kerjaan/projek-ndiri/island/docs/modul-redesign/sesudah/f3/add_module_preview_en.png) dan [add_module_preview_id.png](file:///d:/kerjaan/projek-ndiri/island/docs/modul-redesign/sesudah/f3/add_module_preview_id.png). Mulai `F4`, setiap batch wajib menyinkronkan entri `modules.catalog.json` terkait dalam batch yang sama.

## 6. Lokasi Tangkapan Layar Sesudah F3

- Folder ringkasan F3: `docs/modul-redesign/sesudah/f3/`
  - Kartu per modul: `solid_normal/`, `liquid_normal/`, `hover/`, `empty_error/`, `popover/` (`07_pantau_sistem.png`, `08_jaringan.png`, `12_mode_fokus.png`, `13_sedang_diputar.png`)
  - Lembar penuh matriks (`sheets/`): `01_solid_normal_dpi100_scale100.png` sampai `09_solid_normal_dpi200_scale100.png`
  - Pratinjau Settings Add Module EN/ID: `add_module_order_btn_en.png`, `add_module_preview_en.png`, `add_module_preview_row2_en.png`, `add_module_preview_id.png`, `add_module_preview_row2_id.png`
  - Laporan metrik otomatis: `docs/modul-redesign/sesudah/f3/quality_gates.json`

## 7. Verifikasi yang Masih Tertunda (Desktop Windows Asli)

- Komposisi kaca **Liquid** di atas DWM blur Windows 11 sesungguhnya pada layar fisik (`100%` / `125%` / `150%` DPI per-monitor + Windows Text Size Scaling `150%`) `[BELUM DIVERIFIKASI DI DESKTOP ASLI]`.
- Interaksi langsung menekan switch `mode_fokus` terhadap Windows Focus Assist / DND asli, klik `Uji Ping`, `Bersihkan Temp`, dan kontrol SMTC Spotify/browser asli di taskbar.
