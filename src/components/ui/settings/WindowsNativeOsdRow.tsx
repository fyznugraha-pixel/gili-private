import React, { useEffect, useState } from "react";
import { invoke } from "@tauri-apps/api/core";
import { load } from "@tauri-apps/plugin-store";
import { EyeOff } from "lucide-react";
import { SettingRow } from "./SettingRow";
import { IosSwitch } from "../../ios/IosSwitch";
import { t } from "../../../services/i18n";

interface WindowsNativeOsdRowProps {
  isLightMode?: boolean;
}

export const WindowsNativeOsdRow: React.FC<WindowsNativeOsdRowProps> = ({ isLightMode }) => {
  const light =
    isLightMode ??
    (typeof document !== "undefined" &&
      document.documentElement.classList.contains("light"));
  const [isHidden, setIsHidden] = useState<boolean>(() => {
    try {
      return localStorage.getItem("island_hide_native_osd") === "true";
    } catch {
      return false;
    }
  });

  useEffect(() => {
    invoke<boolean>("get_native_osd_hidden")
      .then((val) => {
        if (typeof val === "boolean") setIsHidden(val);
      })
      .catch(() => {});
  }, []);

  const handleToggle = async () => {
    const next = !isHidden;
    setIsHidden(next);
    try {
      localStorage.setItem("island_hide_native_osd", String(next));
    } catch {}
    try {
      await invoke("set_native_osd_hidden", { hidden: next });
      const store = await load("settings.json", { autoSave: false });
      await store.set("opt_hide_native_osd", next);
      await store.save();
      await invoke("broadcast_settings_sync", {
        payload: { type: "setting_key", key: "opt_hide_native_osd", value: next },
      });
    } catch (err) {
      console.error("Failed to toggle Windows native OSD suppression", err);
    }
  };

  return (
    <SettingRow
      isLightMode={light}
      icon={<EyeOff size={18} />}
      iconBgClass={light ? "bg-[#0a84ff]/[0.12]" : "bg-[#152238]"}
      iconColorClass="text-[#0a84ff]"
      title={t("settings_hide_native_osd")}
      subtitle={t("settings_hide_native_osd_desc")}
      control={
        <IosSwitch
          checked={isHidden}
          onChange={handleToggle}
          activeColor="blue"
        />
      }
    />
  );
};
