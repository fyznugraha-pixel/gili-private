import { useCallback, useEffect, useState } from "react";
import {
  TemperatureUnit,
  getSystemTemperatureUnit,
  getTemperatureUnit,
  setSystemTemperatureUnit,
  setTemperatureUnit,
  subscribeSystemTemperatureUnit,
  subscribeTemperatureUnit,
} from "../utils/temperatureUnit";

export function useTemperatureUnit(): [
  TemperatureUnit,
  (unit: TemperatureUnit) => void
] {
  const [unit, setUnitState] = useState<TemperatureUnit>(() =>
    getTemperatureUnit()
  );

  useEffect(() => {
    setUnitState(getTemperatureUnit());
    return subscribeTemperatureUnit((nextUnit) => {
      setUnitState(nextUnit);
    });
  }, []);

  const updateUnit = useCallback((nextUnit: TemperatureUnit) => {
    setTemperatureUnit(nextUnit);
    setUnitState(nextUnit);
  }, []);

  return [unit, updateUnit];
}

export function useSystemTemperatureUnit(): [
  TemperatureUnit,
  (unit: TemperatureUnit) => void
] {
  const [unit, setUnitState] = useState<TemperatureUnit>(() =>
    getSystemTemperatureUnit()
  );

  useEffect(() => {
    setUnitState(getSystemTemperatureUnit());
    return subscribeSystemTemperatureUnit((nextUnit) => {
      setUnitState(nextUnit);
    });
  }, []);

  const updateUnit = useCallback((nextUnit: TemperatureUnit) => {
    setSystemTemperatureUnit(nextUnit);
    setUnitState(nextUnit);
  }, []);

  return [unit, updateUnit];
}
