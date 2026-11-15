# STATUS PROYEK VIDEO GILI (REMOTION)

Dokumen serah terima status proyek video perkenalan Gili (protokol P7). Setiap awal sesi baru wajib membaca instruksi utama proyek video dan berkas ini terlebih dahulu. Persetujuan pemilik tidak boleh disimpulkan dari berkas ini; setiap langkah baru menunggu persetujuan pemilik sesuai protokol P1 yang berlaku.

---

## Ringkasan Status Saat Ini

- **Branch Git**: `video-gili` (dibuat dari `modul-redesign` commit `abb0a51`)
- **Langkah Selesai**:
  - `V0` (Persiapan proyek Remotion, struktur folder, font Inter resmi, dan uji render 3 detik)
  - `V1` (Inventaris fitur, klasifikasi status jujur `BERFUNGSI`/`SEBAGIAN`/`HANYA DESAIN`, bahan visual, kelayakan reuse, dan nilai jual utama pada `docs/video/V1-inventaris.md`)
- **Langkah Aktif**: `V2` selesai direvisi penuh sesuai 3 mandat pemilik (`TikTok 9:16`, `UI Asli Gili 100% Tanpa UI Baru`, `Bahasa Gen Z Jaksel`) pada `docs/video/V2-brief.md` dan `docs/video/V2-storyboard.html`, berhenti di Gerbang Keras `V2` menunggu jawaban 4 keputusan & persetujuan pemilik (`LANJUT V3` / `lanjut`) sebelum membangun `V3`.
- **Status Kode Aplikasi Gili**: Tidak diubah sama sekali (protokol P5)

---

## Peta Langkah

| Langkah | Nama | Status | Tanggal Selesai | Catatan |
|---|---|---|---|---|
| V0 | Persiapan | LULUS [TERVERIFIKASI] | 2026-11-15 | Uji render 3 detik `V0Test` dan font Inter terverifikasi dari frame PNG (`105755c`) |
| V1 | Inventaris Fitur dan Bahan Visual (Baca Saja) | LULUS | 2026-11-15 | Dokumen `docs/video/V1-inventaris.md` lengkap mencakup seluruh area Notch s.d. Taskbar Dock + 40 modul + 6 flyout + fitur tambahan (`53bf01e`) |
| V2 | Brief Kreatif dan Storyboard (Gerbang Keras) | MENUNGGU PERSETUJUAN | 2026-11-15 | Versi revisi TikTok `9:16` (`1080x1920 @ 60fps`), 12 adegan (`96 dtk` / `90 dtk` tanpa opsional S11), 100% komponen UI asli Gili, dan copy Gen Z Jaksel di `docs/video/V2-brief.md` & `docs/video/V2-storyboard.html`; menunggu kunci & persetujuan `LANJUT V3` / `lanjut` |
| V3 | Sistem Dasar Video | BELUM DIMULAI | - | Menunggu `V2` dikunci dan disetujui (`lanjut` / `LANJUT V3`) |
| V4 | Adegan Perintis (Gerbang Keras) | BELUM DIMULAI | - | Menunggu `V3` selesai dan disetujui |
| V5+ | Produksi Lanjutan, Audio, Cutdown 30s/15s, Render Final | BELUM DIMULAI | - | Sesuai alur setelah `V4` |

---

## Keputusan Pemilik Beserta Tanggal

- **2026-11-15 (V0)**: Inisiasi proyek video perkenalan Gili berbasis Remotion (`remotion@4.0.543`) dengan protokol P1 sampai P8, dimulai dari langkah `V0`.
- **2026-11-15 (Pembaruan Protokol P1)**: Pemilik memberi persetujuan `LANJUT V1` dan melonggarkan aturan kalimat persetujuan P1: jika pemilik menjawab `lanjut`, agen boleh langsung memproses langkah berikutnya `V(x+1)` tanpa menuntut ketikan persis `LANJUT Vx`. Gerbang keras (`V2` dan `V4`) tetap menunggu konfirmasi sebelum melampauinya.
- **2026-11-15 (Mulai V2)**: Pemilik menjawab `LANJUT` untuk menyusun brief & storyboard `V2`. Empat butir keputusan teknis/aset dibawa ke Bagian 9 `docs/video/V2-brief.md` dan daftar keputusan `docs/video/V2-storyboard.html`.
- **2026-11-15 (Mandat V2 - TikTok 9:16)**: Pemilik menetapkan format utama video untuk TikTok vertikal `9:16` (`1080 x 1920 px`, `60 fps`), dilengkapi rencana cutdown `30 detik` dan `15 detik`.
- **2026-11-15 (Mandat V2 - Aturan Ketat 100% UI Asli Gili)**: Pemilik mewajibkan tampilan UI di video 100% identik dengan UI asli aplikasi Gili (tidak boleh membuat UI baru, menyederhanakan, atau mendesain ulang komponen; layar lebar diadaptasi lewat virtual camera pan/zoom/scroll dan hanya mengganti teks sensitif/pribadi menjadi dummy netral).
- **2026-11-15 (Mandat V2 - Bahasa Gen Z Jaksel)**: Pemilik menetapkan seluruh teks kinetik di layar, caption TikTok, dan deskripsi/naskah memakai bahasa Gen Z Jaksel yang santai dan tidak kaku (label internal UI asli Gili tetap utuh sesuai aplikasi).
- *(Gerbang Keras V2 aktif: menunggu persetujuan brief + jawaban 4 butir keputusan dengan `LANJUT V3` atau `lanjut` sebelum membangun sistem/adegan di `V3`.)*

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
