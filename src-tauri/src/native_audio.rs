use std::collections::HashMap;
use std::f32::consts::PI;
use std::ffi::c_void;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};
use std::sync::{mpsc, Mutex, OnceLock};
use std::time::{Duration, Instant, SystemTime, UNIX_EPOCH};
use windows::Win32::System::Com::{CoInitializeEx, CoUninitialize, COINIT_MULTITHREADED};

const SAMPLE_RATE: u32 = 44_100;
const WAVE_FORMAT_PCM: u16 = 1;
const WAVE_MAPPER: u32 = 0xFFFF_FFFF;
const WHDR_DONE: u32 = 0x0000_0001;
const MAX_MIXER_VOICES: usize = 8;

static LAST_VOLUME_TICK_MS: AtomicU64 = AtomicU64::new(0);
static LAST_NOTIF_SOUND_MS: AtomicU64 = AtomicU64::new(0);

// Bundled notification presets & Adzan audio (embedded so dev + release builds never miss files)
static MP3_WINDOWS_LONGHORN: &[u8] = include_bytes!("../../public/notif-sound/windows-longhorn.mp3");
static MP3_WINDOWS_98: &[u8] = include_bytes!("../../public/notif-sound/windows-98.mp3");
static MP3_F1: &[u8] = include_bytes!("../../public/notif-sound/notif-sound-f1.mp3");
static MP3_SNAP: &[u8] = include_bytes!("../../public/notif-sound/notif-snap.mp3");
static MP3_SNAP2: &[u8] = include_bytes!("../../public/notif-sound/notif-snap2.mp3");
static MP3_MESSENGER: &[u8] = include_bytes!("../../public/notif-sound/messnger-notif.mp3");
static MP3_ADZAN: &[u8] = include_bytes!("../../public/azan2.mp3");

#[repr(C)]
struct WaveFormatEx {
    w_format_tag: u16,
    n_channels: u16,
    n_samples_per_sec: u32,
    n_avg_bytes_per_sec: u32,
    n_block_align: u16,
    w_bits_per_sample: u16,
    cb_size: u16,
}

#[repr(C)]
struct WaveHdr {
    lp_data: *mut u8,
    dw_buffer_length: u32,
    dw_bytes_recorded: u32,
    dw_user: usize,
    dw_flags: u32,
    dw_loops: u32,
    lp_next: *mut WaveHdr,
    reserved: usize,
}

#[link(name = "winmm")]
extern "system" {
    fn mciSendStringW(
        lpsz_command: *const u16,
        lpsz_return_string: *mut u16,
        cch_return: u32,
        hwnd_callback: *mut c_void,
    ) -> u32;
    fn waveOutOpen(
        phwo: *mut isize,
        u_device_id: u32,
        pwfx: *const WaveFormatEx,
        dw_callback: usize,
        dw_instance: usize,
        fdw_open: u32,
    ) -> u32;
    fn waveOutPrepareHeader(hwo: isize, pwh: *mut WaveHdr, cbwh: u32) -> u32;
    fn waveOutWrite(hwo: isize, pwh: *mut WaveHdr, cbwh: u32) -> u32;
    fn waveOutUnprepareHeader(hwo: isize, pwh: *mut WaveHdr, cbwh: u32) -> u32;
    fn waveOutReset(hwo: isize) -> u32;
    fn waveOutClose(hwo: isize) -> u32;
}

fn now_epoch_ms() -> u64 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_millis() as u64)
        .unwrap_or(0)
}

fn encode_wide(s: &str) -> Vec<u16> {
    s.encode_utf16().chain(std::iter::once(0)).collect()
}

fn send_mci(cmd: &str) -> u32 {
    let wide = encode_wide(cmd);
    unsafe { mciSendStringW(wide.as_ptr(), std::ptr::null_mut(), 0, std::ptr::null_mut()) }
}

// --- Dedicated single-threaded MCI worker (MCI aliases are thread-affine) ---

enum MciCmd {
    Play {
        alias: &'static str,
        path: PathBuf,
        volume_0_1000: u32,
    },
    Stop {
        alias: &'static str,
    },
}

static MCI_TX: OnceLock<mpsc::Sender<MciCmd>> = OnceLock::new();

fn mci_sender() -> &'static mpsc::Sender<MciCmd> {
    MCI_TX.get_or_init(|| {
        let (tx, rx) = mpsc::channel::<MciCmd>();
        let _ = std::thread::Builder::new()
            .name("gili-mci-audio".to_string())
            .spawn(move || {
                while let Ok(cmd) = rx.recv() {
                    match cmd {
                        MciCmd::Play {
                            alias,
                            path,
                            volume_0_1000,
                        } => {
                            let _ = send_mci(&format!("stop {}", alias));
                            let _ = send_mci(&format!("close {}", alias));
                            let path_str = path.to_string_lossy().replace('"', "");
                            let open_cmd = format!(
                                "open \"{}\" type mpegvideo alias {}",
                                path_str, alias
                            );
                            if send_mci(&open_cmd) == 0 {
                                let vol = volume_0_1000.min(1000);
                                let _ = send_mci(&format!(
                                    "setaudio {} volume to {}",
                                    alias, vol
                                ));
                                let _ = send_mci(&format!("play {} from 0", alias));
                            }
                        }
                        MciCmd::Stop { alias } => {
                            let _ = send_mci(&format!("stop {}", alias));
                            let _ = send_mci(&format!("close {}", alias));
                        }
                    }
                }
            });
        tx
    })
}

fn sound_cache_dir(subdir: &str) -> PathBuf {
    // Persist user-uploaded custom sounds in %APPDATA%\com.faiz.notch\ so NSIS updates/reinstalls
    // of %LOCALAPPDATA%\Gili never erase them.
    let base = if subdir == "custom_sounds" {
        std::env::var("APPDATA")
            .ok()
            .filter(|s| !s.trim().is_empty())
            .map(|s| PathBuf::from(s).join("com.faiz.notch"))
            .unwrap_or_else(|| {
                std::env::var("LOCALAPPDATA")
                    .map(|s| PathBuf::from(s).join("gili"))
                    .unwrap_or_else(|_| std::env::temp_dir().join("gili"))
            })
    } else {
        std::env::var("LOCALAPPDATA")
            .map(|s| PathBuf::from(s).join("gili"))
            .unwrap_or_else(|_| std::env::temp_dir().join("gili"))
    };
    let dir = base.join(subdir);
    let _ = std::fs::create_dir_all(&dir);
    if subdir == "custom_sounds" {
        // One-time copy migration from legacy %LOCALAPPDATA%\gili\custom_sounds
        if let Ok(local_app) = std::env::var("LOCALAPPDATA") {
            let legacy = PathBuf::from(local_app).join("gili").join("custom_sounds");
            if legacy != dir && legacy.is_dir() {
                if let Ok(entries) = std::fs::read_dir(&legacy) {
                    for entry in entries.flatten() {
                        let src = entry.path();
                        if src.is_file() {
                            if let Some(fname) = src.file_name() {
                                let dst = dir.join(fname);
                                if !dst.exists() {
                                    let _ = std::fs::copy(&src, &dst);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    dir
}

fn ensure_bundled_mp3(file_name: &str, bytes: &[u8]) -> Option<PathBuf> {
    let path = sound_cache_dir("native_sounds").join(file_name);
    if let Ok(meta) = std::fs::metadata(&path) {
        if meta.len() == bytes.len() as u64 {
            return Some(path);
        }
    }
    let tmp = path.with_extension("tmp");
    if std::fs::write(&tmp, bytes).is_ok() {
        let _ = std::fs::rename(&tmp, &path);
        if path.is_file() {
            return Some(path);
        }
    }
    if std::fs::write(&path, bytes).is_ok() {
        return Some(path);
    }
    None
}

fn find_custom_sound_path(sound_id: &str) -> Option<PathBuf> {
    let clean: String = sound_id
        .chars()
        .filter(|c| c.is_ascii_alphanumeric() || *c == '_' || *c == '-')
        .collect();
    if clean.is_empty() {
        return None;
    }
    let dir = sound_cache_dir("custom_sounds");
    let entries = std::fs::read_dir(&dir).ok()?;
    for entry in entries.flatten() {
        let p = entry.path();
        if p.is_file() {
            if let Some(stem) = p.file_stem().and_then(|s| s.to_str()) {
                if stem.eq_ignore_ascii_case(&clean) {
                    return Some(p);
                }
            }
        }
    }
    None
}

fn resolve_preset_mp3(sound_id: &str) -> Option<PathBuf> {
    match sound_id {
        "windows-longhorn" => ensure_bundled_mp3("windows-longhorn.mp3", MP3_WINDOWS_LONGHORN),
        "windows-98" => ensure_bundled_mp3("windows-98.mp3", MP3_WINDOWS_98),
        "notif-sound-f1" => ensure_bundled_mp3("notif-sound-f1.mp3", MP3_F1),
        "notif-snap" => ensure_bundled_mp3("notif-snap.mp3", MP3_SNAP),
        "notif-snap2" => ensure_bundled_mp3("notif-snap2.mp3", MP3_SNAP2),
        "messnger-notif" => ensure_bundled_mp3("messnger-notif.mp3", MP3_MESSENGER),
        _ if sound_id.starts_with("custom_") => find_custom_sound_path(sound_id),
        _ => None,
    }
}

#[tauri::command]
pub fn save_native_custom_sound(id: String, file_name: String, bytes: Vec<u8>) -> Result<bool, String> {
    if bytes.is_empty() || bytes.len() > 10 * 1024 * 1024 {
        return Err("Invalid custom sound payload size".to_string());
    }
    let clean_id: String = id
        .chars()
        .filter(|c| c.is_ascii_alphanumeric() || *c == '_' || *c == '-')
        .collect();
    if clean_id.is_empty() {
        return Err("Invalid custom sound id".to_string());
    }
    let ext = Path::new(&file_name)
        .extension()
        .and_then(|e| e.to_str())
        .map(|s| s.to_ascii_lowercase())
        .filter(|e| matches!(e.as_str(), "mp3" | "wav" | "ogg" | "m4a" | "aac" | "wma"))
        .unwrap_or_else(|| "mp3".to_string());
    let path = sound_cache_dir("custom_sounds").join(format!("{}.{}", clean_id, ext));
    std::fs::write(&path, &bytes).map_err(|e| e.to_string())?;
    Ok(true)
}

#[tauri::command]
pub fn delete_native_custom_sound(id: String) -> Result<bool, String> {
    if let Some(path) = find_custom_sound_path(&id) {
        let _ = std::fs::remove_file(path);
    }
    Ok(true)
}

// --- Persistent single-threaded Win32 waveOut PCM mixer ---
// Keeps one warm HWAVEOUT stream and heap-pinned WaveHdr/buffers so rapid volume
// ticks have ~10ms latency and wdmaud.drv never hits a stack use-after-free.

struct ActivePcmVoice {
    samples: Vec<i16>,
    cursor: usize,
}

struct PcmSlot {
    buf: Box<[u8]>,
    hdr: Box<WaveHdr>,
    prepared: bool,
}

impl PcmSlot {
    fn new(byte_len: usize) -> Self {
        Self {
            buf: vec![0u8; byte_len].into_boxed_slice(),
            hdr: Box::new(WaveHdr {
                lp_data: std::ptr::null_mut(),
                dw_buffer_length: byte_len as u32,
                dw_bytes_recorded: 0,
                dw_user: 0,
                dw_flags: WHDR_DONE,
                dw_loops: 0,
                lp_next: std::ptr::null_mut(),
                reserved: 0,
            }),
            prepared: false,
        }
    }
}

unsafe fn safe_close_waveout_slots(hwo: isize, slots: &mut [PcmSlot]) {
    if hwo == 0 {
        return;
    }
    let _ = waveOutReset(hwo);
    let deadline = Instant::now() + Duration::from_millis(1200);
    loop {
        let all_done = slots.iter().all(|s| {
            !s.prepared || (std::ptr::read_volatile(&s.hdr.dw_flags) & WHDR_DONE) != 0
        });
        if all_done || Instant::now() >= deadline {
            break;
        }
        std::thread::sleep(Duration::from_millis(5));
    }

    for slot in slots.iter_mut() {
        if !slot.prepared {
            continue;
        }
        let mut unprepared = false;
        for _ in 0..20 {
            if waveOutUnprepareHeader(
                hwo,
                slot.hdr.as_mut() as *mut WaveHdr,
                std::mem::size_of::<WaveHdr>() as u32,
            ) == 0
            {
                unprepared = true;
                break;
            }
            let _ = waveOutReset(hwo);
            std::thread::sleep(Duration::from_millis(5));
        }
        slot.prepared = false;
        if !unprepared {
            // Leak the stubborn slot rather than freeing memory still referenced by wdmaud.drv
            let replacement = PcmSlot::new(slot.buf.len());
            let leaked = std::mem::replace(slot, replacement);
            std::mem::forget(leaked);
        }
    }

    let _ = waveOutClose(hwo);
}

static PCM_MIXER_TX: OnceLock<mpsc::Sender<Vec<i16>>> = OnceLock::new();

fn pcm_mixer_sender() -> &'static mpsc::Sender<Vec<i16>> {
    PCM_MIXER_TX.get_or_init(|| {
        let (tx, rx) = mpsc::channel::<Vec<i16>>();
        let _ = std::thread::Builder::new()
            .name("gili-pcm-mixer".to_string())
            .spawn(move || run_pcm_mixer_loop(rx));
        tx
    })
}

fn run_pcm_mixer_loop(rx: mpsc::Receiver<Vec<i16>>) {
    unsafe {
        let _ = CoInitializeEx(None, COINIT_MULTITHREADED);
    }

    const CHUNK_SAMPLES: usize = 441; // 10ms @ 44.1 kHz
    const CHUNK_BYTES: usize = CHUNK_SAMPLES * 2;
    const IDLE_CLOSE_MS: u64 = 4000;

    let fmt = WaveFormatEx {
        w_format_tag: WAVE_FORMAT_PCM,
        n_channels: 1,
        n_samples_per_sec: SAMPLE_RATE,
        n_avg_bytes_per_sec: SAMPLE_RATE * 2,
        n_block_align: 2,
        w_bits_per_sample: 16,
        cb_size: 0,
    };

    let mut hwo: isize = 0;
    let mut slots = [
        PcmSlot::new(CHUNK_BYTES),
        PcmSlot::new(CHUNK_BYTES),
        PcmSlot::new(CHUNK_BYTES),
    ];
    let mut voices: Vec<ActivePcmVoice> = Vec::with_capacity(MAX_MIXER_VOICES);
    let mut next_slot: usize = 0;
    let mut silent_tail_chunks: u32 = 0;
    let mut last_active_at = Instant::now();

    loop {
        if voices.is_empty() && silent_tail_chunks == 0 {
            if hwo == 0 {
                match rx.recv() {
                    Ok(samples) => {
                        if !samples.is_empty() {
                            voices.push(ActivePcmVoice { samples, cursor: 0 });
                            last_active_at = Instant::now();
                        }
                    }
                    Err(_) => break,
                }
            } else {
                let elapsed = last_active_at.elapsed().as_millis() as u64;
                if elapsed >= IDLE_CLOSE_MS {
                    unsafe { safe_close_waveout_slots(hwo, &mut slots) };
                    hwo = 0;
                    next_slot = 0;
                    continue;
                }
                let wait = Duration::from_millis((IDLE_CLOSE_MS - elapsed).min(200));
                match rx.recv_timeout(wait) {
                    Ok(samples) => {
                        if !samples.is_empty() {
                            voices.push(ActivePcmVoice { samples, cursor: 0 });
                            last_active_at = Instant::now();
                        }
                    }
                    Err(mpsc::RecvTimeoutError::Timeout) => continue,
                    Err(mpsc::RecvTimeoutError::Disconnected) => break,
                }
            }
        } else {
            while let Ok(samples) = rx.try_recv() {
                if !samples.is_empty() {
                    if voices.len() >= MAX_MIXER_VOICES {
                        voices.remove(0);
                    }
                    voices.push(ActivePcmVoice { samples, cursor: 0 });
                    last_active_at = Instant::now();
                }
            }
        }

        if voices.is_empty() && silent_tail_chunks == 0 {
            continue;
        }

        if hwo == 0 {
            let open_res = unsafe { waveOutOpen(&mut hwo, WAVE_MAPPER, &fmt, 0, 0, 0) };
            if open_res != 0 || hwo == 0 {
                hwo = 0;
                voices.clear();
                silent_tail_chunks = 0;
                continue;
            }
            next_slot = 0;
        }

        // Wait until the next slot is free (keeping the driver queue short for ~10ms response)
        let wait_deadline = Instant::now() + Duration::from_millis(400);
        let mut slot_ready = false;
        loop {
            let s = &slots[next_slot];
            if !s.prepared || (unsafe { std::ptr::read_volatile(&s.hdr.dw_flags) } & WHDR_DONE) != 0 {
                slot_ready = true;
                break;
            }
            if Instant::now() >= wait_deadline {
                break;
            }
            std::thread::sleep(Duration::from_millis(2));
        }
        if !slot_ready {
            // Audio endpoint stalled or switched — reset & reopen cleanly
            unsafe { safe_close_waveout_slots(hwo, &mut slots) };
            hwo = 0;
            next_slot = 0;
            continue;
        }

        // Absorb any newly arrived voices right before mixing this 10ms chunk
        while let Ok(samples) = rx.try_recv() {
            if !samples.is_empty() {
                if voices.len() >= MAX_MIXER_VOICES {
                    voices.remove(0);
                }
                voices.push(ActivePcmVoice { samples, cursor: 0 });
                last_active_at = Instant::now();
            }
        }

        let slot = &mut slots[next_slot];
        if slot.prepared {
            let unprep = unsafe {
                waveOutUnprepareHeader(
                    hwo,
                    slot.hdr.as_mut() as *mut WaveHdr,
                    std::mem::size_of::<WaveHdr>() as u32,
                )
            };
            if unprep != 0 {
                unsafe { safe_close_waveout_slots(hwo, &mut slots) };
                hwo = 0;
                next_slot = 0;
                continue;
            }
            slot.prepared = false;
        }

        if voices.is_empty() {
            slot.buf.fill(0);
            silent_tail_chunks = silent_tail_chunks.saturating_sub(1);
        } else {
            for i in 0..CHUNK_SAMPLES {
                let mut acc: i32 = 0;
                for v in voices.iter_mut() {
                    if v.cursor < v.samples.len() {
                        acc += v.samples[v.cursor] as i32;
                        v.cursor += 1;
                    }
                }
                let sample = acc.clamp(-32767, 32767) as i16;
                let le = sample.to_le_bytes();
                slot.buf[i * 2] = le[0];
                slot.buf[i * 2 + 1] = le[1];
            }
            voices.retain(|v| v.cursor < v.samples.len());
            last_active_at = Instant::now();
            if voices.is_empty() {
                // Flush 2 short zero chunks so the driver drains cleanly without pop
                silent_tail_chunks = 2;
            }
        }

        slot.hdr.lp_data = slot.buf.as_mut_ptr();
        slot.hdr.dw_buffer_length = CHUNK_BYTES as u32;
        slot.hdr.dw_bytes_recorded = 0;
        slot.hdr.dw_user = 0;
        slot.hdr.dw_flags = 0;
        slot.hdr.dw_loops = 0;
        slot.hdr.lp_next = std::ptr::null_mut();
        slot.hdr.reserved = 0;

        let ok = unsafe {
            if waveOutPrepareHeader(
                hwo,
                slot.hdr.as_mut() as *mut WaveHdr,
                std::mem::size_of::<WaveHdr>() as u32,
            ) == 0
            {
                slot.prepared = true;
                let wrote = waveOutWrite(
                    hwo,
                    slot.hdr.as_mut() as *mut WaveHdr,
                    std::mem::size_of::<WaveHdr>() as u32,
                ) == 0;
                if !wrote {
                    slot.hdr.dw_flags |= WHDR_DONE;
                }
                wrote
            } else {
                false
            }
        };

        if !ok {
            unsafe { safe_close_waveout_slots(hwo, &mut slots) };
            hwo = 0;
            next_slot = 0;
            continue;
        }

        next_slot = (next_slot + 1) % slots.len();
    }

    unsafe {
        safe_close_waveout_slots(hwo, &mut slots);
        CoUninitialize();
    }
}

fn play_pcm_async(samples: Vec<i16>) {
    if samples.is_empty() {
        return;
    }
    let _ = pcm_mixer_sender().send(samples);
}

struct GlassBellNote {
    freq: f32,
    delay: f32,
    duration: f32,
    gain: f32,
    cutoff: f32,
}

fn triangle_wave(phase_0_1: f32) -> f32 {
    let p = phase_0_1 - phase_0_1.floor();
    if p < 0.25 {
        4.0 * p
    } else if p < 0.75 {
        2.0 - 4.0 * p
    } else {
        4.0 * p - 4.0
    }
}

fn synth_ios_glass_sequence(notes: &[GlassBellNote]) -> Vec<i16> {
    let sr = SAMPLE_RATE as f32;
    let total_sec = notes
        .iter()
        .map(|n| n.delay + n.duration + 0.03)
        .fold(0.0f32, f32::max);
    let total_samples = ((total_sec * sr).ceil() as usize).max(1);
    let mut mix = vec![0.0f32; total_samples];

    for n in notes {
        let start_i = (n.delay * sr).round() as usize;
        let len_i = (n.duration * sr).round() as usize;
        let mut lp_state = 0.0f32;

        for k in 0..len_i {
            let idx = start_i + k;
            if idx >= total_samples {
                break;
            }
            let t = k as f32 / sr;
            let prog = (t / n.duration).clamp(0.0, 1.0);

            // Fast 5ms linear attack + exponential bell decay
            let env = if t < 0.005 {
                t / 0.005
            } else {
                (0.0004f32).powf((t - 0.005) / (n.duration - 0.005).max(0.005))
            };

            let fund = (2.0 * PI * n.freq * t).sin();
            let harm_env = (0.004f32).powf((t / (n.duration * 0.6).max(0.01)).min(1.0));
            let harm = triangle_wave(n.freq * 2.0 * t) * 0.28 * harm_env;

            let shim_dur = (n.duration * 0.35).min(0.065).max(0.008);
            let shim = if t < shim_dur {
                let s_env = (0.006f32).powf(t / shim_dur);
                (2.0 * PI * n.freq * 3.0 * t).sin() * 0.12 * s_env
            } else {
                0.0
            };

            let raw = (fund + harm + shim) * n.gain * env;

            // Gentle 1-pole lowpass sweep matching soundService.ts BiquadFilter
            let fc = (n.cutoff * (1.0 - prog * 0.55)).max(900.0);
            let alpha = (2.0 * PI * fc / sr).clamp(0.01, 0.95);
            lp_state += alpha * (raw - lp_state);
            mix[idx] += lp_state;
        }
    }

    // Scale softly with headroom (matches WebAudio gain staging)
    mix.into_iter()
        .map(|v| (v * 2.4).clamp(-0.96, 0.96))
        .map(|v| (v * 32767.0) as i16)
        .collect()
}

fn synth_volume_tick(level_0_100: u32) -> Vec<i16> {
    let sr = SAMPLE_RATE as f32;
    let norm = (level_0_100.min(100) as f32) / 100.0;
    let pop_start = 640.0 + norm * 220.0;
    let pop_end = 1180.0 + norm * 420.0;
    let total_samples = (0.044 * sr).ceil() as usize;
    let mut out = Vec::with_capacity(total_samples);
    let mut pop_phase = 0.0f32;
    let mut snap_phase = 0.0f32;

    for i in 0..total_samples {
        let t = i as f32 / sr;
        let pop_prog = (t / 0.034).clamp(0.0, 1.0);
        let pop_f = pop_start * (pop_end / pop_start).powf(pop_prog);
        pop_phase += pop_f / sr;
        let pop_env = if t < 0.004 {
            t / 0.004
        } else if t < 0.038 {
            (0.0005f32).powf((t - 0.004) / 0.034)
        } else {
            0.0
        };
        let pop = (2.0 * PI * pop_phase).sin() * 0.24 * pop_env;

        let snap = if t < 0.014 {
            let sp = t / 0.014;
            let sf = (pop_end * 1.5) * ((pop_start * 1.2) / (pop_end * 1.5)).powf(sp);
            snap_phase += sf / sr;
            let s_env = (0.001f32).powf(sp);
            triangle_wave(snap_phase) * 0.10 * s_env
        } else {
            0.0
        };

        let sample = ((pop + snap) * 2.2).clamp(-0.96, 0.96);
        out.push((sample * 32767.0) as i16);
    }
    out
}

fn synth_water_drink() -> Vec<i16> {
    let sr = SAMPLE_RATE as f32;
    let total_samples = (0.20 * sr).ceil() as usize;
    let mut out = Vec::with_capacity(total_samples);
    let mut phase = 0.0f32;
    let mut lp = 0.0f32;
    let alpha = (2.0 * PI * 3200.0 / sr).clamp(0.01, 0.95);

    for i in 0..total_samples {
        let t = i as f32 / sr;
        let freq = if t < 0.06 {
            440.0 * (1180.0f32 / 440.0).powf(t / 0.06)
        } else if t < 0.12 {
            1180.0 * (1320.0f32 / 1180.0).powf((t - 0.06) / 0.06)
        } else {
            1320.0
        };
        phase += freq / sr;
        let env = if t < 0.02 {
            t / 0.02
        } else if t < 0.18 {
            (0.005f32).powf((t - 0.02) / 0.16)
        } else {
            0.0
        };
        let raw = (2.0 * PI * phase).sin() * 0.22 * env;
        lp += alpha * (raw - lp);
        out.push(((lp * 2.4).clamp(-0.96, 0.96) * 32767.0) as i16);
    }
    out
}

fn play_default_glass_chime() {
    play_pcm_async(synth_ios_glass_sequence(&[
        GlassBellNote { freq: 659.25, delay: 0.00, duration: 0.13, gain: 0.14, cutoff: 3600.0 },
        GlassBellNote { freq: 880.00, delay: 0.055, duration: 0.15, gain: 0.15, cutoff: 4200.0 },
        GlassBellNote { freq: 1318.51, delay: 0.11, duration: 0.28, gain: 0.16, cutoff: 4800.0 },
    ]));
}

pub fn play_volume_tick(level_0_100: u32) {
    if !crate::native_settings_sync::is_sound_fx_enabled() {
        return;
    }
    let now = now_epoch_ms();
    let prev = LAST_VOLUME_TICK_MS.load(Ordering::Relaxed);
    if now.saturating_sub(prev) < 12 {
        return;
    }
    LAST_VOLUME_TICK_MS.store(now, Ordering::Relaxed);
    play_pcm_async(synth_volume_tick(level_0_100));
}

pub fn stop_adzan() {
    let _ = mci_sender().send(MciCmd::Stop { alias: "gili_adzan" });
}

pub fn play_cue(cue: &str, volume_opt: Option<f64>) {
    let is_preview = cue == "audio_test" || cue == "adzan_preview" || cue == "test_notification";
    if !is_preview && !crate::native_settings_sync::is_sound_fx_enabled() {
        return;
    }
    let bypass_dnd = matches!(
        cue,
        "adzan" | "adzan_preview" | "pomodoro" | "audio_test" | "test_notification" | "charge" | "uncharge" | "water_drink" | "streak_fanfare" | "task_complete"
    );
    if !bypass_dnd && crate::windows_dnd::get_windows_dnd() {
        return;
    }

    match cue {
        "notification" | "test_notification" => {
            if cue == "notification" {
                let now = now_epoch_ms();
                let prev = LAST_NOTIF_SOUND_MS.load(Ordering::Relaxed);
                if now.saturating_sub(prev) < 350 {
                    return;
                }
                LAST_NOTIF_SOUND_MS.store(now, Ordering::Relaxed);
            }
            let sound_id = crate::native_settings_sync::get_setting_str("opt_notif_sound", "glass");
            if sound_id.eq_ignore_ascii_case("none") || sound_id.eq_ignore_ascii_case("off") {
                return;
            }
            if sound_id.eq_ignore_ascii_case("glass") {
                play_default_glass_chime();
            } else if let Some(mp3_path) = resolve_preset_mp3(&sound_id) {
                let _ = mci_sender().send(MciCmd::Play {
                    alias: "gili_notif",
                    path: mp3_path,
                    volume_0_1000: 780,
                });
            } else {
                play_default_glass_chime();
            }
        }
        "adzan" | "adzan_preview" => {
            let vol_pct = volume_opt.unwrap_or(75.0).clamp(10.0, 100.0);
            let vol_mci = (vol_pct * 10.0).round() as u32;
            if let Some(adzan_path) = ensure_bundled_mp3("azan2.mp3", MP3_ADZAN) {
                let _ = mci_sender().send(MciCmd::Play {
                    alias: "gili_adzan",
                    path: adzan_path,
                    volume_0_1000: vol_mci,
                });
            } else {
                play_pcm_async(synth_ios_glass_sequence(&[
                    GlassBellNote { freq: 783.99, delay: 0.0, duration: 0.24, gain: 0.16, cutoff: 4000.0 },
                    GlassBellNote { freq: 1174.66, delay: 0.10, duration: 0.42, gain: 0.18, cutoff: 4800.0 },
                ]));
            }
        }
        "volume_tick" => {
            let lv = volume_opt.unwrap_or(60.0).round().clamp(0.0, 100.0) as u32;
            play_volume_tick(lv);
        }
        "charge" => {
            play_pcm_async(synth_ios_glass_sequence(&[
                GlassBellNote { freq: 783.99, delay: 0.00, duration: 0.24, gain: 0.14, cutoff: 3800.0 },
                GlassBellNote { freq: 987.77, delay: 0.06, duration: 0.26, gain: 0.15, cutoff: 4200.0 },
                GlassBellNote { freq: 1174.66, delay: 0.12, duration: 0.30, gain: 0.16, cutoff: 4600.0 },
                GlassBellNote { freq: 1567.98, delay: 0.18, duration: 0.48, gain: 0.18, cutoff: 5200.0 },
            ]));
        }
        "uncharge" | "disconnect" => {
            play_pcm_async(synth_ios_glass_sequence(&[
                GlassBellNote { freq: 987.77, delay: 0.00, duration: 0.18, gain: 0.12, cutoff: 3200.0 },
                GlassBellNote { freq: 659.25, delay: 0.065, duration: 0.26, gain: 0.11, cutoff: 2600.0 },
            ]));
        }
        "connect" => {
            play_pcm_async(synth_ios_glass_sequence(&[
                GlassBellNote { freq: 659.25, delay: 0.00, duration: 0.22, gain: 0.16, cutoff: 3800.0 },
                GlassBellNote { freq: 987.77, delay: 0.085, duration: 0.38, gain: 0.18, cutoff: 4600.0 },
            ]));
        }
        "pomodoro" => {
            play_pcm_async(synth_ios_glass_sequence(&[
                GlassBellNote { freq: 698.46, delay: 0.00, duration: 0.26, gain: 0.15, cutoff: 3800.0 },
                GlassBellNote { freq: 880.00, delay: 0.08, duration: 0.28, gain: 0.16, cutoff: 4200.0 },
                GlassBellNote { freq: 1046.50, delay: 0.16, duration: 0.32, gain: 0.17, cutoff: 4600.0 },
                GlassBellNote { freq: 1396.91, delay: 0.24, duration: 0.50, gain: 0.18, cutoff: 5200.0 },
            ]));
        }
        "task_complete" => {
            play_pcm_async(synth_ios_glass_sequence(&[
                GlassBellNote { freq: 880.00, delay: 0.00, duration: 0.11, gain: 0.14, cutoff: 4200.0 },
                GlassBellNote { freq: 1318.51, delay: 0.048, duration: 0.24, gain: 0.16, cutoff: 5000.0 },
            ]));
        }
        "reminder" | "water" | "todo" => {
            play_pcm_async(synth_ios_glass_sequence(&[
                GlassBellNote { freq: 783.99, delay: 0.00, duration: 0.18, gain: 0.15, cutoff: 4000.0 },
                GlassBellNote { freq: 1174.66, delay: 0.08, duration: 0.34, gain: 0.17, cutoff: 4800.0 },
            ]));
        }
        "audio_test" => {
            play_pcm_async(synth_ios_glass_sequence(&[
                GlassBellNote { freq: 523.25, delay: 0.00, duration: 0.22, gain: 0.18, cutoff: 4200.0 },
                GlassBellNote { freq: 659.25, delay: 0.10, duration: 0.22, gain: 0.20, cutoff: 4600.0 },
                GlassBellNote { freq: 783.99, delay: 0.20, duration: 0.26, gain: 0.22, cutoff: 5000.0 },
                GlassBellNote { freq: 1046.50, delay: 0.30, duration: 0.45, gain: 0.24, cutoff: 5400.0 },
            ]));
        }
        "water_drink" => {
            play_pcm_async(synth_water_drink());
        }
        "streak_fanfare" => {
            play_pcm_async(synth_ios_glass_sequence(&[
                GlassBellNote { freq: 523.25, delay: 0.00, duration: 0.20, gain: 0.18, cutoff: 4800.0 },
                GlassBellNote { freq: 659.25, delay: 0.10, duration: 0.22, gain: 0.20, cutoff: 5200.0 },
                GlassBellNote { freq: 783.99, delay: 0.20, duration: 0.24, gain: 0.22, cutoff: 5600.0 },
                GlassBellNote { freq: 1046.50, delay: 0.32, duration: 0.70, gain: 0.26, cutoff: 6400.0 },
                GlassBellNote { freq: 1318.51, delay: 0.44, duration: 0.60, gain: 0.16, cutoff: 7200.0 },
            ]));
        }
        _ => {
            play_default_glass_chime();
        }
    }
}

// --- Native Ambient Soundscape Mixer (rain / cafe / waves / forest) ---

static AMBIENT_TRACKS: OnceLock<Mutex<HashMap<String, f32>>> = OnceLock::new();
static AMBIENT_THREAD_RUNNING: AtomicBool = AtomicBool::new(false);

fn ambient_map() -> &'static Mutex<HashMap<String, f32>> {
    AMBIENT_TRACKS.get_or_init(|| Mutex::new(HashMap::new()))
}

pub fn set_ambient_track(track_id: &str, active: bool, volume_0_1: f32) {
    let any_active = {
        let mut guard = ambient_map().lock().unwrap_or_else(|e| e.into_inner());
        if active && volume_0_1 > 0.01 {
            guard.insert(track_id.to_ascii_lowercase(), volume_0_1.clamp(0.0, 1.0));
        } else {
            guard.remove(&track_id.to_ascii_lowercase());
        }
        !guard.is_empty()
    };

    if any_active && !AMBIENT_THREAD_RUNNING.swap(true, Ordering::SeqCst) {
        let _ = std::thread::Builder::new()
            .name("gili-ambient-mixer".to_string())
            .spawn(run_ambient_mixer_loop);
    }
}

fn next_prng(seed: &mut u64) -> f32 {
    *seed = seed.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407);
    let bits = ((*seed >> 33) as u32) as f32 / (u32::MAX as f32 * 0.5);
    bits - 1.0
}

fn run_ambient_mixer_loop() {
    unsafe {
        let _ = CoInitializeEx(None, COINIT_MULTITHREADED);
    }
    let mut hwo: isize = 0;
    let fmt = WaveFormatEx {
        w_format_tag: WAVE_FORMAT_PCM,
        n_channels: 1,
        n_samples_per_sec: SAMPLE_RATE,
        n_avg_bytes_per_sec: SAMPLE_RATE * 2,
        n_block_align: 2,
        w_bits_per_sample: 16,
        cb_size: 0,
    };

    if unsafe { waveOutOpen(&mut hwo, WAVE_MAPPER, &fmt, 0, 0, 0) } != 0 || hwo == 0 {
        unsafe { CoUninitialize() };
        AMBIENT_THREAD_RUNNING.store(false, Ordering::SeqCst);
        return;
    }

    const CHUNK_SAMPLES: usize = 4410; // 100ms chunks
    let mut slots = [PcmSlot::new(CHUNK_SAMPLES * 2), PcmSlot::new(CHUNK_SAMPLES * 2)];

    let mut seed: u64 = 0x9E37_79B9_7F4A_7C15;
    let mut rain_b0 = 0.0f32;
    let mut rain_b1 = 0.0f32;
    let mut rain_b2 = 0.0f32;
    let mut rain_lp = 0.0f32;
    let mut cafe_brown = 0.0f32;
    let mut cafe_lp = 0.0f32;
    let mut wave_lp = 0.0f32;
    let mut forest_brown = 0.0f32;
    let mut forest_lp = 0.0f32;
    let mut sample_clock: u64 = 0;
    let mut slot: usize = 0;

    loop {
        let active_tracks = {
            let guard = ambient_map().lock().unwrap_or_else(|e| e.into_inner());
            guard.clone()
        };
        if active_tracks.is_empty() {
            break;
        }

        let rain_v = *active_tracks.get("rain").unwrap_or(&0.0);
        let cafe_v = *active_tracks.get("cafe").unwrap_or(&0.0);
        let waves_v = *active_tracks.get("waves").unwrap_or(&0.0);
        let forest_v = active_tracks
            .get("forest")
            .or_else(|| active_tracks.get("fire"))
            .copied()
            .unwrap_or(0.0);

        let mut device_stalled = false;
        unsafe {
            let mut waited_ms = 0u32;
            while slots[slot].prepared
                && (std::ptr::read_volatile(&slots[slot].hdr.dw_flags) & WHDR_DONE) == 0
            {
                if waited_ms >= 2500 {
                    device_stalled = true;
                    break;
                }
                std::thread::sleep(Duration::from_millis(10));
                waited_ms += 10;
            }
            if device_stalled {
                break;
            }
            if slots[slot].prepared {
                let _ = waveOutUnprepareHeader(
                    hwo,
                    slots[slot].hdr.as_mut() as *mut WaveHdr,
                    std::mem::size_of::<WaveHdr>() as u32,
                );
                slots[slot].prepared = false;
            }
        }

        let buf = &mut slots[slot].buf;
        for i in 0..CHUNK_SAMPLES {
            let t = sample_clock as f32 / SAMPLE_RATE as f32;
            sample_clock = sample_clock.wrapping_add(1);
            let w = next_prng(&mut seed);
            let mut sum = 0.0f32;

            if rain_v > 0.005 {
                rain_b0 = 0.997 * rain_b0 + w * 0.029;
                rain_b1 = 0.985 * rain_b1 + w * 0.032;
                rain_b2 = 0.950 * rain_b2 + w * 0.048;
                let pink = (rain_b0 + rain_b1 + rain_b2 + w * 0.04) * 0.34;
                rain_lp += 0.22 * (pink - rain_lp);
                sum += rain_lp * rain_v;
            }
            if cafe_v > 0.005 {
                let w2 = next_prng(&mut seed);
                cafe_brown = (cafe_brown + 0.04 * w2) / 1.04;
                let mod_a = 0.05 + 0.03 * (2.0 * PI * 0.35 * t).sin();
                cafe_lp += mod_a * (cafe_brown * 0.45 - cafe_lp);
                sum += cafe_lp * cafe_v;
            }
            if waves_v > 0.005 {
                let w3 = next_prng(&mut seed);
                let lfo = 0.5 + 0.5 * (2.0 * PI * 0.14 * t).sin();
                let a = 0.03 + 0.09 * lfo;
                wave_lp += a * (w3 * 0.32 - wave_lp);
                sum += wave_lp * (0.25 + 0.75 * lfo) * waves_v;
            }
            if forest_v > 0.005 {
                let w4 = next_prng(&mut seed);
                forest_brown = (forest_brown + 0.02 * w4) / 1.02;
                let breeze = 0.65 + 0.35 * (2.0 * PI * 0.18 * t).sin();
                forest_lp += 0.04 * (forest_brown * 0.42 - forest_lp);
                sum += forest_lp * breeze * forest_v;
            }

            let pcm = (sum.clamp(-0.92, 0.92) * 32767.0) as i16;
            let bytes = pcm.to_le_bytes();
            buf[i * 2] = bytes[0];
            buf[i * 2 + 1] = bytes[1];
        }

        slots[slot].hdr.lp_data = slots[slot].buf.as_mut_ptr();
        slots[slot].hdr.dw_buffer_length = (CHUNK_SAMPLES * 2) as u32;
        slots[slot].hdr.dw_flags = 0;

        let write_ok = unsafe {
            if waveOutPrepareHeader(
                hwo,
                slots[slot].hdr.as_mut() as *mut WaveHdr,
                std::mem::size_of::<WaveHdr>() as u32,
            ) == 0
            {
                slots[slot].prepared = true;
                let ok = waveOutWrite(
                    hwo,
                    slots[slot].hdr.as_mut() as *mut WaveHdr,
                    std::mem::size_of::<WaveHdr>() as u32,
                ) == 0;
                if !ok {
                    slots[slot].hdr.dw_flags |= WHDR_DONE;
                }
                ok
            } else {
                false
            }
        };
        if !write_ok {
            break;
        }
        slot = 1 - slot;
    }

    unsafe {
        safe_close_waveout_slots(hwo, &mut slots);
        CoUninitialize();
    }
    AMBIENT_THREAD_RUNNING.store(false, Ordering::SeqCst);
}
