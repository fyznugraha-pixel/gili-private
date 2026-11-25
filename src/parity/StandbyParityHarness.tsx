import React from "react";
import { StandbyHudChrome } from "../components/standby/StandbyHudChrome";
import { resolveStandbyPalette } from "../components/standby/standbyTheme";
import { StandbyClockFaceView } from "../components/standby/views/StandbyClockFaceView";
import { StandbyMediaView } from "../components/standby/views/StandbyMediaView";
import { StandbyWeatherBoardView } from "../components/standby/views/StandbyWeatherBoardView";
import { StandbyWidgetStack } from "../components/standby/views/StandbyWidgetStack";
import { StandbyAnalogClockWidget } from "../components/standby/widgets/StandbyAnalogClockWidget";
import { StandbyCalendarWidget } from "../components/standby/widgets/StandbyCalendarWidget";
import { StandbyDigitalClockWidget } from "../components/standby/widgets/StandbyDigitalClockWidget";
import { StandbyFocusTodoWidget } from "../components/standby/widgets/StandbyFocusTodoWidget";
import { StandbyHydrationMetricsWidget } from "../components/standby/widgets/StandbyHydrationMetricsWidget";
import { StandbyMediaWidget } from "../components/standby/widgets/StandbyMediaWidget";
import { StandbyWeatherPrayerWidget } from "../components/standby/widgets/StandbyWeatherPrayerWidget";
import { setLanguage } from "../services/i18n";
import type { LyricsPayload, MediaPayload } from "../services/mediaLyricsStore";
import type { PrayerId, PrayerScheduleData } from "../services/prayerService";
import type { SystemMetrics } from "../services/systemMetricsService";
import type { TodoItem } from "../services/todoUtils";
import { DEFAULT_WATER_SETTINGS, WATER_STORAGE_KEY } from "../services/waterService";
import type { WeatherData } from "../services/weatherService";

// Frozen deterministic fixture matching crates/gili-standby/src/model.rs::parity_fixture 1:1
const FIXED_NOW = new Date(2026, 10, 23, 9, 41, 30);

const FIXED_BATTERY = { percent: 92, is_charging: true };

const FIXED_WEATHER: WeatherData = {
  temp: "24°",
  code: 2,
  locationName: "Jakarta",
  source: "custom",
};

const FIXED_MEDIA: MediaPayload = {
  title: "Morning Horizon",
  artist: "Nova Pulse",
  album: "Clear Skies",
  thumbnail: null,
  is_playing: true,
  duration: 198,
  position: 42,
  playback_type: 1,
  app_id: "GiliAudio",
  is_browser: false,
};

const FIXED_LYRICS: LyricsPayload = {
  artist: "Nova Pulse",
  title: "Morning Horizon",
  state: "synced",
  synced: true,
  lines: [
    { time: 36, text: "Sunlight breaks across the quiet glass" },
    { time: 41, text: "Every window clears into the blue" },
    { time: 46, text: "One clean rhythm carrying the day" },
    { time: 51, text: "Nothing left to slow the morning down" },
  ],
  plain_lyrics: null,
  provider: "lrclib",
  provider_name: "LRCLIB",
  offset: 0,
};

const FIXED_TODOS: TodoItem[] = [
  { id: "1", text: "Review native parity", completed: false, createdAt: 1 },
  { id: "2", text: "Tune typography", completed: false, createdAt: 2 },
  { id: "3", text: "Verify clock face", completed: false, createdAt: 3 },
  { id: "4", text: "Ship StandBy engine", completed: true, createdAt: 4 },
];

const FIXED_PRAYER_SCHEDULE: PrayerScheduleData = {
  dateKey: "2026-11-23",
  locationName: "Jakarta",
  latitude: -6.2088,
  longitude: 106.8456,
  hijriDate: "13 Jumada II 1448",
  calculationMethod: 20,
  timings: {
    Imsak: "04:00",
    Fajr: "04:10",
    Sunrise: "05:28",
    Dhuhr: "11:45",
    Asr: "15:08",
    Maghrib: "17:56",
    Isha: "19:10",
  },
  source: "calculated",
};

const FIXED_COMPLETED_PRAYERS: PrayerId[] = ["Fajr"];

const FIXED_SYSTEM_METRICS: SystemMetrics = {
  cpu_usage: 34,
  cpu_speed_ghz: 3.8,
  cpu_temp_c: 52,
  cpu_cores: [30, 38, 34, 34],
  process_count: 142,
  top_process: "gili.exe",
  top_process_cpu: 1.2,
  gpu_usage: 12,
  gpu_temp_c: 44,
  gpu_vram_gb: 2.1,
  mem_used_gb: 9.8,
  mem_total_gb: 16,
  mem_usage: 61,
  wifi_down_mbps: 12.4,
  wifi_up_mbps: 2.1,
  wifi_usage: 5,
};

const noop = () => {};

function seedParityStorage() {
  setLanguage("en");
  try {
    const fixedNoon = new Date(2026, 10, 23, 12, 0, 0);
    const today = new Date();
    const todayNoon = new Date(today.getFullYear(), today.getMonth(), today.getDate(), 12, 0, 0);
    const sameDay =
      todayNoon.getFullYear() === fixedNoon.getFullYear() &&
      todayNoon.getMonth() === fixedNoon.getMonth() &&
      todayNoon.getDate() === fixedNoon.getDate();

    const records = [
      { id: "parity_fixed", timestamp: fixedNoon.getTime(), amountMl: 1250 },
      ...(sameDay ? [] : [{ id: "parity_today", timestamp: todayNoon.getTime(), amountMl: 1250 }]),
    ];

    localStorage.setItem(
      WATER_STORAGE_KEY,
      JSON.stringify({
        records,
        settings: {
          ...DEFAULT_WATER_SETTINGS,
          dailyTargetMl: 2000,
          defaultCupMl: 250,
          dayStartHour: 3,
        },
        snoozedUntil: null,
        bestStreakDays: 0,
        lastDrinkTimestamp: records[0].timestamp,
        lastUndoneRecord: null,
        celebratedMilestones: [],
        frozenDateKeys: [],
      }),
    );
  } catch {}
}

export const StandbyParityHarness: React.FC<{ target: string }> = ({ target }) => {
  seedParityStorage();

  const dayPal = resolveStandbyPalette(false, "#f5f5f7");
  const nightPal = resolveStandbyPalette(true, "#f5f5f7");

  const cardStyle = (pal: ReturnType<typeof resolveStandbyPalette>): React.CSSProperties => ({
    background: pal.cardBg,
    border: `1px solid ${pal.cardBorder}`,
    borderRadius: 28,
  });

  if (target === "standby-analog" || target === "standby-analog-night") {
    const pal = target === "standby-analog-night" ? nightPal : dayPal;
    return (
      <div className="w-screen h-screen bg-black flex items-center justify-center overflow-hidden">
        <StandbyAnalogClockWidget
          now={FIXED_NOW}
          palette={pal}
          showSeconds={true}
          reducedMotion={false}
          language="en"
          fillHeight={true}
        />
      </div>
    );
  }

  if (
    target === "standby-clock-bold" ||
    target === "standby-clock-analog" ||
    target === "standby-clock-serif-night"
  ) {
    const isNight = target === "standby-clock-serif-night";
    const style =
      target === "standby-clock-analog"
        ? "analog_rail"
        : target === "standby-clock-serif-night"
        ? "editorial_serif"
        : "bold_duo";
    const pal = isNight ? nightPal : dayPal;
    return (
      <div className="w-screen h-screen bg-black flex items-center justify-center overflow-hidden">
        <StandbyClockFaceView
          now={FIXED_NOW}
          style={style}
          palette={pal}
          use24h={true}
          showSeconds={true}
          reducedMotion={false}
          deepEcoActive={false}
          language="en"
          battery={FIXED_BATTERY}
          weather={FIXED_WEATHER}
          media={FIXED_MEDIA}
          onSelectMediaScreen={noop}
          onCycleClockStyle={noop}
        />
      </div>
    );
  }

  if (target === "standby-calendar") {
    return (
      <div className="w-screen h-screen bg-black p-4 overflow-hidden">
        <div className="w-full h-full p-3 overflow-hidden" style={cardStyle(dayPal)}>
          <StandbyCalendarWidget
            now={FIXED_NOW}
            palette={dayPal}
            language="en"
            todos={FIXED_TODOS}
          />
        </div>
      </div>
    );
  }

  if (target === "standby-digital-widget") {
    return (
      <div className="w-screen h-screen bg-black p-4 overflow-hidden">
        <div className="w-full h-full p-3 overflow-hidden" style={cardStyle(dayPal)}>
          <StandbyDigitalClockWidget
            now={FIXED_NOW}
            palette={dayPal}
            use24h={true}
            showSeconds={true}
            reducedMotion={false}
            deepEcoActive={false}
            language="en"
            battery={FIXED_BATTERY}
          />
        </div>
      </div>
    );
  }

  if (target === "standby-weather-prayer") {
    return (
      <div className="w-screen h-screen bg-black p-4 overflow-hidden">
        <div className="w-full h-full p-3 overflow-hidden" style={cardStyle(dayPal)}>
          <StandbyWeatherPrayerWidget
            now={FIXED_NOW}
            palette={dayPal}
            language="en"
            weather={FIXED_WEATHER}
            weatherLoading={false}
            schedule={FIXED_PRAYER_SCHEDULE}
          />
        </div>
      </div>
    );
  }

  if (target === "standby-pomodoro" || target === "standby-todo") {
    return (
      <div className="w-screen h-screen bg-black p-4 overflow-hidden">
        <div className="w-full h-full p-3 overflow-hidden" style={cardStyle(dayPal)}>
          <StandbyFocusTodoWidget
            mode={target === "standby-pomodoro" ? "pomodoro" : "todo"}
            palette={dayPal}
            language="en"
            pomoMode="focus"
            remainingSec={1060}
            totalSec={1500}
            pomoRunning={true}
            onTogglePomo={noop}
            onResetPomo={noop}
            todos={FIXED_TODOS}
            onToggleTodo={noop}
          />
        </div>
      </div>
    );
  }

  if (target === "standby-hydration" || target === "standby-system") {
    return (
      <div className="w-screen h-screen bg-black p-4 overflow-hidden">
        <div className="w-full h-full p-3 overflow-hidden" style={cardStyle(dayPal)}>
          <StandbyHydrationMetricsWidget
            mode={target === "standby-hydration" ? "hydration" : "system"}
            palette={dayPal}
            language="en"
            metricsOverride={target === "standby-system" ? FIXED_SYSTEM_METRICS : undefined}
          />
        </div>
      </div>
    );
  }

  if (target === "standby-media-widget") {
    return (
      <div className="w-screen h-screen bg-black p-4 overflow-hidden">
        <div className="w-full h-full p-3 overflow-hidden" style={cardStyle(dayPal)}>
          <StandbyMediaWidget
            media={FIXED_MEDIA}
            lyrics={FIXED_LYRICS}
            livePosition={42}
            liveDuration={198}
            activeLyricIndex={1}
            onSeekLocal={noop}
            palette={dayPal}
            language="en"
            reducedMotion={true}
            deepEcoActive={false}
          />
        </div>
      </div>
    );
  }

  if (target === "standby-widget-stack") {
    return (
      <div className="w-screen h-screen bg-black flex items-center justify-center overflow-hidden">
        <StandbyWidgetStack
          now={FIXED_NOW}
          palette={dayPal}
          language="en"
          leftWidget="clock_analog"
          rightWidget="weather_prayer"
          onChangeLeft={noop}
          onChangeRight={noop}
          interactiveControlsVisible={true}
          use24h={true}
          showSeconds={true}
          reducedMotion={true}
          deepEcoActive={false}
          battery={FIXED_BATTERY}
          weather={FIXED_WEATHER}
          weatherLoading={false}
          schedule={FIXED_PRAYER_SCHEDULE}
          media={FIXED_MEDIA}
          lyrics={FIXED_LYRICS}
          livePosition={42}
          liveDuration={198}
          activeLyricIndex={1}
          onSeekLocal={noop}
          pomoMode="focus"
          remainingSec={1060}
          totalSec={1500}
          pomoRunning={true}
          onTogglePomo={noop}
          onResetPomo={noop}
          todos={FIXED_TODOS}
          onToggleTodo={noop}
        />
      </div>
    );
  }

  if (target === "standby-weather-board") {
    return (
      <div className="w-screen h-screen bg-black flex items-center justify-center overflow-hidden">
        <StandbyWeatherBoardView
          now={FIXED_NOW}
          palette={dayPal}
          language="en"
          weather={FIXED_WEATHER}
          weatherLoading={false}
          schedule={FIXED_PRAYER_SCHEDULE}
          completedPrayers={FIXED_COMPLETED_PRAYERS}
          todos={FIXED_TODOS}
          onTogglePrayer={noop}
        />
      </div>
    );
  }

  if (target === "standby-media-view") {
    return (
      <div className="w-screen h-screen bg-black overflow-hidden">
        <StandbyMediaView
          media={FIXED_MEDIA}
          lyrics={FIXED_LYRICS}
          livePosition={42}
          liveDuration={198}
          activeLyricIndex={1}
          onSeekLocal={noop}
          palette={dayPal}
          language="en"
          reducedMotion={true}
          deepEcoActive={false}
        />
      </div>
    );
  }

  if (target === "standby-overlay-widgets" || target === "standby-overlay-clock") {
    const screen = target === "standby-overlay-clock" ? "clock" : "widgets";
    return (
      <main className="relative w-screen h-screen bg-black overflow-hidden select-none">
        <StandbyHudChrome
          language="en"
          palette={dayPal}
          activeScreen={screen}
          launchContext={{
            trigger: "manual",
            close_on_activity: false,
            monitor_id: null,
            is_secondary_monitor: false,
          }}
          nightActive={false}
          deepEcoActive={false}
          hudVisible={true}
          hudPhaseHidden={false}
          onSelectScreen={noop}
          onToggleNight={noop}
          onOpenSettings={noop}
          onDismiss={noop}
        />
        <div className="absolute inset-0 w-full h-full flex items-center justify-center">
          {screen === "widgets" ? (
            <StandbyWidgetStack
              now={FIXED_NOW}
              palette={dayPal}
              language="en"
              leftWidget="clock_analog"
              rightWidget="weather_prayer"
              onChangeLeft={noop}
              onChangeRight={noop}
              interactiveControlsVisible={true}
              use24h={true}
              showSeconds={true}
              reducedMotion={true}
              deepEcoActive={false}
              battery={FIXED_BATTERY}
              weather={FIXED_WEATHER}
              weatherLoading={false}
              schedule={FIXED_PRAYER_SCHEDULE}
              media={FIXED_MEDIA}
              lyrics={FIXED_LYRICS}
              livePosition={42}
              liveDuration={198}
              activeLyricIndex={1}
              onSeekLocal={noop}
              pomoMode="focus"
              remainingSec={1060}
              totalSec={1500}
              pomoRunning={true}
              onTogglePomo={noop}
              onResetPomo={noop}
              todos={FIXED_TODOS}
              onToggleTodo={noop}
            />
          ) : (
            <StandbyClockFaceView
              now={FIXED_NOW}
              style="bold_duo"
              palette={dayPal}
              use24h={true}
              showSeconds={true}
              reducedMotion={true}
              deepEcoActive={false}
              language="en"
              battery={FIXED_BATTERY}
              weather={FIXED_WEATHER}
              media={FIXED_MEDIA}
              onSelectMediaScreen={noop}
              onCycleClockStyle={noop}
            />
          )}
        </div>
      </main>
    );
  }

  return (
    <div className="w-screen h-screen bg-black text-white flex items-center justify-center">
      Unknown parity target: {target}
    </div>
  );
};
