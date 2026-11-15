# F2: Bahasa Desain 40 Modul Navbar Gili

Tanggal: 2026-11-15  
Branch kerja: `modul-redesign` (berdasarkan audit [F1-audit.md](file:///d:/kerjaan/projek-ndiri/island/docs/modul-redesign/F1-audit.md))  
Sifat langkah: **Gerbang desain (belum mengubah kode komponen modul)**  
Lembar spesimen interaktif: [spesimen/index.html](file:///d:/kerjaan/projek-ndiri/island/docs/modul-redesign/spesimen/index.html)

---

## Ringkasan Arah Desain (Design Read & Dials)

- **Design Read:** Panel instrumen navbar desktop Windows Gili untuk pengguna harian yang membutuhkan pembacaan data sekilas di bilah `40px` tanpa kebisingan visual, dengan dial **ENERGY 1 / RHYTHM 1 / MOTION 1**.
- **ENERGY 1 (Tenang & Presisi):** Nilai utama dan status langsung terbaca melalui kontras tipografi dan opasitas, bukan melalui bingkai berlapis, gradien warna-warni, atau glow.
- **RHYTHM 1 (Seragam Terstruktur):** Ke-40 modul tunduk pada tinggi dasar `40px`, radius seragam, skala `4px`, dan struktur pola terpadu, dengan variasi tata letak hanya ketika jenis data berbeda secara intrinsik (`P1` s.d. `P8` dan `PK`).
- **MOTION 1 (Bermakna & Terkendali):** Transisi hanya berjalan pada interaksi pointer/keyboard (`150ms`), perubahan angka atau progres (`160ms s.d. 240ms`), dan bukaan popover (`180ms`). Tidak ada animasi berulang dekoratif selain visualisasi fungsional aktif (`visualizer`, `suara_ambient`), serta seluruh gerak tunduk pada `@media (prefers-reduced-motion: reduce)`.

---

## 1. Sistem Token Visual (Berbasis `--taskbar-*`)

Bahasa desain ini mewarisi variabel tema pada [taskbarTheme.css](file:///d:/kerjaan/projek-ndiri/island/src/styles/taskbarTheme.css) dan menyelaraskannya ke token modul `--mod-*`. Selama ini `0` modul memakai `--taskbar-*` dan bergantung pada override `!important` di [App.css](file:///d:/kerjaan/projek-ndiri/island/src/App.css#L74-L164).

### 1.1 Perubahan dari Token Existing dan Alasannya

1. **Propagasi `data-taskbar-theme` dan `--taskbar-accent` dinamis dari `NavbarApp.tsx`:** Saat ini [NavbarApp.tsx](file:///d:/kerjaan/projek-ndiri/island/src/components/navbar/NavbarApp.tsx#L44-L50) hanya mengatur `data-taskbar-light` tanpa `data-taskbar-theme="solid" | "liquid"` dan tidak menyalurkan `config.accent` ([types/navbar.ts](file:///d:/kerjaan/projek-ndiri/island/src/types/navbar.ts#L102-L109)) ke CSS variable. Pada implementasi nanti, root navbar menyetel keduanya sehingga tema Solid dan Liquid serta 6 pilihan aksen pengguna aktif otomatis tanpa hardcoded hex.
2. **Penyelarasan biru aksen isi dari `#3882F6` ke `#2563EB`:** Pengujian kontras WCAG 2.x menunjukkan teks putih `#FFFFFF` di atas `#3882F6` (dipakai pada `DEFAULT_NAVBAR_CONFIG.accent` dan `TRIGGER_FOCUS_RING`) hanya mencapai `3.69:1` (gagal `4.5:1` untuk teks `11px-13px`). Nilai `#2563EB` yang sudah ada pada `--taskbar-accent` di [taskbarTheme.css](file:///d:/kerjaan/projek-ndiri/island/src/styles/taskbarTheme.css#L36) mencapai `5.17:1` dan dipakai untuk fill aksen.
3. **Penambahan `--mod-accent-ink` terpisah dari `--mod-accent-fill`:** Pada tema gelap (`Solid` maupun `Liquid` di atas latar putih), `#2563EB` sebagai warna ikon/teks di atas kapsul hanya memberi kontras `2.13:1` s.d. `3.71:1`. Token `--mod-accent-ink` (`#7CB3FA` di gelap, `#1D4ED8` di terang) diturunkan secara dinamis agar teks, stroke grafik, dan ring fokus mencapai `>= 5.8:1`.
4. **Kalibrasi Scrim Permukaan `Liquid` (`--mod-surface`):** Kelas lama `bg-white/[0.06]` gagal menjaga kontras di `Liquid Light` dan `Liquid Busy` (temuan F0/F1). Di mode `Liquid`, kapsul modul memakai scrim netral terkalibrasi (`rgba(11, 13, 19, 0.72)` untuk dock gelap; `rgba(255, 255, 255, 0.84)` untuk permukaan terang) sehingga dock tetap menampilkan efek kaca Wallpaper, sementara isi teks modul tetap memenuhi `>= 4.5:1` bahkan di atas wallpaper putih murni `#FFFFFF`.
5. **Desaturasi Warna Semantik:** Warna status `#10b981`, `#ef4444`, dan `#f59e0b` digeser ke nada yang lebih tenang dan merata kontrasnya (`--mod-status-ok`, `--mod-status-warn`, `--mod-status-err`) serta dibatasi penggunaannya hanya pada indikator status nyata.

### 1.2 Token Warna, Elevasi, Opasitas, dan Rasio Kontras Terukur

Pengujian dilakukan terhadap latar belakang terburuk (kapsul `Liquid Gelap` di atas wallpaper `#FFFFFF` menjadi efektif `#2F3136`, serta `Liquid Terang` di atas wallpaper `#090D16` menjadi efektif `#F0F0F1`):

| Token CSS Modul | Dasar Repo | Solid Gelap | Liquid Gelap (di atas `#FFF`) | Solid Terang | Liquid Terang (di atas `#090D16`) | Rasio Terukur (Terburuk) |
|---|---|---|---|---|---|---|
| `--mod-dock-bg` | `--taskbar-bg` | `#000000` | `rgba(18, 20, 28, 0.56)` | `#F4F5F7` | `rgba(241, 245, 249, 0.76)` | Kontainer Tingkat 0 |
| `--mod-surface` | `--taskbar-subtle-bg` | `rgba(255, 255, 255, 0.06)` (`#0F0F0F`) | `rgba(11, 13, 19, 0.72)` | `#FFFFFF` | `rgba(255, 255, 255, 0.84)` | Elevasi Tingkat 1 |
| `--mod-surface-hover` | `--taskbar-surface-hover` | `rgba(255, 255, 255, 0.11)` | `rgba(18, 21, 30, 0.84)` | `rgba(15, 23, 42, 0.06)` | `rgba(241, 245, 249, 0.94)` | Elevasi Tingkat 1 |
| `--mod-popover-bg` | `--taskbar-card` | `rgba(18, 20, 26, 0.96)` | `rgba(17, 19, 26, 0.88)` | `#FFFFFF` | `rgba(250, 251, 253, 0.94)` | Elevasi Tingkat 2 |
| `--mod-border` | `--taskbar-border` | `rgba(255, 255, 255, 0.09)` | `rgba(255, 255, 255, 0.16)` | `rgba(15, 23, 42, 0.10)` | `rgba(15, 23, 42, 0.14)` | Garis luar halus |
| `--mod-control-border` | `--taskbar-control-border` | `rgba(255, 255, 255, 0.36)` | `rgba(255, 255, 255, 0.38)` | `#64748B` | `#64748B` | `>= 3.3:1` (WCAG 1.4.11) |
| `--mod-text` | `--taskbar-text` | `#F4F4F5` | `#F4F4F5` | `#111827` | `#111827` | `11.84:1` (Gelap), `15.58:1` (Terang) |
| `--mod-text-muted` | `--taskbar-text-muted` | `#B9C0CC` | `#B9C0CC` | `#52525B` | `#52525B` | `7.11:1` (Gelap), `6.79:1` (Terang) |
| `--mod-accent-fill` | `--taskbar-accent` | `#2563EB` (tinta `#FFFFFF`) | `#2563EB` (tinta `#FFFFFF`) | `#1D4ED8` (tinta `#FFFFFF`) | `#1D4ED8` (tinta `#FFFFFF`) | `5.17:1` (Gelap), `6.70:1` (Terang) |
| `--mod-accent-ink` | Baru (turunan aksen) | `#7CB3FA` | `#7CB3FA` | `#1D4ED8` | `#1D4ED8` | `6.00:1` (Gelap), `5.88:1` (Terang) |
| `--mod-accent-tint` | `--taskbar-chip-active` | `rgba(37, 99, 235, 0.18)` | `rgba(37, 99, 235, 0.24)` | `rgba(29, 78, 216, 0.12)` | `rgba(29, 78, 216, 0.14)` | `< 10%` area bila dipakai |
| `--mod-status-ok` | `--taskbar-status-green` | `#67CFA3` | `#67CFA3` | `#166534` | `#166534` | `6.84:1` (Gelap), `6.26:1` (Terang) |
| `--mod-status-warn` | `--taskbar-warning-text` | `#E9B95B` | `#E9B95B` | `#92400E` | `#92400E` | `7.16:1` (Gelap), `6.23:1` (Terang) |
| `--mod-status-err` | `--taskbar-status-red` | `#F48F8F` | `#F48F8F` | `#991B1B` | `#991B1B` | `5.68:1` (Gelap), `7.30:1` (Terang) |

Aturan 6 aksen sistem (`#3882F6` dikalibrasi menjadi `#2563EB`, `#14B8A6`, `#A855F7`, `#F43F5E`, `#F59E0B`, `#22C55E`): warna tombol isi memakai tinta kontras tinggi otomatis (`#FFFFFF` atau `#090D16` sesuai luminansi relatif), sedangkan `--mod-accent-ink` dicerahkan/digelapkan untuk selalu lulus `>= 4.5:1`.

### 1.3 Token Tipografi, Jarak, Radius, Ikon, dan Gerak

- **Keluarga huruf:** `'Inter', 'SF Pro Display', 'Segoe UI', system-ui, sans-serif` (selaras dengan [tailwind.config.js](file:///d:/kerjaan/projek-ndiri/island/tailwind.config.js#L10)), `font-variant-numeric: tabular-nums` wajib pada semua nilai numerik dan hitung mundur.
- **Skala Ukuran Font Terbatas (6 langkah, tanpa ukuran di bawah `11px`):**
  - `--mod-fs-xs`: `11px` (`weight: 500`, `line-height: 1.15`) untuk sublabel sekunder, unit, chip ringkas, strip hari kalender.
  - `--mod-fs-sm`: `12px` (`weight: 500 | 600`, `line-height: 1.2`) untuk label kontrol di bar/popover dan teks isi popover.
  - `--mod-fs-md`: `13px` (`weight: 600`, `line-height: 1.15`) untuk nilai/judul utama pada bar modul lengkap.
  - `--mod-fs-lg`: `15px` (`weight: 600`, `line-height: 1.25`) untuk judul header popover.
  - `--mod-fs-xl`: `20px` (`weight: 600`, `line-height: 1.1`) untuk metrik sorotan sedang di popover (suhu, skor AQI, total liter).
  - `--mod-fs-2xl`: `28px` (`weight: 600`, `line-height: 1.05`) untuk penghitung utama di popover (`Pomodoro`, `Istirahat Mata`).
- **Bobot & Kapitalisasi:** Hanya `500` (`font-medium`) dan `600` (`font-semibold`). Huruf besar kecil kalimat; dilarang ALL CAPS kecuali singkatan baku (`CPU`, `RAM`, `GPU`, `AQI`, `VPN`, `WIB`, `UTC`, `GB`, `MB`, `Hz`).
- **Sistem Jarak (kelipatan `4px`) & Ukuran Bar:**
  - `--mod-space-1`: `4px`, `--mod-space-2`: `8px`, `--mod-space-3`: `12px`, `--mod-space-4`: `16px`, `--mod-space-5`: `20px`, `--mod-space-6`: `24px`.
  - **Tinggi & lebar bar:** `min-height: 40px` (`40px` penuh pada skala teks 100%, `padding: 4px 12px` untuk lengkap; `min-width: 40px`, `padding: 0 8px` atau kotak `40x40px` untuk ringkas). Batas lebar label memakai satuan karakter **`ch`** (`--mod-label-max: 16ch`) alih-alih `max-w-[95px]` tetap agar mengikuti Skala Teks Windows 150% tanpa terpotong dini.
  - **Lebar Popover (hanya 2 ukuran standar):** `--mod-popover-sm: 272px` (kontrol cepat, progres, status) dan `--mod-popover-md: 304px` (daftar tugas/acara/clipboard, kalkulator, jaringan/sistem). Padding dalam `12px`, celah blok `12px`, celah baris `4px` s.d. `8px`.
- **Radius (hanya 4 langkah):**
  - `--mod-radius-control`: `8px` (tombol kontrol dalam bar/popover, baris interaktif popover).
  - `--mod-radius-capsule`: `12px` (kapsul pemicu modul di taskbar).
  - `--mod-radius-popover`: `16px` (wadah `NavbarPopoverShell`).
  - `--mod-radius-pill`: `9999px` (cincin, titik status, switch, chip angka ringkas).
- **Ikon & Data Visual (`1.5px` dan `1.75px`):**
  - **Alasan pilihan ikon (Antislop R-04):** Seluruh 40 modul memakai satu keluarga ikon vektor monoline ujung membulat (`stroke-width: 1.75px`, `stroke-linecap: round`, `stroke-linejoin: round`) karena di panel instrumen `40px`, ketebalan `1.75px` menyeimbangkan berat visual huruf `Inter` `500/600` tanpa menutupi angka `tabular-nums`. Ukuran standar: `16px` (mode ringkas), `14px` (mode lengkap & tombol utama popover), `12px` (chip/indikator mikro). Tanpa emoji.
  - **Cincin & Sparkline:** Garis stroke konsisten `1.5px` (ubah dari `2.2px-2.5px`), ukuran cincin `24x24px` (ringkas dan lengkap agar konsisten). Sparkline memakai `<polyline>` `1.5px` tanpa sumbu, tanpa grid, tanpa legenda.
- **Gerak (`Motion`):**
  - `--mod-ease-out`: `cubic-bezier(0.22, 1, 0.36, 1)`
  - `--mod-dur-fast`: `150ms` (hover, focus, press `:active`)
  - `--mod-dur-mid`: `200ms` (perpindahan state toggle/tab, bukaan popover `180ms`)
  - `--mod-dur-value`: `220ms` (transisi angka dan `stroke-dashoffset` progres/cincin)

---

## 2. Anatomi & Aturan Konten per Pola (`P1` s.d. `P8` + `PK`)

Semua pola memenuhi **Batas Minimalis Terukur**:
- **Ringkas:** maksimal `2` elemen visual (ikon + 1 nilai/titik status singkat, atau cincin + 1 simbol/nilai singkat).
- **Lengkap:** maksimal `4` elemen visual berbeda, maksimal `3` ukuran font (di bar umumnya hanya `13px` + `11px`), maksimal `2` warna di luar netral (1 warna fungsional: aksen sistem atau 1 warna status nyata), dan maksimal `1` garis pemisah halus bila benar-benar memisahkan dua kolom.
- **Popover (Tingkat Elevasi 2):** Header (judul `15px` + tombol switch `Ikon`/`Panjang` pakai `radius 8px`), dipisahkan tepat `1` garis `--mod-border`, diikuti daftar/kontrol tanpa kartu berborder di dalam kartu (baris daftar memakai latar transparan dan highlight `--mod-surface-hover` saat disentuh).
- **Perbaikan Bug Nested Interactive DOM (10 modul F1):** Seluruh modul dengan kontrol sekunder langsung di bar (`pomodoro`, `istirahat_mata`, `to_do_fokus`, `desktop_virtual`, `mode_fokus`, `tangkap_layar`, `kontrol_media`, `hotspot_vpn`, `suara_ambient`, `sedang_diputar`) menggunakan `<div role="group" class="mod-split">` dengan tombol `<button type="button">` bersaudara. Tidak ada lagi `<button>` di dalam `<div role="button">`, sehingga seluruh kontrol bar dan target ketuk (`min 24px` pada rel `40px` untuk aksi mikro sekunder, penuh `40px` untuk pembuka popover) tetap bekerja 100% sesuai aturan proyek.

| Kode & Nama Pola | Modul (`40` Total) | Anatomi Ringkas (`min 40px`) | Anatomi Lengkap (`min-h 40px, px-3, gap-2`) | Aturan Konten, Pemotongan (`ch`), & Angka Panjang |
|---|---|---|---|---|
| `P1` Nilai Tunggal & Telemetri (`5`) | `jaringan`, `output_audio`, `cuaca`, `kutipan_harian`, `kualitas_udara` | Ikon `16px` + indikator tunggal: dot `6px` status nyata (`jaringan`, `output_audio`) atau chip/nilai tenang `11px` (`24°`, `AQI 38`); `kutipan_harian` ikon saja | `[Ikon 14px]` + kolom `[Nilai utama 13px/600]` + `[Sublabel 11px/500]` (maks. 3 elemen) | `kutipan_harian` dibatasi `18ch` + sublabel tetap `"Kutipan hari ini"`. Jaringan: jika `>= 1000 Mb/s` ubah ke `1,2 Gb/s`. `output_audio`: `14ch` nama perangkat + `Vol 68%`. |
| `P2` Cincin Progres & Nilai (`7`) | `pomodoro`, `water_tracker`, `baterai_daya`, `penyimpanan`, `hitung_mundur`, `progres_hari`, `istirahat_mata` | Cincin `24px` (`stroke 1.5px`) + isi tengah tunggal: angka `11px/600` maks. 3 digit (`82`, `7h`, `61`) atau ikon `12px` (`Droplet`, `HardDrive`, `Eye`, status play). | `[Cincin 24px (1.5px)]` + `[Nilai 13px/600]` + `[Sublabel 11px/500]`; khusus `pomodoro` & `istirahat_mata` + `[Tombol split Play/Pause 24x24px]` (maks. 4 elemen). | Angka di dalam cincin ringkas maks `3` karakter (`100` tanpa `%` atau ikon penuh). `hitung_mundur` menyamakan metafora cincin pada ringkas & lengkap. `progres_hari` mengganti bar gradien di lengkap dengan cincin yang sama. |
| `P3` Mini Grafik & Rasio (`5`) | `pantau_sistem`, `gpu_suhu`, `mixer_suara`, `baterai_perangkat`, `waktu_layar` | Ikon `16px` + angka singkat tenang `11px/600` (`18%`, `54°`, `85%`, `2j`); `mixer_suara` ikon saja. | `[Grafik 1.5px: Sparkline SVG 28x16 / 3 bar netral / track proporsi 32x4px]` + `[Nilai 13px/600]` + `[Sublabel 11px/500]` (maks. 3 elemen). | Mengganti 6 balok tebal pada `pantau_sistem` & `gpu_suhu` menjadi kurva SVG `<polyline stroke-width="1.5">`. `baterai_perangkat` memakai kapsul bar proporsi rapi + angka `85%`. `waktu_layar` memakai track proporsi 3 tingkat opasitas 1 warna aksen. |
| `P4` Hitung Mundur & Jadwal (`3`) | `acara_berikutnya`, `jadwal_kelas`, `waktu_sholat` | Ikon `16px` + chip waktu singkat tenang `11px/600` (`45m`, `17.15`, `24m`). Diseragamkan termasuk `waktu_sholat`. | `[Ikon 14px]` + `[Nama acara/kuliah/sholat 13px/600, max 16ch]` + `[Jam · selisih 11px/500]` | Jika selisih `< 0` sampai `-30m` tampil `"Skrg"`/`"Berlangsung"`. Jika `>= 60m`, tampil `1j 25m` (lengkap) dan `2j` (ringkas). |
| `P5` Daftar Prioritas & Streak (`2`) | `to_do_fokus`, `streak_kebiasaan` | Ikon `16px` + angka sisa/streak `11px/600` (`3`, `7h`) dengan latar chip netral tinggi-kontras. | `to_do_fokus`: `[Split <button> centang 20px]` + `[Tombol tugas 13px/600 max 16ch + "3 tersisa" 11px]`. `streak`: `[Ikon Flame 14px]` + `["7 hari" 13px]` + `[Nama kebiasaan 11px]`. | Ikon pemicu & daftar memakai bentuk seragam (lingkaran centang / flame). Jika nama kebiasaan `> 14ch`, dipotong elipsis bersih. |
| `P6` Tangkap Cepat & Utilitas Input (`6`) | `catat_cepat`, `clipboard`, `peluncur_cepat`, `kalkulator_konverter`, `text_snippet`, `drop_zone_mini` | Ikon `16px` + jumlah item opsional `11px/600` (`catat_cepat`, `clipboard`, `drop_zone_mini`). Menghapus border putus-putus `drop_zone_mini`. | `[Ikon 14px]` + `[Ekspresi / pratinjau 13px/600 max 16ch]` + `[Meta/aksi 11px/500]` (mis. `3 catatan`, `= 36`, `;tq`, `Taruh file`). | Hasil kalkulator `> 9` digit diformat notasi ringkas (`1,24e9`) agar tidak meluber. `drop_zone_mini` memakai border putus-putus aksen **hanya** selama pointer menyeret berkas (`drag-over`). |
| `P7` Aksi Cepat & Pengatur Status (`7`) | `desktop_virtual`, `mode_fokus`, `tangkap_layar`, `kontrol_media`, `privasi_kamera_mic`, `hotspot_vpn`, `suara_ambient` | Ikon `16px` + `1` titik status nyata `6px` bila siaga/aktif (`mode_fokus`, `privasi_kamera_mic`, `hotspot_vpn`, `suara_ambient`) atau ikon netral polos. | Split `div[role="group"]`: tombol popover `[Ikon + Label status]` + tombol kontrol aksi sejajar (`Switch 28x16`, pil `Area`/`Layar`, 3 tombol media `24x24px`, atau pil `VPN`/`Hotspot`). `privasi_kamera_mic` tetap 1 kapsul. | Nama virtual desktop `max 10ch` + maks. 4 titik desktop di bar (bila `> 4`, tampil `"2 / 6"`). `privasi_kamera_mic` memakai `--mod-status-warn` (amber tenang) saat merekam, bukan hijau emerald. |
| `P8` Pasangan Nilai Berdampingan (`1`) | `jam_dunia` | Ikon `Globe 16px` + kode lokasi utama `11px/500` (`WIB` / `Tyo`). | `[Kota 1: "Tyo 17.42" 12px/600 + "Tokyo" 11px]` + `[1 garis 1px x 16px]` + `[Kota 2: "Lon 08.42" 12px/600 + "London" 11px]` | Kode kota menggunakan title case (`Tyo`, `Lon`), hanya singkatan resmi zona waktu (`WIB`, `UTC`) yang memakai kapital. Lebar tiap kolom min `6ch`, maksimal `10ch`. |
| `PK-A` Media Now Playing | `sedang_diputar` | Sampul mini `24x24px` (`radius 6px`, atau ikon `Music`) + titik status aktif saat memutar. | `[Sampul 26x26px]` + `[Judul 13px max 16ch + Artis 11px]` + `[Split tombol Play/Pause 24px]` + garis progres `1.5px` di tepi bawah memakai `--mod-accent-ink`. | Menghapus gradasi neon pink-indigo dan seekbar 3 warna. Sampul dibatasi `radius 6px`; jika tak ada cover, tampil kotak netral `--mod-surface-hover` + ikon `Music`. |
| `PK-B` Audio Spectrum | `visualizer` | `4` batang vertikal `2px` (`gap 2px`, radius penuh) memakai warna netral + puncak `--mod-accent-ink`. | `9` batang vertikal `2px` (`gap 3px`, tinggi `4px..20px`) terpusat dalam kapsul `px-3` memakai skala opasitas 1 aksen sistem (bukan pelangi 5 warna). | Tidak ada teks kecuali kondisi error/jeda di tooltip (`Pemutar dijeda`). Saat jeda: 9 batang mendatar pada tinggi `3px` di opasitas `0.35`. |
| `PK-C` Calendar Strip | `kalender_mini` | Tumpuk `Nov` (`11px/500`, muted) + `15` (`13px/600` tabular-nums) di kotak `40x40px` (`line-height: 1.05`). | Baris 7 kolom ringkas (`S`..`M` hari ini ditandai pil `--mod-accent-fill`, teks `11px/600`), tetap muat pada tinggi `min 40px`. | Mengganti 4 ukuran sub-10px (`7.5, 8, 9.5, 14px`) dan `NOV` ALL CAPS menjadi title case `Nov` (`11px`) + angka `13px`. |
| `PK-D` Check-in Mood | `check_in_mood` | Ikon ekspresi `16px` (`Smile`/`Meh`/`Frown`) sesuai mood terpilih + dot status lembut jika sudah mengisi hari ini. | `[Status mood saat ini 13px/600, max 10ch]` + `[5 tombol titik tingkat mood sejajar]`, memakai gradasi kejelasan netral ke `--mod-accent-fill` (bukan 5 warna pelangi di bar). | Saat belum check-in, tampil `"Mood"` / `"Belum isi"`. Saat memilih salah satu titik pada bar langsung tersimpan; klik teks membuka popover riwayat & catatan. |

---

## 3. Keadaan Standar (`9` Keadaan per Pola)

Setiap komponen modul wajib mendukung kesembilan keadaan secara konsisten, dapat diakses keyboard, dan tidak mengandalkan warna saja:

| Kode | Keadaan | Perlakuan Visual Standar | Perilaku & Mikroskopi Singkat |
|---|---|---|---|
| `N` | **Normal** | Latar `--mod-surface`, border `--mod-border`, teks `--mod-text` + `--mod-text-muted`. | Menunjukkan 1 fokus nilai terkini; klik membuka popover atau memicu aksi tombol split. |
| `H` | **Hover** | Latar `--mod-surface-hover`, border `--mod-border-hover` dalam `150ms`. `cursor: pointer`. | Memunculkan tooltip ringkas di atas/bawah dock setelah tunda standar. |
| `F` | **Fokus Keyboard** | `outline: 2px solid var(--mod-accent-ink); outline-offset: 2px;` melalui `:focus-visible`. | Tab mengalir wajar ke tombol utama lalu tombol split; `Enter`/`Space` mengaktifkan; `Escape` menutup popover. |
| `A` | **Aktif / Ditekan** | Saat ditekan (`:active`): `transform: scale(0.98)` (`120ms`). Saat aktif/terbuka (`aria-pressed`/`aria-expanded`): tint `--mod-accent-tint` + border aksen. | Untuk modul toggle (`mode_fokus`, `hotspot_vpn`, `pomodoro`), kapsul tetap netral kecuali ikon/chip/switch aktif yang memakai aksen (`< 10%` luas). |
| `D` | **Nonaktif** | Atribut `disabled` atau `aria-disabled="true"`: opasitas elemen `0.48`, `cursor: not-allowed`, hover/press dimatikan. | Tidak dapat diaktifkan atau membuka popover ketika modul atau fitur OS dimatikan secara global. |
| `L` | **Memuat** | Bilah shimmer netral halus (`height: 10px, width: 44px, radius: 4px`) atau angka tetap dengan label `"Memuat..."` (maks. 2 detik sebelum fallback). | Under `prefers-reduced-motion: reduce`, shimmer berhenti animasinya dan menampilkan `"Memuat..."` statis. |
| `K` | **Kosong** | Ikon redup `--mod-text-muted`, label singkat 2 baris: `"Kosong"` / `"Belum ada acara"` + sublabel `"Ketuk tambah"`. | Tidak pernah menampilkan kartu kosong bisu; popover menyebut alasan dan tombol/input untuk mengisi (Antislop R-27). |
| `E` | **Error** | Ikon + tepi status tenang `--mod-status-err` (tanpa merah neon) + teks `"Gagal muat"` / `"Ketuk ulang"`. | Menghentikan bug lama `"Memuat..."` permanen di `cuaca` & `kualitas_udara`. Popover menyediakan tombol `"Coba lagi"`. |
| `I` | **Izin Ditolak** | Ikon + teks `--mod-status-warn` (`"Butuh izin"` / `"Akses dibatasi"`) pada `hotspot_vpn`, `privasi_kamera_mic`, `cuaca`, `waktu_layar`. | Popover menjelaskan izin Windows/Administrator yang diperlukan beserta 1 tombol pintas ke Pengaturan Windows terkait. |

---

## 4. Standar Gerak (`Motion`) & Aksesibilitas Gerak

1. **Interaksi Pointer/Keyboard:** `transition: background-color 150ms, border-color 150ms, transform 150ms` dengan kurva tunggal `cubic-bezier(0.22, 1, 0.36, 1)`.
2. **Perubahan Angka (`roll` / `crossfade`):** Ketika nilai primer berubah (`23:40 -> 23:39`, `18% -> 24%`, `24° -> 25°`), angka baru masuk selama `180ms` dengan translasi vertikal ringan `4px -> 0` + `opacity: 0 -> 1` (menggunakan `key` nilai pada `<span>` terisolasi agar tidak menggeser tata letak di sampingnya berkat `tabular-nums`).
3. **Cincin & Grafik Progres:** `transition: stroke-dashoffset 220ms cubic-bezier(0.22, 1, 0.36, 1), stroke 180ms`. Tidak ada putaran loading tanpa henti kecuali pada proses verifikasi jaringan manual sementara (`Uji Ping` / `Muat ulang`).
4. **Masuk & Keluar Popover:** Masuk dalam `180ms` (`opacity 0->1, translateY(6px)->0, scale(0.985)->1`); keluar `150ms`.
5. **Gerak Berulang Terkontrol:** Dibatasi ketat hanya pada `visualizer` saat `isPlaying === true` dan indikator gelombang lembut `suara_ambient` saat `isPlaying === true`. Semua titik status (`jaringan`, `privasi_kamera_mic`, `hotspot_vpn`, `mode_fokus`) tampil **statis** tanpa `animate-pulse`.
6. **Penghormatan OS (`prefers-reduced-motion: reduce`):** Menyetel `--mod-dur-fast: 0.01ms`, `--mod-dur-mid: 0.01ms`, `--mod-dur-value: 0.01ms`, menonaktifkan animasi roll/scale, dan membekukan batang `visualizer` pada bentuk spektrum statis seimbang.

---

## 5. Contoh Penerapan Sebelum vs Sesudah (3 Modul dari Pola Berbeda)

| Aspek | Sebelum (Implementasi Audit F1) | Sesudah (Bahasa Desain F2) |
|---|---|---|
| **1. `P1` `jaringan`** ([NetNavbarModule.tsx](file:///d:/kerjaan/projek-ndiri/island/src/modules/components/NetNavbarModule.tsx)) | **Bar:** `font-bold` `11.5px` + `10px`, `#10b981` langsung pada ikon. **Popover:** `width: 272px`, 3 kartu kotak `grid-cols-3` masing-masing berborder + 3 warna terpisah (`emerald-400`, `sky-400`, `amber-300`), tombol Wi-Fi berwarna hijau penuh berbeda dengan tombol Uji Ping. | **Bar (`40px`):** `Wifi 14px` netral/status tenang (`#67CFA3` / `#166534`) + `↓ 24,8 Mb/s` (`13px/600 tabular-nums`) + `↑ 4,2 · 18 ms` (`11px/500`). **Popover (`272px`):** Tanpa kotak berborder di dalam popover; 3 kolom metrik datar di atas 1 baris grid + 1 garis pemisah header + tombol sejajar (`Uji Ping` sekunder netral + `Wi-Fi` aksen sistem). Kontras di Liquid atas putih naik ke `>= 6.8:1`. |
| **2. `P3` `pantau_sistem`** ([SystemNavbarModule.tsx](file:///d:/kerjaan/projek-ndiri/island/src/modules/components/SystemNavbarModule.tsx)) | **Ringkas:** Ikon `Cpu` + badge bulat hijau terang `#10b981` dengan teks `9px bold` `#052e16`. **Lengkap:** 6 balok tebal vertikal (`w-[2.5px]`) `#10b981/#34d399` + `11.5px font-bold`. **Popover:** `268px`, bar hijau CPU + bar sky RAM + tombol `Task Mgr` emerald. | **Ringkas:** `Cpu 16px` + chip tenang `18%` (`11px/600`, tanpa hijau neon). **Lengkap:** Kurva sparkline SVG `<polyline>` tipis `1.5px` (`28x16px`) berwarna aksen/ok tenang + `CPU 18%` (`13px/600`) + `RAM 53%` (`11px/500`). **Popover (`272px`):** Dua baris metrik datar dengan track tipis `4px` dalam 1 palet terpadu + aksi bersih tanpa kotak tambahan. |
| **3. `P7` `mode_fokus`** ([FocusNavbarModule.tsx](file:///d:/kerjaan/projek-ndiri/island/src/modules/components/FocusNavbarModule.tsx)) | **Warna:** Ungu hardcoded `#c084fc`, `#a855f7`, `#e9d5ff` walau aksen user biru. **DOM:** `<button>` switch terkurung di dalam `<div role="button">` (bug nested interactive element). **Keadaan:** Tidak ada `disabled`, `:active`, atau focus terkalibrasi. | **Warna:** Menggunakan `--mod-accent-tint` saat aktif dan `--mod-accent-fill` pada thumb/track switch (luas warna aksen `< 10%`), netral di saat nonaktif. **DOM:** Split `div[role="group"]` memisahkan `<button>` pembuka popover (`min-w-0`) dengan `<button role="switch" aria-checked>` di sisi kanan (`w-8 h-5` target nyaman). **Keadaan:** Lengkap hingga `:active`, `disabled`, dan `izin_ditolak`. |

---

## 6. Daftar Hal yang Sengaja Tidak Dilakukan (Menjaga Minimalisme)

1. **Tidak memakai gradasi multi-warna, glow neon, atau bayangan kapsul berlebihan** pada modul bar (`sedang_diputar`, `progres_hari`, `visualizer`, `check_in_mood`).
2. **Tidak menaruh kartu berbingkai di dalam popover** (`card-inside-card` di `jaringan`, `acara_berikutnya`, `jadwal_kelas`, `clipboard`, `text_snippet`, dll.); pemisahan cukup lewat spasi `8px`, berat huruf `600/500`, dan latar hover saat disentuh.
3. **Tidak memakai ukuran font `< 11px`, bobot `700`/`800`, maupun ALL CAPS penuh** di mana pun pada modul (`7.5px`/`8px`/`8.5px`/`9px`/`9.5px` dihapus total).
4. **Tidak memakai emoji atau ilustrasi grafis** di keadaan kosong/error.
5. **Tidak menyalakan animasi loop (`animate-pulse`) pada titik status** (`jaringan`, `suara_ambient`, `privasi_kamera_mic`); titik hanya berubah warna dan teks status saat kondisi benar-benar aktif.
6. **Tidak memakai garis putus-putus permanen (`border-dashed`)** pada kondisi diam (`drop_zone_mini`).
7. **Tidak menggunakan kaca buram (`backdrop-filter`) pada setiap kartu kecil di dalam popover**, melainkan hanya pada wadah utama `NavbarDock` / `NavbarPopoverShell` agar hierarki permukaan tetap jelas (maks. 2 tingkat elevasi).

---

## 7. Keputusan Konservatif F1 yang Dibawa ke Gerbang F2

Untuk mematuhi aturan proyek (tidak menghapus fitur yang ada tanpa izin eksplisit pemilik), Bahasa Desain F2 menetapkan default konservatif berikut untuk ditinjau pada **Lembar Spesimen HTML Interaktif**:
- Seluruh tombol aksi inline yang sudah ada di bar (`pomodoro`, `istirahat_mata`, `to_do_fokus`, `desktop_virtual`, `mode_fokus`, `tangkap_layar`, `kontrol_media`, `hotspot_vpn`, `suara_ambient`, `sedang_diputar`) **dipertahankan utuh** menggunakan arsitektur split DOM (`<button>` bersaudara tanpa nesting).
- `waktu_sholat` di mode ringkas diseragamkan agar ikut menampilkan chip hitung mundur singkat (`24m`) seperti `acara_berikutnya` dan `jadwal_kelas`.
- `privasi_kamera_mic` digeser ke warna semantik peringatan tenang (`--mod-status-warn` amber) saat kamera/mik sedang merekam agar tidak rancu dengan status "aman/sehat".
- `peluncur_cepat` mempertahankan label yang jujur terhadap perilaku saat ini (`Buka cepat` / `Run · Web`) sampai pintasan/indeks global ditambahkan pada tugas terpisah.

---

## 8. Verifikasi Lembar Spesimen (Antislop Delivery Gate)

- **Lokasi spesimen:** [spesimen/index.html](file:///d:/kerjaan/projek-ndiri/island/docs/modul-redesign/spesimen/index.html)
- **Status verifikasi di browser sandbox (`[BELUM DIVERIFIKASI DI DESKTOP ASLI]`):** **LULUS (Playwright Chrome `1366x900` & `375x812`)** setelah 2 perbaikan hasil uji interaktif dan inspeksi visual:
  1. Mempersempit delegated click handler tombol kontrol ke selector `button[data-*]` agar tidak tertangkap atribut `data-brightness` milik wadah `.theme-shell` saat mengetuk kontrol split atau kapsul modul di dalam bar.
  2. Menyesuaikan titik awal progres contoh `Pomodoro` (`73%` / `18:19`) agar kontras busur aktif cincin `1.5px` terhadap jalur track tampak tegas, serta menonaktifkan `position: sticky` bilah kontrol di layar `<= 900px`.
- **Hasil uji otomatis terakhir (`verify_f2_specimen.py`):**
  - `CONSOLE_ERRORS: 0`, `PAGE_ERRORS: 0`, `FAILED_REQUESTS: 0`
  - Overflow horizontal: `False` (`1366px` awal), `False` (permukaan terang + skala teks `150%`), dan `False` (`375x812` mobile)
  - Uji interaktif penuh: pengalih latar (`Gelap`/`Terang`/`Ramai`), permukaan dock (`Gelap`/`Terang`), `6` warna aksen sistem, skala teks `100%`/`150%`, tombol `Kurangi Gerak`, `Ubah Nilai Langsung`, tampilan dock `Lengkap`/`Ringkas`, filter pola (`4 PK` / `8 Core` / `12 All`), seluruh kontrol split (`Focus`, `Todo`, `Pomodoro`, titik `Mood`) beserta aktivasi keyboard `Enter`, buka popover dari kapsul maupun pemicu lalu tutup `Escape`, dan pemulihan keadaan `Error` lewat tombol `Coba lagi` (`9` keadaan teruji).
  - Validasi statis teks: `40/40` ID modul katalog tercakup (`spec_missing=[]`, `f2_missing=[]`), `0` em/en dash (`spec_dashes=0`, `f2_dashes=0`).
  - Efek kaca transparan native Windows (Mica/Acrylic), rendering multi-DPI Windows asli, dan integrasi navbar aktif bertanda **`[BELUM DIVERIFIKASI DI DESKTOP ASLI]`** untuk diverifikasi pada tahap `F3`/`F5`.
