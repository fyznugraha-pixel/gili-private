import React from "react";

interface ModulePopoverButtonProps {
  variant?: "primary" | "secondary";
  disabled?: boolean;
  onClick?: (e: React.MouseEvent<HTMLButtonElement>) => void;
  className?: string;
  children: React.ReactNode;
}

export const ModulePopoverButton: React.FC<ModulePopoverButtonProps> = ({
  variant = "secondary",
  disabled = false,
  onClick,
  className = "",
  children,
}) => (
  <button
    type="button"
    disabled={disabled}
    onClick={onClick}
    className={`gili-mod-pop-btn ${
      variant === "primary" ? "gili-mod-pop-btn--primary" : "gili-mod-pop-btn--secondary"
    } ${className}`.trim()}
  >
    {children}
  </button>
);

interface ModulePopoverMeterProps {
  label: string;
  valueText: string;
  percent: number;
  toneColor?: string;
}

/** Flat metric meter row inside popovers without nested card borders. */
export const ModulePopoverMeter: React.FC<ModulePopoverMeterProps> = ({
  label,
  valueText,
  percent,
  toneColor = "var(--mod-accent-ink)",
}) => {
  const clamped = Math.max(0, Math.min(100, percent));
  return (
    <div className="flex flex-col gap-1.5 min-w-0">
      <div
        className="flex items-center justify-between gap-2 min-w-0"
        style={{ fontSize: "var(--mod-fs-sm)" }}
      >
        <span className="truncate min-w-0 flex-1" style={{ color: "var(--mod-text-muted)" }}>
          {label}
        </span>
        <span
          className="font-semibold tabular-nums shrink-0"
          style={{ color: toneColor }}
        >
          {valueText}
        </span>
      </div>
      <div
        className="w-full h-1 rounded-full overflow-hidden"
        style={{ backgroundColor: "var(--mod-chip-bg)" }}
      >
        <div
          className="h-full rounded-full transition-[width] ease-out"
          style={{
            width: `${clamped}%`,
            backgroundColor: toneColor,
            transitionDuration: "var(--mod-dur-value)",
            transitionTimingFunction: "var(--mod-ease-out)",
          }}
        />
      </div>
    </div>
  );
};
