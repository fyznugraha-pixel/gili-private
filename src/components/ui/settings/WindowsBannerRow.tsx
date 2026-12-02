import React, { useEffect, useState } from "react";
import { invoke } from "@tauri-apps/api/core";
import { BellOff } from "lucide-react";
import { SettingRow } from "./SettingRow";
import { IosSwitch } from "../../ios/IosSwitch";
import { t, getLanguage } from "../../../services/i18n";

interface WindowsBannerRowProps {
  isLightMode?: boolean;
}

export const WindowsBannerRow: React.FC<WindowsBannerRowProps> = ({ isLightMode }) => {
  const light =
    isLightMode ??
    (typeof document !== "undefined" &&
      document.documentElement.classList.contains("light"));
  const [isHidden, setIsHidden] = useState(false);
  const [accessWarning, setAccessWarning] = useState(false);

  useEffect(() => {
    invoke<boolean>("get_windows_banners_hidden").then(setIsHidden).catch(() => {});
  }, []);

  const handleToggleWindowsBanners = async () => {
    const next = !isHidden;
    try {
      await invoke("set_windows_banners_hidden", { hidden: next });
      setIsHidden(next);
      if (next) {
        const granted = await invoke<boolean>("request_notification_access").catch(() => false);
        setAccessWarning(!granted);
      } else {
        setAccessWarning(false);
      }
    } catch (err) {
      console.error("Failed to toggle Windows notification banners", err);
    }
  };

  return (
    <div className="flex flex-col">
      <SettingRow
        isLightMode={light}
        icon={<BellOff size={18} />}
        iconBgClass={light ? "bg-[#ff453a]/[0.12]" : "bg-[#2e1616]"}
        iconColorClass="text-[#ff453a]"
        title={t("settings_hide_windows_banner")}
        subtitle={t("settings_hide_windows_banner_desc")}
        control={
          <IosSwitch
            checked={isHidden}
            onChange={handleToggleWindowsBanners}
            activeColor="blue"
          />
        }
      />
      {accessWarning && (
        <p
          role="status"
          className={`px-4 pb-2.5 -mt-1 text-[11px] leading-snug ${
            light ? "text-amber-700" : "text-amber-400"
          }`}
        >
          {getLanguage() === "id"
            ? "Akses notifikasi Windows tidak bisa diaktifkan otomatis. Pastikan notifikasi aktif di Pengaturan Windows > Sistem > Notifikasi."
            : "Windows notification access could not be enabled automatically. Check Windows Settings > System > Notifications."}
        </p>
      )}
    </div>
  );
};
