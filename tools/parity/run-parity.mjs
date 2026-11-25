import fs from "fs";
import path from "path";
import { execFileSync, spawn } from "child_process";
import { fileURLToPath } from "url";

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const repoRoot = path.resolve(__dirname, "..", "..");
const outDir = path.join(__dirname, "out");
fs.mkdirSync(outDir, { recursive: true });

const TARGETS = [
  { id: "standby-analog", w: 560, h: 560, crate: "gili-standby", bin: "parity_snapshot" },
  { id: "standby-analog-night", w: 560, h: 560, crate: "gili-standby", bin: "parity_snapshot" },
  { id: "standby-clock-bold", w: 1280, h: 720, crate: "gili-standby", bin: "parity_snapshot" },
  { id: "standby-clock-analog", w: 1280, h: 720, crate: "gili-standby", bin: "parity_snapshot" },
  { id: "standby-clock-serif-night", w: 1280, h: 720, crate: "gili-standby", bin: "parity_snapshot" },
  { id: "standby-calendar", w: 560, h: 420, crate: "gili-standby", bin: "parity_snapshot" },
  { id: "standby-digital-widget", w: 560, h: 320, crate: "gili-standby", bin: "parity_snapshot" },
  { id: "standby-weather-prayer", w: 560, h: 420, crate: "gili-standby", bin: "parity_snapshot" },
  { id: "standby-pomodoro", w: 560, h: 420, crate: "gili-standby", bin: "parity_snapshot" },
  { id: "standby-todo", w: 560, h: 420, crate: "gili-standby", bin: "parity_snapshot" },
  { id: "standby-hydration", w: 560, h: 320, crate: "gili-standby", bin: "parity_snapshot" },
  { id: "standby-system", w: 560, h: 320, crate: "gili-standby", bin: "parity_snapshot" },
  { id: "standby-media-widget", w: 560, h: 460, crate: "gili-standby", bin: "parity_snapshot" },
  { id: "standby-widget-stack", w: 1280, h: 720, crate: "gili-standby", bin: "parity_snapshot" },
  { id: "standby-weather-board", w: 1280, h: 720, crate: "gili-standby", bin: "parity_snapshot" },
  { id: "standby-media-view", w: 1280, h: 720, crate: "gili-standby", bin: "parity_snapshot" },
  { id: "standby-overlay-widgets", w: 1280, h: 720, crate: "gili-standby", bin: "parity_snapshot" },
  { id: "standby-overlay-clock", w: 1280, h: 720, crate: "gili-standby", bin: "parity_snapshot" },
  { id: "miniplayer-bar", w: 440, h: 110, crate: "gili-miniplayer", bin: "miniplayer_parity" },
  { id: "miniplayer-bar-hover", w: 440, h: 150, crate: "gili-miniplayer", bin: "miniplayer_parity" },
  { id: "miniplayer-card", w: 420, h: 320, crate: "gili-miniplayer", bin: "miniplayer_parity" },
  { id: "miniplayer-card-hover", w: 420, h: 356, crate: "gili-miniplayer", bin: "miniplayer_parity" },
  { id: "taskbar-floating-solid", w: 720, h: 96, crate: "gili-taskbar", bin: "taskbar_parity" },
  { id: "taskbar-floating-liquid", w: 720, h: 96, crate: "gili-taskbar", bin: "taskbar_parity" },
  { id: "taskbar-anchored-solid", w: 780, h: 96, crate: "gili-taskbar", bin: "taskbar_parity" },
  { id: "taskbar-floating-light", w: 720, h: 96, crate: "gili-taskbar", bin: "taskbar_parity" },
  { id: "taskbar-vertical-left", w: 104, h: 560, crate: "gili-taskbar", bin: "taskbar_parity" },
  { id: "taskbar-theme-glass", w: 720, h: 96, crate: "gili-taskbar", bin: "taskbar_parity" },
  { id: "taskbar-theme-neon-labels", w: 820, h: 96, crate: "gili-taskbar", bin: "taskbar_parity" },
  { id: "taskbar-theme-ios", w: 720, h: 96, crate: "gili-taskbar", bin: "taskbar_parity" },
  { id: "taskbar-window-preview", w: 520, h: 210, crate: "gili-taskbar", bin: "taskbar_parity" },
  { id: "taskbar-mods-b1-compact", w: 780, h: 96, crate: "gili-taskbar", bin: "taskbar_parity" },
  { id: "taskbar-mods-b1-pills-a", w: 900, h: 96, crate: "gili-taskbar", bin: "taskbar_parity" },
  { id: "taskbar-mods-b1-pills-b", w: 760, h: 96, crate: "gili-taskbar", bin: "taskbar_parity" },
  { id: "taskbar-mods-b2-sys", w: 1080, h: 96, crate: "gili-taskbar", bin: "taskbar_parity" },
  { id: "taskbar-mods-b2-life", w: 1160, h: 96, crate: "gili-taskbar", bin: "taskbar_parity" },
  { id: "taskbar-mods-b2-compact", w: 760, h: 96, crate: "gili-taskbar", bin: "taskbar_parity" },
  { id: "taskbar-flyout-start", w: 600, h: 640, crate: "gili-taskbar", bin: "taskbar_parity" },
  { id: "taskbar-flyout-search", w: 740, h: 700, crate: "gili-taskbar", bin: "taskbar_parity" },
  { id: "taskbar-flyout-quick", w: 400, h: 374, crate: "gili-taskbar", bin: "taskbar_parity" },
  { id: "taskbar-flyout-sound", w: 400, h: 540, crate: "gili-taskbar", bin: "taskbar_parity" },
  { id: "taskbar-flyout-notif-cal", w: 392, h: 616, crate: "gili-taskbar", bin: "taskbar_parity" },
  { id: "taskbar-flyout-tray", w: 260, h: 300, crate: "gili-taskbar", bin: "taskbar_parity" },
  { id: "notch-idle-solid", w: 320, h: 72, crate: "gili-notch", bin: "notch_parity" },
  { id: "notch-idle-island-glass", w: 360, h: 88, crate: "gili-notch", bin: "notch_parity" },
  { id: "notch-idle-media", w: 380, h: 96, crate: "gili-notch", bin: "notch_parity" },
  { id: "notch-hud-volume", w: 340, h: 96, crate: "gili-notch", bin: "notch_parity" },
  { id: "notch-hud-notif", w: 460, h: 136, crate: "gili-notch", bin: "notch_parity" },
  { id: "notch-expanded-frame", w: 740, h: 332, crate: "gili-notch", bin: "notch_parity" },
  { id: "notch-tab-media", w: 740, h: 332, crate: "gili-notch", bin: "notch_parity" },
  { id: "notch-tab-lyrics", w: 740, h: 332, crate: "gili-notch", bin: "notch_parity" },
  { id: "notch-tab-control", w: 740, h: 332, crate: "gili-notch", bin: "notch_parity" },
  { id: "notch-tab-mixer", w: 740, h: 332, crate: "gili-notch", bin: "notch_parity" },
  { id: "notch-tab-todo", w: 740, h: 332, crate: "gili-notch", bin: "notch_parity" },
  { id: "notch-tab-note", w: 740, h: 332, crate: "gili-notch", bin: "notch_parity" },
  { id: "notch-tab-pomodoro", w: 740, h: 332, crate: "gili-notch", bin: "notch_parity" },
  { id: "notch-tab-sysmon", w: 740, h: 332, crate: "gili-notch", bin: "notch_parity" },
  { id: "notch-tab-water", w: 740, h: 332, crate: "gili-notch", bin: "notch_parity" },
  { id: "notch-tab-prayer", w: 740, h: 332, crate: "gili-notch", bin: "notch_parity" },
  { id: "notch-tab-shelf", w: 740, h: 332, crate: "gili-notch", bin: "notch_parity" },
  { id: "notch-tab-clipboard", w: 740, h: 332, crate: "gili-notch", bin: "notch_parity" },
  { id: "notch-tab-notif", w: 740, h: 416, crate: "gili-notch", bin: "notch_parity" },
  { id: "notch-tab-aichat", w: 740, h: 470, crate: "gili-notch", bin: "notch_parity" },
  { id: "settings-shell-dark", w: 860, h: 600, crate: "gili-settings", bin: "settings_parity" },
  { id: "settings-shell-light", w: 860, h: 600, crate: "gili-settings", bin: "settings_parity" },
  { id: "settings-sidebar-collapsed", w: 860, h: 600, crate: "gili-settings", bin: "settings_parity" },
  { id: "settings-tab-general", w: 860, h: 680, crate: "gili-settings", bin: "settings_parity" },
  { id: "settings-tab-appearance", w: 860, h: 820, crate: "gili-settings", bin: "settings_parity" },
  { id: "settings-tab-appearance-lower", w: 860, h: 780, crate: "gili-settings", bin: "settings_parity" },
  { id: "settings-tab-notifications", w: 860, h: 740, crate: "gili-settings", bin: "settings_parity" },
  { id: "settings-tab-shortcuts", w: 860, h: 860, crate: "gili-settings", bin: "settings_parity" },
  { id: "settings-tab-system", w: 860, h: 600, crate: "gili-settings", bin: "settings_parity" },
  { id: "settings-tab-tabs", w: 860, h: 960, crate: "gili-settings", bin: "settings_parity" },
  { id: "settings-tab-tabs-lower", w: 860, h: 680, crate: "gili-settings", bin: "settings_parity" },
  { id: "settings-tab-idle", w: 860, h: 760, crate: "gili-settings", bin: "settings_parity" },
  { id: "settings-tab-taskbar", w: 860, h: 880, crate: "gili-settings", bin: "settings_parity" },
  { id: "settings-tab-taskbar-cards", w: 860, h: 920, crate: "gili-settings", bin: "settings_parity" },
  { id: "settings-tab-taskbar-lower", w: 860, h: 960, crate: "gili-settings", bin: "settings_parity" },
  { id: "settings-tab-standby", w: 860, h: 880, crate: "gili-settings", bin: "settings_parity" },
  { id: "settings-tab-standby-lower", w: 860, h: 820, crate: "gili-settings", bin: "settings_parity" },
  { id: "settings-tab-widgets", w: 860, h: 880, crate: "gili-settings", bin: "settings_parity" },
  { id: "settings-tab-widgets-lower", w: 860, h: 880, crate: "gili-settings", bin: "settings_parity" },
  { id: "settings-tab-about", w: 860, h: 860, crate: "gili-settings", bin: "settings_parity" },
  { id: "settings-tab-about-lower", w: 860, h: 720, crate: "gili-settings", bin: "settings_parity" },
  { id: "settings-tab-support", w: 860, h: 780, crate: "gili-settings", bin: "settings_parity" },
];

const EDGE_PATHS = [
  "C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe",
  "C:\\Program Files\\Microsoft\\Edge\\Application\\msedge.exe",
  "C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe",
];

const wait = (ms) => new Promise((r) => setTimeout(r, ms));

function findBrowser() {
  for (const p of EDGE_PATHS) {
    if (fs.existsSync(p)) return p;
  }
  throw new Error("Could not find Edge or Chrome executable");
}

async function waitForHttp(url, timeoutMs = 20000) {
  const start = Date.now();
  while (Date.now() - start < timeoutMs) {
    try {
      const res = await fetch(url);
      if (res.ok) return;
    } catch {}
    await wait(200);
  }
  throw new Error(`Timed out waiting for ${url}`);
}

async function createCdpSession(debugPort) {
  await waitForHttp(`http://127.0.0.1:${debugPort}/json/list`);
  const pages = await (await fetch(`http://127.0.0.1:${debugPort}/json/list`)).json();
  const page = pages.find((p) => p.type === "page") || pages[0];
  const ws = new WebSocket(page.webSocketDebuggerUrl);
  await new Promise((resolve, reject) => {
    ws.onopen = resolve;
    ws.onerror = reject;
  });

  let nextId = 1;
  const pending = new Map();
  ws.onmessage = (ev) => {
    const msg = JSON.parse(ev.data);
    if (msg.id && pending.has(msg.id)) {
      const { resolve, reject } = pending.get(msg.id);
      pending.delete(msg.id);
      if (msg.error) reject(new Error(msg.error.message));
      else resolve(msg.result);
    }
  };

  const send = (method, params = {}) =>
    new Promise((resolve, reject) => {
      const id = nextId++;
      pending.set(id, { resolve, reject });
      ws.send(JSON.stringify({ id, method, params }));
    });

  await send("Page.enable");
  await send("Network.enable");
  await send("Network.setBlockedURLs", {
    urls: [
      "https://itunes.apple.com/*",
      "https://api.deezer.com/*",
      "https://*.mzstatic.com/*",
      "https://*.dzcdn.net/*",
      "https://www.gstatic.com/*",
      "https://api.open-meteo.com/*",
      "https://geocoding-api.open-meteo.com/*",
      "https://air-quality-api.open-meteo.com/*",
      "https://api.aladhan.com/*",
    ],
  });
  return { send, close: () => ws.close() };
}

function compareAndStitch(webviewPng, nativePng, comparePng, label) {
  const ps = `
Add-Type -AssemblyName System.Drawing
$a = New-Object System.Drawing.Bitmap("${webviewPng.replace(/\\/g, "\\\\")}")
$b = New-Object System.Drawing.Bitmap("${nativePng.replace(/\\/g, "\\\\")}")
$w = [Math]::Min($a.Width, $b.Width)
$h = [Math]::Min($a.Height, $b.Height)
$diffBmp = New-Object System.Drawing.Bitmap($w, $h)
$rect = New-Object System.Drawing.Rectangle(0, 0, $w, $h)
$da = $a.LockBits($rect, [System.Drawing.Imaging.ImageLockMode]::ReadOnly, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$db = $b.LockBits($rect, [System.Drawing.Imaging.ImageLockMode]::ReadOnly, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$dd = $diffBmp.LockBits($rect, [System.Drawing.Imaging.ImageLockMode]::WriteOnly, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$len = $w * $h * 4
$ba = New-Object byte[] $len
$bb = New-Object byte[] $len
$bd = New-Object byte[] $len
[System.Runtime.InteropServices.Marshal]::Copy($da.Scan0, $ba, 0, $len)
[System.Runtime.InteropServices.Marshal]::Copy($db.Scan0, $bb, 0, $len)
$sumErr = [double]0
$match4 = 0
$match12 = 0
$pixels = $w * $h
for ($i = 0; $i -lt $len; $i += 4) {
  $db0 = [Math]::Abs([int]$ba[$i] - [int]$bb[$i])
  $dg0 = [Math]::Abs([int]$ba[$i+1] - [int]$bb[$i+1])
  $dr0 = [Math]::Abs([int]$ba[$i+2] - [int]$bb[$i+2])
  $mx = [Math]::Max($dr0, [Math]::Max($dg0, $db0))
  $avg = ($dr0 + $dg0 + $db0) / 3.0
  $sumErr += $avg
  if ($mx -le 4) { $match4++ }
  if ($mx -le 12) { $match12++ }
  $amp = [Math]::Min(255, $mx * 4)
  $bd[$i] = [byte]([Math]::Min(255, $db0 * 3))
  $bd[$i+1] = [byte]([Math]::Min(255, $dg0 * 2))
  $bd[$i+2] = [byte]$amp
  $bd[$i+3] = 255
}
[System.Runtime.InteropServices.Marshal]::Copy($bd, 0, $dd.Scan0, $len)
$a.UnlockBits($da); $b.UnlockBits($db); $diffBmp.UnlockBits($dd)

$mae = [Math]::Round($sumErr / $pixels, 2)
$p4 = [Math]::Round(($match4 * 100.0) / $pixels, 2)
$p12 = [Math]::Round(($match12 * 100.0) / $pixels, 2)

$pad = 8
$headerH = 34
$canvas = New-Object System.Drawing.Bitmap(($w * 3 + $pad * 4), ($h + $headerH + $pad * 2))
$g = [System.Drawing.Graphics]::FromImage($canvas)
$g.Clear([System.Drawing.Color]::FromArgb(18, 20, 26))
$font = New-Object System.Drawing.Font("Segoe UI", 12, [System.Drawing.FontStyle]::Bold)
$fg = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(245, 247, 250))
$accent = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(96, 165, 250))

$g.DrawString("WEBVIEW2 REFERENCE (${label})", $font, $fg, $pad, 8)
$g.DrawString("NATIVE DIRECT2D (RUST)", $font, $accent, ($pad * 2 + $w), 8)
$g.DrawString("4x DIFF | MAE=$mae | <=4: $p4% | <=12: $p12%", $font, $fg, ($pad * 3 + $w * 2), 8)

$g.DrawImage($a, $pad, $headerH + $pad, $w, $h)
$g.DrawImage($b, $pad * 2 + $w, $headerH + $pad, $w, $h)
$g.DrawImage($diffBmp, $pad * 3 + $w * 2, $headerH + $pad, $w, $h)

$g.Dispose(); $font.Dispose(); $fg.Dispose(); $accent.Dispose()
$a.Dispose(); $b.Dispose(); $diffBmp.Dispose()
$canvas.Save("${comparePng.replace(/\\/g, "\\\\")}", [System.Drawing.Imaging.ImageFormat]::Png)
$canvas.Dispose()
Write-Output ("METRICS|${label}|" + $mae + "|" + $p4 + "|" + $p12)
`;
  const out = execFileSync("powershell", ["-NoProfile", "-Command", ps]).toString().trim();
  const metricLine = out.split(/\r?\n/).find((l) => l.startsWith("METRICS|")) || out;
  console.log(metricLine);
}

async function main() {
  const filterArg = process.argv.slice(2).filter((a) => !a.startsWith("--"));
  const selected =
    filterArg.length > 0 ? TARGETS.filter((t) => filterArg.includes(t.id)) : TARGETS;

  const browser = findBrowser();
  const port = 1487;
  const cdpPort = 9231;

  const uniqueBins = new Map();
  for (const t of selected) {
    uniqueBins.set(`${t.crate}:${t.bin}`, { crate: t.crate, bin: t.bin });
  }
  for (const { crate, bin } of uniqueBins.values()) {
    console.log(`Building native ${crate}/${bin} binary...`);
    execFileSync(
      "cargo",
      ["build", "--manifest-path", path.join(repoRoot, "src-tauri", "Cargo.toml"), "-p", crate, "--bin", bin],
      { stdio: "inherit", cwd: repoRoot }
    );
  }

  console.log(`Starting Vite dev server on http://127.0.0.1:${port}...`);
  const vite = spawn(
    "cmd.exe",
    ["/c", "npx", "vite", "--host", "127.0.0.1", "--port", String(port), "--strictPort"],
    { cwd: repoRoot, stdio: "ignore" }
  );
  const edge = spawn(
    browser,
    [
      "--headless=new",
      "--disable-gpu",
      "--hide-scrollbars",
      "--force-device-scale-factor=1",
      `--remote-debugging-port=${cdpPort}`,
      "about:blank",
    ],
    { stdio: "ignore" }
  );

  try {
    await waitForHttp(`http://127.0.0.1:${port}/`);
    // Use CDP Emulation.setDeviceMetricsOverride so window.innerWidth/innerHeight match WxH 1:1
    // (Edge --window-size on Windows includes invisible Win32 window chrome in innerHeight).
    const cdp = await createCdpSession(cdpPort);

    for (const t of selected) {
      const wvOut = path.join(outDir, `${t.id}-webview.png`);
      const natOut = path.join(outDir, `${t.id}-native.png`);
      const cmpOut = path.join(outDir, `${t.id}-compare.png`);

      await cdp.send("Emulation.setDeviceMetricsOverride", {
        width: t.w,
        height: t.h,
        deviceScaleFactor: 1,
        mobile: false,
      });
      await cdp.send("Page.navigate", { url: `http://127.0.0.1:${port}/?parity=${t.id}` });
      for (let attempt = 0; attempt < 120; attempt++) {
        await wait(150);
        const ready = await cdp.send("Runtime.evaluate", {
          returnByValue: true,
          expression: `window.location.search.includes(${JSON.stringify(t.id)}) && document.fonts.status === 'loaded' && (document.querySelector('#root')?.innerHTML?.length || 0) > 60`,
        });
        if (ready?.result?.value) break;
      }
      // Wait for React.lazy Suspense module chunks to finish mounting (zero empty wrapper slots)
      let prevSig = "";
      for (let settle = 0; settle < 40; settle++) {
        await wait(160);
        const sigRes = await cdp.send("Runtime.evaluate", {
          returnByValue: true,
          expression: `(() => {
            const d = document.querySelector('[data-gili-navbar-dock]');
            if (!d) return 'nodock:' + (document.querySelector('#root')?.innerHTML?.length || 0);
            const slots = Array.from(d.querySelectorAll(':scope > div:last-child > div > div'));
            const empty = slots.filter(el => el.getBoundingClientRect().width < 4).length;
            const r = d.getBoundingClientRect();
            return Math.round(r.width) + 'x' + Math.round(r.height) + ':empty=' + empty + ':n=' + slots.length;
          })()`,
        });
        const sig = String(sigRes?.result?.value || "");
        const hasEmpty = sig.includes(":empty=") && !sig.includes(":empty=0:");
        if (settle >= 2 && !hasEmpty && sig === prevSig && !sig.startsWith("0x")) break;
        prevSig = sig;
      }
      await wait(180);

      const shot = await cdp.send("Page.captureScreenshot", {
        format: "png",
        clip: { x: 0, y: 0, width: t.w, height: t.h, scale: 1 },
      });
      fs.writeFileSync(wvOut, Buffer.from(shot.data, "base64"));

      const nativeExe = path.join(repoRoot, "src-tauri", "target", "debug", `${t.bin}.exe`);
      execFileSync(nativeExe, [t.id, natOut], { stdio: "pipe" });
      compareAndStitch(wvOut, natOut, cmpOut, t.id);
    }
    cdp.close();
    console.log(`\nParity comparison sheets saved to ${outDir}`);
  } finally {
    try { execFileSync("taskkill", ["/pid", String(edge.pid), "/T", "/F"], { stdio: "ignore" }); } catch {}
    try { execFileSync("taskkill", ["/pid", String(vite.pid), "/T", "/F"], { stdio: "ignore" }); } catch {}
  }
}

main().catch((err) => {
  console.error(err);
  process.exit(1);
});
