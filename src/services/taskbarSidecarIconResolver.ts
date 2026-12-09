import {
  getMacOSIconSrc,
  resolveMacOSIconSlug,
  type MacOSIconSlug,
  type NavbarAppItem,
} from "../components/navbar/groups/macosIconMap";
import type { NavbarIconTheme } from "../types/navbar";

const FLUENT_VECTOR_SVGS: Partial<Record<MacOSIconSlug, string>> = {
  finder: `<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128" viewBox="0 0 48 48" fill="none">
    <path d="M4 10C4 7.79086 5.79086 6 8 6H19L24 12H40C42.2091 12 44 13.7909 44 16V38C44 40.2091 42.2091 42 40 42H8C5.79086 42 4 40.2091 4 38V10Z" fill="#FFA000"/>
    <path d="M4 18H44V38C44 40.2091 42.2091 42 40 42H8C5.79086 42 4 40.2091 4 38V18Z" fill="#FFCA28"/>
    <rect x="18" y="22" width="12" height="14" rx="2" fill="#0288D1"/>
    <rect x="21" y="25" width="6" height="2" rx="1" fill="#FFFFFF"/>
  </svg>`,
  vscode: `<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128" viewBox="0 0 256 256" fill="none">
    <path d="M192.5 247.5L250.5 219.5V36.5L192.5 8.5L96.5 101.5L42.5 60.5L6.5 78.5L64.5 128L6.5 177.5L42.5 195.5L96.5 154.5L192.5 247.5Z" fill="#0065A9"/>
    <path d="M192.5 247.5L250.5 219.5V36.5L192.5 8.5L160.5 128L192.5 247.5Z" fill="#007ACC"/>
    <path d="M192.5 8.5L96.5 101.5L42.5 60.5L6.5 78.5L64.5 128L192.5 8.5Z" fill="#1F9CF0"/>
    <path d="M192.5 247.5L96.5 154.5L42.5 195.5L6.5 177.5L64.5 128L192.5 247.5Z" fill="#0065A9"/>
  </svg>`,
  terminal: `<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128" viewBox="0 0 48 48" fill="none">
    <rect width="48" height="48" rx="10" fill="#1E1E1E"/>
    <path d="M12 16L22 24L12 32" stroke="#4AF626" stroke-width="4" stroke-linecap="round" stroke-linejoin="round"/>
    <line x1="24" y1="32" x2="36" y2="32" stroke="#FFFFFF" stroke-width="4" stroke-linecap="round"/>
  </svg>`,
  settings: `<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128" viewBox="0 0 48 48" fill="none">
    <circle cx="24" cy="24" r="22" fill="#0078D4"/>
    <path d="M24 16C19.58 16 16 19.58 16 24C16 28.42 19.58 32 24 32C28.42 32 32 28.42 32 24C32 19.58 28.42 16 24 16Z" fill="#FFFFFF" fill-opacity="0.25"/>
    <path d="M24 19C21.24 19 19 21.24 19 24C19 26.76 21.24 29 24 29C26.76 29 29 26.76 29 24C29 21.24 26.76 19 24 19Z" fill="#FFFFFF"/>
    <circle cx="24" cy="8" r="3" fill="#FFFFFF"/><circle cx="24" cy="40" r="3" fill="#FFFFFF"/>
    <circle cx="8" cy="24" r="3" fill="#FFFFFF"/><circle cx="40" cy="24" r="3" fill="#FFFFFF"/>
    <circle cx="12.7" cy="12.7" r="3" fill="#FFFFFF"/><circle cx="35.3" cy="35.3" r="3" fill="#FFFFFF"/>
    <circle cx="12.7" cy="35.3" r="3" fill="#FFFFFF"/><circle cx="35.3" cy="12.7" r="3" fill="#FFFFFF"/>
  </svg>`,
  calculator: `<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128" viewBox="0 0 48 48" fill="none">
    <rect x="8" y="4" width="32" height="40" rx="6" fill="#2B2D33" stroke="#525660" stroke-width="1.5"/>
    <rect x="13" y="9" width="22" height="9" rx="2.5" fill="#4FC3F7"/>
    <rect x="13" y="22" width="6" height="5" rx="1.5" fill="#E5E7EB"/>
    <rect x="21" y="22" width="6" height="5" rx="1.5" fill="#E5E7EB"/>
    <rect x="29" y="22" width="6" height="5" rx="1.5" fill="#E5E7EB"/>
    <rect x="13" y="29" width="6" height="5" rx="1.5" fill="#E5E7EB"/>
    <rect x="21" y="29" width="6" height="5" rx="1.5" fill="#E5E7EB"/>
    <rect x="29" y="29" width="6" height="11" rx="1.5" fill="#0078D4"/>
    <rect x="13" y="36" width="14" height="4" rx="1.5" fill="#E5E7EB"/>
  </svg>`,
};

// Curated brand logos matching appIcons.tsx & public/logo/
const FLUENT_BRAND_ASSETS: Partial<Record<MacOSIconSlug, string>> = {
  chrome: "/logo/chrome.png",
  spotify: "/logo/spotify.png",
  discord: "/logo/discord.webp",
  whatsapp: "/logo/whatsapp.svg",
  brave: "/logo/brave.png",
  edge: "/logo/edge.png",
  firefox: "/logo/firefox.png",
  netflix: "/logo/Netflix_icon.svg.webp",
  telegram: "/logo/telegram.svg",
  vlc: "/logo/vlc.png",
  youtube: "/logo/youtube.png",
  youtubemusic: "/logo/youtube-music.png",
  instagram: "/logo/Instagram_icon.png",
  reddit: "/logo/reddit.png",
};

const assetPngCache = new Map<string, string>();
const assetFailedCache = new Set<string>();
const assetPendingCache = new Map<string, Promise<string | null>>();

function loadImageElement(src: string): Promise<HTMLImageElement> {
  return new Promise((resolve, reject) => {
    const img = new Image();
    img.crossOrigin = "anonymous";
    img.onload = () => resolve(img);
    img.onerror = () => reject(new Error(`Failed to load icon: ${src}`));
    img.src = src;
  });
}

async function rasterizeAssetToPng(cacheKey: string, src: string, size = 128): Promise<string | null> {
  const cached = assetPngCache.get(cacheKey);
  if (cached) return cached;
  if (assetFailedCache.has(cacheKey)) return null;

  const inflight = assetPendingCache.get(cacheKey);
  if (inflight) return inflight;

  const task = (async () => {
    try {
      const img = await loadImageElement(src);
      const canvas = document.createElement("canvas");
      canvas.width = size;
      canvas.height = size;
      const ctx = canvas.getContext("2d");
      if (!ctx) return null;

      ctx.clearRect(0, 0, size, size);
      const iw = img.naturalWidth || size;
      const ih = img.naturalHeight || size;
      const scale = Math.min(size / iw, size / ih);
      const dw = iw * scale;
      const dh = ih * scale;
      ctx.imageSmoothingEnabled = true;
      ctx.imageSmoothingQuality = "high";
      ctx.drawImage(img, (size - dw) * 0.5, (size - dh) * 0.5, dw, dh);

      const pngUrl = canvas.toDataURL("image/png");
      assetPngCache.set(cacheKey, pngUrl);
      return pngUrl;
    } catch {
      assetFailedCache.add(cacheKey);
      return null;
    } finally {
      assetPendingCache.delete(cacheKey);
    }
  })();

  assetPendingCache.set(cacheKey, task);
  return task;
}

async function rasterizeGiliMacOSSquircle(size = 128): Promise<string | null> {
  const key = "ios:gili";
  const cached = assetPngCache.get(key);
  if (cached) return cached;
  if (assetFailedCache.has(key)) return null;

  const inflight = assetPendingCache.get(key);
  if (inflight) return inflight;

  const task = (async () => {
    try {
      const img = await loadImageElement("/gili-icons/gili-icon.svg");
      const canvas = document.createElement("canvas");
      canvas.width = size;
      canvas.height = size;
      const ctx = canvas.getContext("2d");
      if (!ctx) return null;

      const r = Math.round(size * 0.225);
      const pad = 4;
      const w = size - pad * 2;
      ctx.beginPath();
      ctx.roundRect(pad, pad, w, w, r);
      ctx.closePath();

      const grad = ctx.createLinearGradient(0, pad, 0, pad + w);
      grad.addColorStop(0, "#1E293B");
      grad.addColorStop(1, "#0B111C");
      ctx.fillStyle = grad;
      ctx.fill();

      const logoSz = Math.round(w * 0.68);
      ctx.drawImage(img, (size - logoSz) * 0.5, (size - logoSz) * 0.5, logoSz, logoSz);

      const pngUrl = canvas.toDataURL("image/png");
      assetPngCache.set(key, pngUrl);
      return pngUrl;
    } catch {
      assetFailedCache.add(key);
      return null;
    } finally {
      assetPendingCache.delete(key);
    }
  })();

  assetPendingCache.set(key, task);
  return task;
}

export interface SidecarAppIconInput {
  id: string;
  name: string;
  targetPath?: string;
  lnkPath?: string;
  iconDataUrl?: string;
  iconType?: string;
}

export interface ResolvedSidecarIcon {
  iconDataUrl: string;
  isCuratedIcon: boolean;
}

export async function resolveThemedSidecarIcon(
  app: SidecarAppIconInput,
  theme: NavbarIconTheme
): Promise<ResolvedSidecarIcon> {
  const fallback = app.iconDataUrl || "";
  const isGili = app.iconType === "gili" || /\bgili\b/i.test(`${app.id} ${app.name}`);

  const navItem: NavbarAppItem = {
    id: app.id,
    name: app.name,
    targetPath: app.targetPath,
    lnkPath: app.lnkPath,
    icon: fallback,
    iconType: app.iconType,
  };

  if (theme === "ios") {
    if (isGili) {
      const png = await rasterizeGiliMacOSSquircle();
      if (png) return { iconDataUrl: png, isCuratedIcon: true };
    }
    const slug = resolveMacOSIconSlug(navItem);
    if (slug) {
      const src = getMacOSIconSrc(slug);
      const png = await rasterizeAssetToPng(`ios:${slug}`, src);
      if (png) return { iconDataUrl: png, isCuratedIcon: true };
    }
    return { iconDataUrl: fallback, isCuratedIcon: false };
  }

  if (theme === "fluent") {
    if (isGili) {
      const png = await rasterizeAssetToPng("fluent:gili", "/gili-icons/app-icon/gili-app-icon.svg");
      if (png) return { iconDataUrl: png, isCuratedIcon: true };
    }
    const slug = resolveMacOSIconSlug(navItem);
    if (slug) {
      const svgMarkup = FLUENT_VECTOR_SVGS[slug];
      if (svgMarkup) {
        const svgUrl = `data:image/svg+xml;charset=utf-8,${encodeURIComponent(svgMarkup)}`;
        const png = await rasterizeAssetToPng(`fluent:svg:${slug}`, svgUrl);
        if (png) return { iconDataUrl: png, isCuratedIcon: true };
      }
      const brandPath = FLUENT_BRAND_ASSETS[slug];
      if (brandPath) {
        const png = await rasterizeAssetToPng(`fluent:brand:${slug}`, brandPath);
        if (png) return { iconDataUrl: png, isCuratedIcon: true };
      }
    }
    return { iconDataUrl: fallback, isCuratedIcon: false };
  }

  // Native Windows & all 11 styled tile variants use the authentic native .exe icon (matching appIcons.tsx)
  return { iconDataUrl: fallback, isCuratedIcon: false };
}
