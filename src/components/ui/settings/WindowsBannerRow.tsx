import React, { useEffect, useState } from "react";
import { invoke } from "@tauri-apps/api/core";
import { AlertTriangle, BellOff } from "lucide-react";
import { SettingRow } from "./SettingRow";
import { IosSwitch } from "../../ios/IosSwitch";
import { t } from "../../../services/i18n";

export const WindowsBannerRow: React.FC = () => {
  const [isHidden, setIsHidden] = useState(false);

  useEffect(() => {
    invoke<boolean>("get_windows_banners_hidden")
      .then((val) => {
        setIsHidden(Boolean(val));
      })
      .catch(() => {});
  }, []);

  const handleToggleWindowsBanners = async () => {
    const next = !isHidden;
    try {
      await invoke("set_windows_banners_hidden", { hidden: next });
      setIsHidden(next);
      window.dispatchEvent(
        new CustomEvent("windows-banners-hidden-changed", { detail: next })
      );
    } catch (err) {
      console.error("Failed to toggle Windows notification banners", err);
    }
  };

  return (
    <div className="flex flex-col">
      <SettingRow
        icon={<BellOff size={18} />}
        iconBgClass="bg-[#2e1616]"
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
      {isHidden && (
        <div className="mx-3 mb-2 mt-0.5 flex items-start gap-2 rounded-[11px] bg-amber-500/10 border border-amber-500/25 px-3 py-2 text-[11px] text-amber-300 leading-snug">
          <AlertTriangle size={14} className="shrink-0 mt-0.5 text-amber-400" />
          <span>
            Peringatan: Menyembunyikan banner Windows membuat klik notifikasi chat menjadi lebih lambat karena Strategi 1 (Toast Aktif) tidak bisa dipakai.
          </span>
        </div>
      )}
    </div>
  );
};
