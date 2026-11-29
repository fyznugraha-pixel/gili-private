import React from "react";
import { Cpu, Thermometer } from "lucide-react";
import { SettingRow } from "./settings/SettingRow";
import { IosSegmentedControl } from "../ios/IosSegmentedControl";
import {
  useSystemTemperatureUnit,
  useTemperatureUnit,
} from "../../hooks/useTemperatureUnit";
import { TemperatureUnit } from "../../utils/temperatureUnit";
import { t } from "../../services/i18n";

export interface TemperatureUnitSettingProps {
  isLightMode?: boolean;
  compact?: boolean;
}

export const TemperatureUnitSetting: React.FC<TemperatureUnitSettingProps> = ({
  isLightMode = false,
  compact = false,
}) => {
  const [weatherUnit, setWeatherUnit] = useTemperatureUnit();
  const [systemUnit, setSystemUnit] = useSystemTemperatureUnit();

  const triggerWidgetSync = () => {
    import("../../services/desktopWidgetsService")
      .then((m) => m.syncFrontendWidgetMirror())
      .catch(() => {});
  };

  const handleWeatherChange = (val: string | number) => {
    setWeatherUnit(val as TemperatureUnit);
    triggerWidgetSync();
  };

  const handleSystemChange = (val: string | number) => {
    setSystemUnit(val as TemperatureUnit);
    triggerWidgetSync();
  };

  const options = [
    {
      value: "celsius",
      label: compact ? "°C" : "Celsius (°C)",
      tooltip: "Celsius (°C)",
    },
    {
      value: "fahrenheit",
      label: compact ? "°F" : "Fahrenheit (°F)",
      tooltip: "Fahrenheit (°F)",
    },
  ];

  return (
    <>
      <SettingRow
        isLightMode={isLightMode}
        icon={<Thermometer size={18} />}
        iconBgClass={isLightMode ? "bg-[#ff9f0a]/15" : "bg-[#2c2410]"}
        iconColorClass="text-[#ff9f0a]"
        title={t("settings_temperature_unit")}
        subtitle={t("settings_temperature_unit_desc")}
        control={
          <IosSegmentedControl
            value={weatherUnit}
            onChange={handleWeatherChange}
            options={options}
          />
        }
      />
      <SettingRow
        isLightMode={isLightMode}
        icon={<Cpu size={18} />}
        iconBgClass={isLightMode ? "bg-[#32ade6]/15" : "bg-[#112430]"}
        iconColorClass="text-[#32ade6]"
        title={t("settings_system_temperature_unit")}
        subtitle={t("settings_system_temperature_unit_desc")}
        control={
          <IosSegmentedControl
            value={systemUnit}
            onChange={handleSystemChange}
            options={options}
          />
        }
      />
    </>
  );
};
