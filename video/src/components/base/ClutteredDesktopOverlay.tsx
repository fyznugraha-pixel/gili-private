import React from "react";

interface ClutteredDesktopOverlayProps {
  opacity: number;
}

/** Simulates cluttered stacked desktop windows and a rigid Windows taskbar before Gili activates. */
export const ClutteredDesktopOverlay: React.FC<ClutteredDesktopOverlayProps> = ({ opacity }) => {
  if (opacity <= 0.01) return null;

  return (
    <div style={{ position: "absolute", inset: 0, opacity, pointerEvents: "none", zIndex: 18 }}>
      <div
        style={{
          position: "absolute",
          left: 88,
          top: 74,
          width: 470,
          height: 310,
          borderRadius: 10,
          backgroundColor: "#1b202c",
          border: "1px solid rgba(255, 255, 255, 0.14)",
          boxShadow: "0 18px 40px rgba(0, 0, 0, 0.5)",
          padding: 14,
        }}
      >
        <div style={{ height: 10, width: "38%", borderRadius: 4, backgroundColor: "rgba(255,255,255,0.22)" }} />
        <div style={{ marginTop: 18, height: 18, width: "86%", borderRadius: 6, backgroundColor: "rgba(255,255,255,0.09)" }} />
        <div style={{ marginTop: 10, height: 12, width: "70%", borderRadius: 6, backgroundColor: "rgba(255,255,255,0.06)" }} />
        <div style={{ marginTop: 18, height: 180, width: "100%", borderRadius: 8, backgroundColor: "rgba(15,23,42,0.72)" }} />
      </div>

      <div
        style={{
          position: "absolute",
          right: 76,
          top: 138,
          width: 500,
          height: 325,
          borderRadius: 10,
          backgroundColor: "#232836",
          border: "1px solid rgba(255, 255, 255, 0.18)",
          boxShadow: "0 22px 46px rgba(0, 0, 0, 0.6)",
          padding: 14,
        }}
      >
        <div style={{ display: "flex", justifyContent: "space-between", alignItems: "center" }}>
          <div style={{ height: 10, width: "44%", borderRadius: 4, backgroundColor: "rgba(255,255,255,0.28)" }} />
          <div style={{ display: "flex", gap: 8 }}>
            <div style={{ width: 10, height: 10, borderRadius: 2, backgroundColor: "rgba(255,255,255,0.2)" }} />
            <div style={{ width: 10, height: 10, borderRadius: 2, backgroundColor: "rgba(255,255,255,0.2)" }} />
          </div>
        </div>
        <div style={{ marginTop: 22, display: "grid", gridTemplateColumns: "1fr 1fr", gap: 12 }}>
          <div style={{ height: 112, borderRadius: 8, backgroundColor: "rgba(255,255,255,0.07)" }} />
          <div style={{ height: 112, borderRadius: 8, backgroundColor: "rgba(255,255,255,0.07)" }} />
          <div style={{ height: 112, borderRadius: 8, backgroundColor: "rgba(255,255,255,0.05)", gridColumn: "span 2" }} />
        </div>
      </div>

      <div
        style={{
          position: "absolute",
          left: 0,
          right: 0,
          bottom: 0,
          height: 44,
          backgroundColor: "#181a20",
          borderTop: "1px solid rgba(255, 255, 255, 0.14)",
          display: "flex",
          alignItems: "center",
          justifyContent: "space-between",
          padding: "0 20px",
        }}
      >
        <div style={{ display: "flex", alignItems: "center", gap: 10 }}>
          {[0, 1, 2, 3, 4, 5].map((i) => (
            <div
              key={i}
              style={{
                width: 24,
                height: 24,
                borderRadius: 4,
                backgroundColor: i === 0 ? "rgba(96, 165, 250, 0.35)" : "rgba(255, 255, 255, 0.14)",
              }}
            />
          ))}
        </div>
        <div style={{ width: 92, height: 12, borderRadius: 4, backgroundColor: "rgba(255, 255, 255, 0.18)" }} />
      </div>
    </div>
  );
};
