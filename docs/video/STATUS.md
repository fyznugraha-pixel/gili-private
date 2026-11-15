# STATUS PROYEK VIDEO GILI (REMOTION)

Dokumen serah terima status proyek video perkenalan Gili (protokol P7). Setiap awal sesi baru wajib membaca instruksi utama proyek video dan berkas ini terlebih dahulu. Persetujuan pemilik tidak boleh disimpulkan dari berkas ini; setiap langkah baru menunggu persetujuan eksplisit pemilik (protokol P1).

---

## Ringkasan Status Saat Ini

- **Branch Git**: `video-gili` (dibuat dari `modul-redesign` commit `abb0a51`)
- **Langkah Selesai**: `V0` (Persiapan proyek Remotion, struktur folder, font Inter resmi, dan uji render 3 detik)
- **Langkah Aktif**: Berhenti di akhir `V0`, menunggu persetujuan pemilik (`LANJUT V1`)
- **Status Kode Aplikasi Gili**: Tidak diubah sama sekali (protokol P5)

---

## Peta Langkah

| Langkah | Nama | Status | Tanggal Selesai | Catatan |
|---|---|---|---|---|
| V0 | Persiapan | LULUS [TERVERIFIKASI] | 2026-11-15 | Uji render 3 detik `V0Test` dan font Inter terverifikasi dari frame PNG |
| V1 | Inventaris Fitur dan Bahan Visual | BELUM DIMULAI | - | Menunggu `LANJUT V1` |
| V2 | Brief Kreatif dan Storyboard (Gerbang Keras) | BELUM DIMULAI | - | Menunggu `V1` selesai dan persetujuan |
| V3 | Sistem Dasar Video | BELUM DIMULAI | - | Menunggu `V2` disetujui (`LANJUT V3`) |
| V4 | Adegan Perintis (Gerbang Keras) | BELUM DIMULAI | - | Menunggu `V3` selesai dan persetujuan |
| V5+ | Produksi Lanjutan, Audio, Varian 9:16, Render Final | BELUM DIMULAI | - | Sesuai alur setelah `V4` |

---

## Keputusan Pemilik Beserta Tanggal

- **2026-11-15**: Inisiasi proyek video perkenalan Gili berbasis Remotion dengan protokol P1 sampai P8, dimulai dari langkah `V0`.
- *(Menunggu keputusan pemilik di akhir V0 terkait font offline vs CDN saat render, serta `LANJUT V1`.)*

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
