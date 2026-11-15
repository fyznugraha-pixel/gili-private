# KREDIT DAN LISENSI ASET VIDEO GILI

Catatan seluruh aset pihak ketiga, musik, efek suara, font, dan materi visual yang digunakan pada proyek video perkenalan Gili (berdasarkan protokol P4).

---

## 1. Font dan Paket Pendukung Remotion

| Berkas | Sumber / Paket | Versi | Lisensi | Penggunaan | Status |
|---|---|---|---|---|---|
| Inter (bobot 400, 500, 600, 700) | Google Fonts melalui `@remotion/google-fonts/Inter` | Sesuai Remotion `4.0.543` | SIL Open Font License 1.1 (OFL-1.1) | Tipografi utama video (`V0Test`, `V3SystemTest`, `V4Pioneer`, `V5Main9x16`, `V5Desktop16x9`) | Terpasang sejak V0 (`2026-11-15`) |
| Paket Audio Media Remotion | `@remotion/media` (`<Audio>`) | `4.0.543` | Remotion License (lihat lisensi paket Remotion pada `video/node_modules`) | Playback BGM looping (`5x` loop `19.20s`), auto-ducking volume, dan sinkronisasi `30` cue SFX di `V4Pioneer` (`3600f` / `60s`) serta `55` cue SFX di `V5Main9x16` & `V5Desktop16x9` (`13` scene, `5760f` / `96.00s`) | Terpasang di V4, diperluas ke V5 (`2026-11-15`) |
| QR Code Generator (`qrcode`) | npm `qrcode` | `1.5.4` | MIT License | Generasi QR kode transfer LAN P2P pada `DropShelfTransferModal` (`S04ShelfScene`) | Terpasang di V4 (`2026-11-15`) |
| Ikon & Utilitas UI (`lucide-react`, `clsx`, `tailwind-merge`, `framer-motion`) | npm (`video/package.json`) | `1.73.0`, `2.1.1`, `3.7.0`, `13.5.1` | ISC / MIT | Merender ulang komponen UI asli Gili (`QuickTodo`, `QuickNote`, `MiniNotePanel`, `AiChatPanel`, `PomodoroPanel`, `ClipboardPanel`, `PrayerReminderPanel`, `SettingsWindowApp`, `NavbarDock`, `AddModuleDialog`, dan 6 Flyout) tanpa modifikasi kode aplikasi utama | Terpasang di V3-V5 (`2026-11-15`) |

---

## 2. Musik dan Efek Suara (Sintesis Prosedural CC0 Internal)

Berdasarkan persetujuan pemilik pada gerbang `V4` (`"1. mengizinkan penggunaan SFX sintetis + musik stok berlisensi CC0/MIT"`, `2026-11-15`), seluruh aset audio `V4` dan `V5` digenerasi secara deterministik melalui `video/scripts/generateAudio.mjs` dengan format PCM 16-bit stereo `48000 Hz` dan didedikasikan sebagai aset orisinal bebas royalti internal proyek (`CC0-1.0` untuk proyek Gili):

| Berkas (`video/public/audio/`) | Jenis | Durasi | Ukuran (`byte`) | Deskripsi & Penggunaan (`V4` 3600f / 60s & `V5` 5760f / 96s) | Lisensi |
|---|---|---|---|---|---|
| `bgm-gili-100bpm.wav` | BGM Loop (100 BPM) | `19.20s` | `3,686,444` | Progresi kord Fmaj9-Em7add11-Dm9-Cmaj9/G dengan felt kick & shaker halus, fade-in 18f, fade-out 36f di akhir komposisi (`durationInFrames`), dan auto-ducking `0.66x` saat SFX aktif (di-loop `5x` penuh pada `V5` 96s) | Internal / CC0-1.0 |
| `sfx-bass-drop.wav` | SFX Transisi | `0.68s` | `130,604` | Impact & sub-drop pembersihan desktop (`f108` di `S01HookScene`, baik V4 maupun V5) | Internal / CC0-1.0 |
| `sfx-spring-pop.wav` | SFX UI Notch | `0.26s` | `49,964` | Pop organik spring untuk kemunculan notch, Control Center, Mini Player, QR modal, Quick To-Do, Quick Note, Quick AI, AiChatPanel, alat produktivitas, Dock resolve, dan CTA Finale | Internal / CC0-1.0 |
| `sfx-hover-tick.wav` | SFX Hover | `0.09s` | `17,324` | Tick halus untuk hover notch serta perpindahan tab/kartu dan flyout sistem (`Search`, `Volume Mixer`, `System Tray`) | Internal / CC0-1.0 |
| `sfx-tile-click.wav` | SFX Klik UI | `0.08s` | `15,404` | Klik tactile untuk toggle kontrol, simpan catatan/tugas, kirim prompt AI, aksi `SettingsWindowApp` live, tombol galeri modul, dan sistem flyout | Internal / CC0-1.0 |
| `sfx-sweep-whoosh.wav` | SFX Kamera | `0.58s` | `111,400` | Whoosh lembut saat transisi besar antar area (sweep ke Dock & ke Finale) | Internal / CC0-1.0 |
| `sfx-dock-snap.wav` | SFX Dock | `0.22s` | `42,284` | Snap taktil untuk Drop Shelf, Dock `Anchored` ke `Floating`, perubahan posisi Notch ke Island di Settings, dan pasang modul padat | Internal / CC0-1.0 |

---

## 3. Aset Visual

Tidak ada aset visual atau rekaman pihak ketiga eksternal yang dipakai pada `V4` maupun `V5`. Seluruh tampilan produk merender ulang komponen UI asli Gili (`src/components/**`) dengan shim Tauri/Windows deterministik di `video/src/shims/` (termasuk ikon & logo internal aplikasi dari `public/icons/macos/`, `public/logo/`, dan `public/gili-icons/` yang disalin ke `video/public/` serta dipetakan via `staticAssetShim.ts`) beserta data fiktif netral (protokol P4).
