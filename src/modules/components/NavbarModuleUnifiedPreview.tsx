import React from "react";
import rawCatalog from "../modules.catalog.json";
import { useTaskbarLang } from "../../services/taskbarI18n";
import { IosFancyModulePreview } from "./IosFancyModulePreview";

export interface CatalogModuleItem {
  index: number;
  id: string;
  name: string;
  description: string;
  category: "Produktif" | "Sistem" | "Media & estetika" | "Gaya hidup";
  categoryColor: string;
  previewHtml: string;
  tileHtml: string;
  pillHtml: string;
}

export const MODULE_CATALOG: CatalogModuleItem[] = rawCatalog as CatalogModuleItem[];

import { MODULE_ID_ALIASES } from "../moduleAliases";
export { MODULE_ID_ALIASES };

export function getCatalogModule(id: string): CatalogModuleItem | undefined {
  const canonical = MODULE_ID_ALIASES[id] || id;
  return MODULE_CATALOG.find((m) => m.id === canonical || m.id === id);
}

export type ModulePreviewVariant = "full" | "compact" | "pill";

interface NavbarModuleUnifiedPreviewProps {
  moduleId: string;
  variant?: ModulePreviewVariant;
  isVertical?: boolean;
  className?: string;
  style?: React.CSSProperties;
  onClick?: () => void;
}

export const NavbarModuleUnifiedPreview: React.FC<NavbarModuleUnifiedPreviewProps> =
  React.memo(
    ({
      moduleId,
      variant = "full",
      isVertical = false,
      className = "",
      style,
      onClick,
    }) => {
      const lang = useTaskbarLang();

      return (
        <IosFancyModulePreview
          moduleId={moduleId}
          variant={variant}
          isVertical={isVertical}
          lang={lang}
          className={`gili-mod-unified ${className}`.trim()}
          style={style}
          onClick={onClick}
        />
      );
    }
  );
