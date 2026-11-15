# KREDIT DAN LISENSI ASET VIDEO GILI

Catatan seluruh aset pihak ketiga, musik, efek suara, font, dan materi visual yang digunakan pada proyek video perkenalan Gili (berdasarkan protokol P4).

---

## 1. Font dan Paket Pendukung Remotion

| Aset | Sumber / Paket | Versi | Lisensi | Penggunaan | Status |
|---|---|---|---|---|---|
| Inter (bobot 400, 500, 600, 700) | Google Fonts melalui `@remotion/google-fonts/Inter` | Sesuai Remotion `4.0.543` | SIL Open Font License 1.1 (OFL-1.1) | Tipografi utama video (`V0Test`, `V3SystemTest`, `V4Pioneer`) | Terpasang sejak V0 (`2026-11-15`) |
| Paket Audio Media Remotion | `@remotion/media` (`<Audio>`) | `4.0.543` | Remotion License (lihat lisensi paket Remotion pada `video/node_modules`) | Playback BGM looping, auto-ducking volume, dan sinkronisasi 30 cue SFX pada 9 chapter 60 detik di `V4Pioneer` | Terpasang di V4 (`2026-11-15`) |
| QR Code Generator (`qrcode`) | npm `qrcode` | `1.5.4` | MIT License | Generasi QR kode transfer LAN P2P pada `DropShelfTransferModal` (`S04ShelfScene`) | Terpasang di V4 (`2026-11-15`) |
| Ikon & Utilitas UI (`lucide-react`, `clsx`, `tailwind-merge`, `framer-motion`) | npm (`video/package.json`) | `1.73.0`, `2.1.1`, `3.7.0`, `13.5.1` | ISC / MIT | Merender ulang komponen UI asli Gili tanpa modifikasi kode aplikasi utama | Terpasang di V3-V4 (`2026-11-15`) |

---

## 2. Musik dan Efek Suara (Sintesis Prosedural CC0 Internal)

Berdasarkan persetujuan pemilik pada gerbang `V4` (`"1. mengizinkan penggunaan SFX sintetis + musik stok berlisensi CC0/MIT"`, `2026-11-15`), seluruh aset audio `V4` digenerasi secara deterministik melalui `video/scripts/generateAudio.mjs` dengan format PCM 16-bit stereo `48000 Hz` dan didedikasikan sebagai aset orisinal bebas royalti internal proyek (`CC0-1.0` untuk proyek Gili):

| Berkas (`video/public/audio/`) | Jenis | Durasi | Ukuran (`byte`) | Deskripsi & Penggunaan (Timeline 3600f / 60s) | Lisensi |
|---|---|---|---|---|---|
| `bgm-gili-100bpm.wav` | BGM Loop (100 BPM) | `19.20s` | `3,686,444` | Progresi kord Fmaj9-Em7add11-Dm9-Cmaj9/G dengan felt kick & shaker halus, fade-in 18f, fade-out 36f di akhir komposisi (`durationInFrames`), dan auto-ducking `0.66x` saat SFX aktif | Internal / CC0-1.0 |
| `sfx-bass-drop.wav` | SFX Transisi | `0.68s` | `130,604` | Impact & sub-drop pembersihan desktop pada frame `108` (`S01`) | Internal / CC0-1.0 |
| `sfx-spring-pop.wav` | SFX UI Notch | `0.26s` | `49,964` | Pop organik spring untuk kemunculan notch (`122`), Control Center (`304`), Mini Player (`942`), QR modal (`1255`), Quick To-Do (`1675`), Quick AI (`1815`), Dock resolve (`2290`), dan CTA Finale (`3416`) | Internal / CC0-1.0 |
| `sfx-hover-tick.wav` | SFX Hover | `0.09s` | `17,324` | Tick halus untuk hover notch (`262`) serta perpindahan flyout Search, Volume Mixer, dan System Tray (`2894`, `3034`, `3174`) | Internal / CC0-1.0 |
| `sfx-tile-click.wav` | SFX Klik UI | `0.08s` | `15,404` | Klik tactile untuk DND (`385`), Hotspot (`460`), tab Media (`750`), LAN selesai (`1425`), To-Do check (`1740`), auto-fit/Liquid Glass (`2110`, `2190`), tab Galeri Modul (`2495`, `2570`), flyout Start/QuickSettings/Kalender (`2824`, `2964`, `3104`), dan kartu Liquid Finale (`3288`) | Internal / CC0-1.0 |
| `sfx-sweep-whoosh.wav` | SFX Kamera | `0.58s` | `111,400` | Whoosh lembut saat kamera pan vertikal ke bawah menyorot Taskbar Dock pada frame `1922` (`S05 -> S06`) | Internal / CC0-1.0 |
| `sfx-dock-snap.wav` | SFX Dock | `0.22s` | `42,284` | Snap taktil untuk Drop Shelf (`1172`), Dock `Anchored` ke `Floating` (`2065`), dan pasang modul padat (`2650`) | Internal / CC0-1.0 |

---

## 3. Aset Visual

Tidak ada aset visual atau rekaman pihak ketiga eksternal yang dipakai pada `V4`. Seluruh tampilan produk merender ulang komponen UI asli Gili (`src/components/**`) dengan shim Tauri/Windows deterministik di `video/src/shims/` serta data fiktif netral (protokol P4).
