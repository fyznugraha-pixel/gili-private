import React from "react";

export type ModuleStatusTone = "neutral" | "warn" | "err";

interface ModuleCapsuleButtonProps {
  variant: "compact" | "full";
  isVertical?: boolean;
  isActive?: boolean;
  isDisabled?: boolean;
  tone?: ModuleStatusTone;
  expanded?: boolean;
  label: string;
  onClick?: () => void;
  buttonRef?: React.RefObject<HTMLButtonElement | null>;
  className?: string;
  children: React.ReactNode;
}

/** Accessible native button shell shared by compact and full navbar modules. */
export const ModuleCapsuleButton: React.FC<ModuleCapsuleButtonProps> = ({
  variant,
  isVertical = false,
  isActive = false,
  isDisabled = false,
  tone = "neutral",
  expanded,
  label,
  onClick,
  buttonRef,
  className = "",
  children,
}) => {
  const modeClass =
    variant === "compact"
      ? `gili-mod-capsule--compact ${isVertical ? "gili-mod-capsule--vertical" : ""}`
      : "gili-mod-capsule--full";

  return (
    <button
      ref={buttonRef}
      type="button"
      onClick={onClick}
      disabled={isDisabled}
      aria-label={label}
      aria-expanded={expanded}
      data-active={isActive ? "true" : undefined}
      data-tone={tone !== "neutral" ? tone : undefined}
      className={`gili-mod-capsule ${modeClass} ${className}`.trim()}
    >
      {children}
    </button>
  );
};

interface ModuleSplitGroupProps {
  label: string;
  isActive?: boolean;
  isDisabled?: boolean;
  groupRef?: React.RefObject<HTMLDivElement | null>;
  className?: string;
  children: React.ReactNode;
}

/** Sibling-button group preventing nested interactive elements in split bar modules. */
export const ModuleSplitGroup: React.FC<ModuleSplitGroupProps> = ({
  label,
  isActive = false,
  isDisabled = false,
  groupRef,
  className = "",
  children,
}) => (
  <div
    ref={groupRef}
    role="group"
    aria-label={label}
    aria-disabled={isDisabled || undefined}
    data-active={isActive ? "true" : undefined}
    className={`gili-mod-split ${className}`.trim()}
  >
    {children}
  </div>
);

interface ModuleSplitMainButtonProps {
  label: string;
  expanded?: boolean;
  isDisabled?: boolean;
  onClick?: () => void;
  className?: string;
  children: React.ReactNode;
}

export const ModuleSplitMainButton: React.FC<ModuleSplitMainButtonProps> = ({
  label,
  expanded,
  isDisabled = false,
  onClick,
  className = "",
  children,
}) => (
  <button
    type="button"
    onClick={onClick}
    disabled={isDisabled}
    aria-label={label}
    aria-expanded={expanded}
    className={`gili-mod-split-main ${className}`.trim()}
  >
    {children}
  </button>
);

interface ModuleSplitIconButtonProps {
  label: string;
  pressed?: boolean;
  isDisabled?: boolean;
  onClick?: (e: React.MouseEvent<HTMLButtonElement>) => void;
  className?: string;
  children: React.ReactNode;
}

export const ModuleSplitIconButton: React.FC<ModuleSplitIconButtonProps> = ({
  label,
  pressed,
  isDisabled = false,
  onClick,
  className = "",
  children,
}) => (
  <button
    type="button"
    onClick={onClick}
    disabled={isDisabled}
    aria-label={label}
    aria-pressed={pressed}
    className={`gili-mod-split-ctrl ${className}`.trim()}
  >
    {children}
  </button>
);

interface ModuleSwitchProps {
  checked: boolean;
  label: string;
  isDisabled?: boolean;
  onToggle: (e: React.MouseEvent<HTMLButtonElement>) => void;
}

/** Calibrated accessible switch (30x18 px base) using dynamic system accent fill. */
export const ModuleSwitch: React.FC<ModuleSwitchProps> = ({
  checked,
  label,
  isDisabled = false,
  onToggle,
}) => (
  <button
    type="button"
    role="switch"
    aria-checked={checked}
    aria-label={label}
    disabled={isDisabled}
    onClick={onToggle}
    className="gili-mod-switch"
  >
    <span className="gili-mod-switch-thumb" aria-hidden="true" />
  </button>
);
