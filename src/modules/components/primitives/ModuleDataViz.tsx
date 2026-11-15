import React from "react";

interface ModuleSparklineSvgProps {
  values: number[];
  width?: number;
  height?: number;
  min?: number;
  max?: number;
  strokeColor?: string;
}

/** Minimal 1.5px vector sparkline with no axes, gridlines, or legends. */
export const ModuleSparklineSvg: React.FC<ModuleSparklineSvgProps> = ({
  values,
  width = 28,
  height = 16,
  min = 0,
  max = 100,
  strokeColor = "var(--mod-status-ok)",
}) => {
  const safeValues = values.length >= 2 ? values : [min, ...(values.length ? values : [min])];
  const span = Math.max(1, max - min);
  const padY = 2;
  const innerH = Math.max(2, height - padY * 2);

  const points = safeValues
    .map((val, idx) => {
      const x = (idx / (safeValues.length - 1)) * width;
      const ratio = Math.max(0, Math.min(1, (val - min) / span));
      const y = padY + (1 - ratio) * innerH;
      return `${x.toFixed(1)},${y.toFixed(1)}`;
    })
    .join(" ");

  return (
    <svg
      width={width}
      height={height}
      viewBox={`0 0 ${width} ${height}`}
      className="shrink-0 overflow-visible"
      aria-hidden="true"
    >
      <polyline
        fill="none"
        stroke={strokeColor}
        strokeWidth="1.5"
        strokeLinecap="round"
        strokeLinejoin="round"
        points={points}
      />
    </svg>
  );
};

interface ModuleProgressEdgeProps {
  percent: number;
  color?: string;
}

/** 1.5px bottom hairline progress indicator inside media or timed full capsules. */
export const ModuleProgressEdge: React.FC<ModuleProgressEdgeProps> = ({
  percent,
  color = "var(--mod-accent-ink)",
}) => {
  const clamped = Math.max(0, Math.min(100, percent));
  return (
    <span
      aria-hidden="true"
      className="pointer-events-none absolute left-2.5 right-2.5 bottom-0 h-[1.5px] rounded-full overflow-hidden"
      style={{ backgroundColor: "var(--mod-chip-bg)" }}
    >
      <span
        className="block h-full transition-[width] ease-out"
        style={{
          width: `${clamped}%`,
          backgroundColor: color,
          transitionDuration: "var(--mod-dur-value)",
          transitionTimingFunction: "var(--mod-ease-out)",
        }}
      />
    </span>
  );
};
