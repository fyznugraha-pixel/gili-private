import React from "react";
import { GiliWallpaper, WallpaperVariant } from "./GiliWallpaper";

interface LaptopScreenFrameProps {
  screenWidth?: number;
  screenHeight?: number;
  scale?: number;
  wallpaper?: WallpaperVariant;
  wallpaperMix?: number;
  showMockWorkspace?: boolean;
  desktopContentSlot?: React.ReactNode;
  notchSlot?: React.ReactNode;
  dockSlot?: React.ReactNode;
  dockBottomOffset?: number;
  cursorSlot?: React.ReactNode;
  className?: string;
}

const WorkspaceBackdropWindow: React.FC<{ width: number; height: number }> = ({
  width,
  height,
}) => {
  const cardW = Math.round(width * 0.72);
  const cardH = Math.round(height * 0.56);

  return (
    <div
      style={{
        position: "absolute",
        left: Math.round((width - cardW) / 2),
        top: Math.round(height * 0.22),
        width: cardW,
        height: cardH,
        borderRadius: 12,
        backgroundColor: "rgba(11, 16, 28, 0.66)",
        border: "1px solid rgba(255, 255, 255, 0.085)",
        boxShadow: "0 24px 60px rgba(0, 0, 0, 0.45)",
        display: "flex",
        flexDirection: "column",
        overflow: "hidden",
        pointerEvents: "none",
      }}
    >
      <div
        style={{
          height: 30,
          padding: "0 14px",
          borderBottom: "1px solid rgba(255, 255, 255, 0.06)",
          backgroundColor: "rgba(255, 255, 255, 0.025)",
          display: "flex",
          alignItems: "center",
          justifyContent: "space-between",
        }}
      >
        <div style={{ display: "flex", alignItems: "center", gap: 8 }}>
          <div style={{ width: 9, height: 9, borderRadius: 2.5, backgroundColor: "rgba(56, 130, 246, 0.6)" }} />
          <div style={{ width: 88, height: 6, borderRadius: 99, backgroundColor: "rgba(255, 255, 255, 0.16)" }} />
        </div>
        <div style={{ display: "flex", alignItems: "center", gap: 11, opacity: 0.4 }}>
          <div style={{ width: 8, height: 1.5, backgroundColor: "#e2e8f0" }} />
          <div style={{ width: 7, height: 7, border: "1.2px solid #e2e8f0", borderRadius: 1.5 }} />
          <div style={{ width: 8, height: 8, fontSize: 10, lineHeight: "8px", color: "#e2e8f0", fontWeight: 600 }}>
            ×
          </div>
        </div>
      </div>

      <div style={{ flex: 1, display: "flex", padding: 12, gap: 12 }}>
        <div
          style={{
            width: 118,
            borderRadius: 8,
            backgroundColor: "rgba(255, 255, 255, 0.02)",
            border: "1px solid rgba(255, 255, 255, 0.04)",
            padding: 10,
            display: "flex",
            flexDirection: "column",
            gap: 8,
          }}
        >
          {[0.8, 0.62, 0.72, 0.48].map((ratio, idx) => (
            <div
              key={idx}
              style={{
                height: 7,
                width: `${ratio * 100}%`,
                borderRadius: 99,
                backgroundColor: idx === 0 ? "rgba(56, 189, 248, 0.28)" : "rgba(255, 255, 255, 0.09)",
              }}
            />
          ))}
        </div>

        <div
          style={{
            flex: 1,
            borderRadius: 8,
            background: "linear-gradient(145deg, rgba(30, 41, 59, 0.45) 0%, rgba(15, 23, 42, 0.35) 100%)",
            border: "1px solid rgba(255, 255, 255, 0.05)",
            padding: 16,
            display: "flex",
            flexDirection: "column",
            gap: 10,
          }}
        >
          <div style={{ width: "42%", height: 11, borderRadius: 99, backgroundColor: "rgba(255, 255, 255, 0.14)" }} />
          <div style={{ width: "84%", height: 7, borderRadius: 99, backgroundColor: "rgba(255, 255, 255, 0.07)" }} />
          <div style={{ width: "68%", height: 7, borderRadius: 99, backgroundColor: "rgba(255, 255, 255, 0.06)" }} />
          <div
            style={{
              marginTop: 6,
              flex: 1,
              borderRadius: 8,
              background: "linear-gradient(135deg, rgba(56, 130, 246, 0.14) 0%, rgba(15, 23, 42, 0.25) 100%)",
              border: "1px solid rgba(56, 130, 246, 0.16)",
            }}
          />
        </div>
      </div>
    </div>
  );
};

export const LaptopScreenFrame: React.FC<LaptopScreenFrameProps> = ({
  screenWidth = 1080,
  screenHeight = 640,
  scale = 1,
  wallpaper = "darkSapphire",
  wallpaperMix,
  showMockWorkspace = true,
  desktopContentSlot,
  notchSlot,
  dockSlot,
  dockBottomOffset = 0,
  cursorSlot,
  className = "",
}) => {
  const sideBezel = 11;
  const topBezel = 11;
  const bottomChin = 17;
  const deckOverhang = 18;
  const deckHeight = 15;

  const lidWidth = screenWidth + sideBezel * 2;
  const lidHeight = screenHeight + topBezel + bottomChin;
  const outerWidth = lidWidth + deckOverhang * 2;
  const outerHeight = lidHeight + deckHeight;

  return (
    <div
      className={className}
      style={{
        position: "relative",
        width: Math.round(outerWidth * scale),
        height: Math.round(outerHeight * scale),
        flexShrink: 0,
      }}
    >
      <div
        style={{
          width: outerWidth,
          height: outerHeight,
          transform: `scale(${scale})`,
          transformOrigin: "top left",
          display: "flex",
          flexDirection: "column",
          alignItems: "center",
        }}
      >
        <div
          style={{
            width: lidWidth,
            height: lidHeight,
            borderRadius: "20px 20px 8px 8px",
            padding: `${topBezel}px ${sideBezel}px ${bottomChin}px`,
            backgroundColor: "#030407",
            border: "1.5px solid rgba(255, 255, 255, 0.16)",
            boxShadow: "0 28px 70px rgba(0, 0, 0, 0.72), inset 0 1px 0 rgba(255, 255, 255, 0.14)",
            position: "relative",
            boxSizing: "border-box",
          }}
        >
          <div
            style={{
              position: "relative",
              width: screenWidth,
              height: screenHeight,
              borderRadius: 8,
              overflow: "hidden",
              backgroundColor: "#05070c",
              boxShadow: "inset 0 0 0 1px rgba(255, 255, 255, 0.08)",
            }}
          >
            <GiliWallpaper variant={wallpaper} vibrantMix={wallpaperMix} />
            {showMockWorkspace && <WorkspaceBackdropWindow width={screenWidth} height={screenHeight} />}
            {desktopContentSlot}

            {notchSlot && (
              <div style={{ position: "absolute", top: 0, left: 0, right: 0, display: "flex", justifyContent: "center", zIndex: 30 }}>
                {notchSlot}
              </div>
            )}

            {dockSlot && (
              <div style={{ position: "absolute", bottom: dockBottomOffset, left: 0, right: 0, display: "flex", justifyContent: "center", zIndex: 30 }}>
                {dockSlot}
              </div>
            )}

            {cursorSlot && (
              <div style={{ position: "absolute", inset: 0, pointerEvents: "none", zIndex: 50 }}>
                {cursorSlot}
              </div>
            )}

            <div
              style={{
                position: "absolute",
                inset: 0,
                background: "linear-gradient(125deg, rgba(255, 255, 255, 0.04) 0%, transparent 32%)",
                pointerEvents: "none",
                zIndex: 60,
              }}
            />
          </div>
        </div>

        <div
          style={{
            width: outerWidth,
            height: deckHeight,
            borderRadius: "2px 2px 12px 12px",
            background: "linear-gradient(180deg, #2b303a 0%, #1c2028 45%, #111319 100%)",
            borderTop: "1px solid rgba(255, 255, 255, 0.22)",
            borderBottom: "1px solid rgba(0, 0, 0, 0.85)",
            boxShadow: "0 16px 36px rgba(0, 0, 0, 0.78)",
            display: "flex",
            justifyContent: "center",
          }}
        >
          <div
            style={{
              width: 118,
              height: 5,
              borderRadius: "0 0 6px 6px",
              backgroundColor: "#0e1116",
              borderBottom: "1px solid rgba(255, 255, 255, 0.12)",
            }}
          />
        </div>
      </div>
    </div>
  );
};
