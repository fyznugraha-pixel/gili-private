import React, { useCallback, useEffect, useRef, useState } from "react";
import { RgbaColor, hexToRgba, rgbaToHex } from "../../../../services/desktopWidgetsService";
import { applyHueDrag, hsvToRgb, rgbToHsv } from "./hsvColorHelpers";

interface HsvColorWheelProps {
  color: RgbaColor;
  isLightMode: boolean;
  isId?: boolean;
  showOpacity?: boolean;
  showHexRow?: boolean;
  onChange: (next: RgbaColor) => void;
  onCommit?: (finalColor: RgbaColor) => void;
}

export const HsvColorWheel: React.FC<HsvColorWheelProps> = ({
  color,
  isLightMode,
  isId = true,
  showOpacity = true,
  showHexRow = true,
  onChange,
  onCommit,
}) => {
  const [h, s, v] = rgbToHsv(color.r, color.g, color.b);
  const preservedHueRef = useRef<number>(h);
  if (s > 0.02) {
    preservedHueRef.current = h;
  }
  const activeHue = s > 0.02 ? h : preservedHueRef.current;
  const displayHue = Math.round(activeHue) % 360;

  const svRef = useRef<HTMLDivElement>(null);
  const isDraggingSvRef = useRef(false);
  const sliderDirtyRef = useRef(false);
  const latestRef = useRef<RgbaColor>(color);
  latestRef.current = color;

  const hex = rgbaToHex(color);
  const [hexInput, setHexInput] = useState(hex);
  useEffect(() => {
    setHexInput(hex);
  }, [hex]);

  const pickSv = useCallback(
    (clientX: number, clientY: number) => {
      const el = svRef.current;
      if (!el) return;
      const rect = el.getBoundingClientRect();
      if (rect.width <= 0 || rect.height <= 0) return;
      const ns = Math.max(0, Math.min(1, (clientX - rect.left) / rect.width));
      const nv = Math.max(0, Math.min(1, 1 - (clientY - rect.top) / rect.height));
      const [r, g, b] = hsvToRgb(activeHue, ns, nv);
      const next = { r, g, b, a: color.a };
      latestRef.current = next;
      onChange(next);
    },
    [activeHue, color.a, onChange]
  );

  const handleSvPointerDown = (e: React.PointerEvent<HTMLDivElement>) => {
    if (e.button !== 0) return;
    isDraggingSvRef.current = true;
    try {
      e.currentTarget.setPointerCapture(e.pointerId);
    } catch {}
    pickSv(e.clientX, e.clientY);
  };

  const handleSvPointerMove = (e: React.PointerEvent<HTMLDivElement>) => {
    if (!isDraggingSvRef.current || (e.buttons & 1) === 0) return;
    pickSv(e.clientX, e.clientY);
  };

  const handleSvPointerUp = () => {
    if (!isDraggingSvRef.current) return;
    isDraggingSvRef.current = false;
    onCommit?.(latestRef.current);
  };

  const handleSvPointerCancel = () => {
    isDraggingSvRef.current = false;
  };

  const handleSvKeyDown = (e: React.KeyboardEvent<HTMLDivElement>) => {
    const step = e.shiftKey ? 0.15 : 0.05;
    let ns = s;
    let nv = v;
    if (e.key === "ArrowLeft") ns = Math.max(0, s - step);
    else if (e.key === "ArrowRight") ns = Math.min(1, s + step);
    else if (e.key === "ArrowUp") nv = Math.min(1, v + step);
    else if (e.key === "ArrowDown") nv = Math.max(0, v - step);
    else return;
    e.preventDefault();
    const [r, g, b] = hsvToRgb(activeHue, ns, nv);
    const next = { r, g, b, a: color.a };
    latestRef.current = next;
    if (onCommit) {
      onCommit(next);
    } else {
      onChange(next);
    }
  };

  const commitHexDraft = () => {
    const parsed = hexToRgba(hexInput, color.a);
    if (!parsed) {
      setHexInput(hex);
      return;
    }
    const normalized = rgbaToHex(parsed);
    setHexInput(normalized);
    if (normalized.toLowerCase() === hex.toLowerCase()) {
      return;
    }
    latestRef.current = parsed;
    if (onCommit) {
      onCommit(parsed);
    } else {
      onChange(parsed);
    }
  };

  const flushDirtySliderCommit = () => {
    if (!sliderDirtyRef.current) return;
    sliderDirtyRef.current = false;
    onCommit?.(latestRef.current);
  };

  const [hr, hg, hb] = hsvToRgb(activeHue, 1, 1);

  return (
    <div className="flex flex-col gap-3">
      {/* 2D Saturation / Value square */}
      <div
        ref={svRef}
        tabIndex={0}
        role="slider"
        aria-label={isId ? "Saturasi dan kecerahan warna" : "Color saturation and brightness"}
        aria-valuemin={0}
        aria-valuemax={100}
        aria-valuenow={Math.round(s * 100)}
        aria-valuetext={`${Math.round(s * 100)}%, ${Math.round(v * 100)}%`}
        onPointerDown={handleSvPointerDown}
        onPointerMove={handleSvPointerMove}
        onPointerUp={handleSvPointerUp}
        onPointerCancel={handleSvPointerCancel}
        onLostPointerCapture={handleSvPointerUp}
        onKeyDown={handleSvKeyDown}
        className="relative h-32 w-full rounded-[14px] overflow-hidden cursor-crosshair select-none touch-none border border-white/15 focus-visible:outline-none focus-visible:ring-2 focus-visible:ring-[#0a84ff]"
        style={{
          backgroundColor: `rgb(${hr}, ${hg}, ${hb})`,
          backgroundImage:
            "linear-gradient(to top, #000, transparent), linear-gradient(to right, #fff, transparent)",
        }}
      >
        <div
          className="absolute w-4 h-4 -ml-2 -mt-2 rounded-full border-2 border-white shadow-[0_2px_8px_rgba(0,0,0,0.6)] pointer-events-none"
          style={{
            left: `${s * 100}%`,
            top: `${(1 - v) * 100}%`,
            backgroundColor: hex,
          }}
        />
      </div>

      {/* Hue spectrum slider */}
      <div className="flex flex-col gap-1">
        <div className={`flex items-center justify-between text-[11px] ${isLightMode ? "text-neutral-600" : "text-zinc-400"}`}>
          <span>{isId ? "Rona Warna (Hue)" : "Color Hue"}</span>
          <span className="tabular-nums">{displayHue}°</span>
        </div>
        <input
          type="range"
          min={0}
          max={359}
          value={displayHue}
          aria-label={isId ? "Rona Warna (Hue)" : "Color Hue"}
          onChange={(e) => {
            const nextHue = Number(e.target.value);
            preservedHueRef.current = nextHue;
            sliderDirtyRef.current = true;
            const next = applyHueDrag(color, nextHue);
            latestRef.current = next;
            onChange(next);
          }}
          onPointerUp={flushDirtySliderCommit}
          onKeyUp={flushDirtySliderCommit}
          className="w-full h-3 rounded-full appearance-none cursor-pointer focus-visible:outline-none focus-visible:ring-2 focus-visible:ring-[#0a84ff]"
          style={{
            background:
              "linear-gradient(to right, #ff0000, #ffff00, #00ff00, #00ffff, #0000ff, #ff00ff, #ff0000)",
          }}
        />
      </div>

      {/* Opacity + Hex input row */}
      <div className="flex flex-wrap items-center gap-3">
        {showOpacity && (
          <div className="flex-1 min-w-[140px] flex flex-col gap-1">
            <div className={`flex items-center justify-between text-[11px] ${isLightMode ? "text-neutral-600" : "text-zinc-400"}`}>
              <span>{isId ? "Opasitas" : "Opacity"}</span>
              <span className="tabular-nums">{Math.round(color.a * 100)}%</span>
            </div>
            <input
              type="range"
              min={15}
              max={100}
              value={Math.round(color.a * 100)}
              aria-label={isId ? "Opasitas warna" : "Color opacity"}
              onChange={(e) => {
                sliderDirtyRef.current = true;
                const next = { ...color, a: Number(e.target.value) / 100 };
                latestRef.current = next;
                onChange(next);
              }}
              onPointerUp={flushDirtySliderCommit}
              onKeyUp={flushDirtySliderCommit}
              className="w-full accent-[#0a84ff] cursor-pointer"
            />
          </div>
        )}
        {showHexRow && (
          <div className="flex items-center gap-2">
            <label
              title={isId ? "Klik untuk pemilih warna sistem" : "Click to open system color picker"}
              className={`relative w-7 h-7 rounded-[9px] border shrink-0 shadow-inner cursor-pointer overflow-hidden focus-within:ring-2 focus-within:ring-[#0a84ff] ${
                isLightMode ? "border-black/25" : "border-white/25"
              }`}
              style={{
                backgroundColor: `rgba(${color.r}, ${color.g}, ${color.b}, ${color.a})`,
              }}
            >
              <input
                type="color"
                value={hex}
                aria-label={isId ? "Pemilih warna sistem" : "System color picker"}
                onChange={(e) => {
                  const parsed = hexToRgba(e.target.value, color.a);
                  if (parsed) {
                    latestRef.current = parsed;
                    if (onCommit) {
                      onCommit(parsed);
                    } else {
                      onChange(parsed);
                    }
                  }
                }}
                className="sr-only"
              />
            </label>
            <input
              type="text"
              value={hexInput}
              aria-label={isId ? "Kode warna hex" : "Hex color code"}
              onChange={(e) => setHexInput(e.target.value)}
              onBlur={commitHexDraft}
              onKeyDown={(e) => {
                if (e.key === "Enter") {
                  commitHexDraft();
                } else if (e.key === "Escape") {
                  setHexInput(hex);
                }
              }}
              className={`w-[86px] h-8 px-2.5 rounded-[10px] border text-[12px] font-mono outline-none focus:border-[#0a84ff] ${
                isLightMode
                  ? "bg-black/[0.04] border-black/15 text-neutral-900"
                  : "bg-[#1a1b22] border-white/15 text-zinc-100"
              }`}
            />
          </div>
        )}
      </div>
    </div>
  );
};
