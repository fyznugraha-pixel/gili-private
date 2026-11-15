import { NEUTRAL_PINNED_APPS } from "./tauriMockData";

export interface WindowsPinnedAppItem {
  id: string;
  name: string;
  target_path: string;
  arguments: string;
  icon_type: string | null;
  icon_base64: string | null;
  lnk_path: string;
}

export function useWindowsPinnedApps(_enabled = true): {
  pinnedApps: WindowsPinnedAppItem[];
  isLoading: boolean;
} {
  void _enabled;
  return {
    pinnedApps: NEUTRAL_PINNED_APPS,
    isLoading: false,
  };
}
