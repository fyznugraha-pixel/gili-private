import { SfxCue } from "../audio/SoundtrackLayer";

export const V5_EXTENDED_SFX_CUES: readonly SfxCue[] = [
  { id: "hook-drop", file: "audio/sfx-bass-drop.wav", frame: 108, volume: 0.78 },
  { id: "hook-notch-pop", file: "audio/sfx-spring-pop.wav", frame: 122, volume: 0.56 },

  { id: "s02-hover-tick", file: "audio/sfx-hover-tick.wav", frame: 262, volume: 0.72 },
  { id: "s02-expand-pop", file: "audio/sfx-spring-pop.wav", frame: 304, volume: 0.8 },
  { id: "s02-dnd-click", file: "audio/sfx-tile-click.wav", frame: 385, volume: 0.76 },
  { id: "s02-hotspot-click", file: "audio/sfx-tile-click.wav", frame: 460, volume: 0.76 },

  { id: "s03-media-tab", file: "audio/sfx-tile-click.wav", frame: 750, volume: 0.74 },
  { id: "s03-miniplayer-pop", file: "audio/sfx-spring-pop.wav", frame: 942, volume: 0.78 },

  { id: "s04-shelf-drop", file: "audio/sfx-dock-snap.wav", frame: 1172, volume: 0.82 },
  { id: "s04-qr-open", file: "audio/sfx-spring-pop.wav", frame: 1255, volume: 0.76 },
  { id: "s04-transfer-done", file: "audio/sfx-tile-click.wav", frame: 1425, volume: 0.76 },

  { id: "s05-water-pop", file: "audio/sfx-spring-pop.wav", frame: 1538, volume: 0.72 },
  { id: "s05-water-drink", file: "audio/sfx-tile-click.wav", frame: 1585, volume: 0.7 },
  { id: "s05-todo-open", file: "audio/sfx-spring-pop.wav", frame: 1625, volume: 0.78 },
  { id: "s05-todo-nlp", file: "audio/sfx-hover-tick.wav", frame: 1715, volume: 0.68 },
  { id: "s05-todo-save", file: "audio/sfx-tile-click.wav", frame: 1794, volume: 0.78 },
  { id: "s05-todo-check", file: "audio/sfx-tile-click.wav", frame: 1856, volume: 0.74 },

  { id: "s06-note-open", file: "audio/sfx-spring-pop.wav", frame: 1926, volume: 0.74 },
  { id: "s06-note-color", file: "audio/sfx-hover-tick.wav", frame: 2072, volume: 0.7 },
  { id: "s06-note-pin", file: "audio/sfx-tile-click.wav", frame: 2104, volume: 0.74 },
  { id: "s06-note-save", file: "audio/sfx-dock-snap.wav", frame: 2132, volume: 0.78 },
  { id: "s06-note-board", file: "audio/sfx-spring-pop.wav", frame: 2158, volume: 0.76 },

  { id: "s07-ai-open", file: "audio/sfx-spring-pop.wav", frame: 2286, volume: 0.78 },
  { id: "s07-ai-send", file: "audio/sfx-tile-click.wav", frame: 2412, volume: 0.76 },
  { id: "s07-ai-action", file: "audio/sfx-dock-snap.wav", frame: 2532, volume: 0.8 },
  { id: "s07-ai-panel", file: "audio/sfx-spring-pop.wav", frame: 2585, volume: 0.78 },

  { id: "s08-pomodoro", file: "audio/sfx-spring-pop.wav", frame: 2736, volume: 0.76 },
  { id: "s08-clipboard", file: "audio/sfx-tile-click.wav", frame: 2915, volume: 0.74 },
  { id: "s08-clip-pin", file: "audio/sfx-hover-tick.wav", frame: 3065, volume: 0.7 },
  { id: "s08-prayer", file: "audio/sfx-tile-click.wav", frame: 3115, volume: 0.74 },
  { id: "s08-pullout", file: "audio/sfx-sweep-whoosh.wav", frame: 3265, volume: 0.7 },

  { id: "s09-settings-open", file: "audio/sfx-spring-pop.wav", frame: 3308, volume: 0.78 },
  { id: "s09-shape-island", file: "audio/sfx-tile-click.wav", frame: 3362, volume: 0.74 },
  { id: "s09-liquid-glass", file: "audio/sfx-tile-click.wav", frame: 3422, volume: 0.76 },
  { id: "s09-tabs-sec", file: "audio/sfx-hover-tick.wav", frame: 3522, volume: 0.7 },
  { id: "s09-tab-switch", file: "audio/sfx-tile-click.wav", frame: 3592, volume: 0.74 },
  { id: "s09-idle-sec", file: "audio/sfx-hover-tick.wav", frame: 3668, volume: 0.68 },
  { id: "s09-general-sec", file: "audio/sfx-tile-click.wav", frame: 3798, volume: 0.72 },
  { id: "s09-shortcuts-sec", file: "audio/sfx-hover-tick.wav", frame: 3910, volume: 0.7 },
  { id: "s09-navbar-sec", file: "audio/sfx-tile-click.wav", frame: 4010, volume: 0.74 },
  { id: "s09-sweep-dock", file: "audio/sfx-sweep-whoosh.wav", frame: 4100, volume: 0.72 },

  { id: "s10-dock-float", file: "audio/sfx-dock-snap.wav", frame: 4225, volume: 0.82 },
  { id: "s10-dock-autofit", file: "audio/sfx-tile-click.wav", frame: 4270, volume: 0.74 },
  { id: "s10-dock-liquid", file: "audio/sfx-tile-click.wav", frame: 4350, volume: 0.76 },
  { id: "s10-dock-resolve", file: "audio/sfx-spring-pop.wav", frame: 4450, volume: 0.68 },

  { id: "s11-tab-sistem", file: "audio/sfx-tile-click.wav", frame: 4655, volume: 0.74 },
  { id: "s11-tab-produktif", file: "audio/sfx-tile-click.wav", frame: 4730, volume: 0.74 },
  { id: "s11-dock-snap", file: "audio/sfx-dock-snap.wav", frame: 4810, volume: 0.82 },

  { id: "s12-flyout-start", file: "audio/sfx-tile-click.wav", frame: 4984, volume: 0.72 },
  { id: "s12-flyout-search", file: "audio/sfx-hover-tick.wav", frame: 5054, volume: 0.68 },
  { id: "s12-flyout-quick", file: "audio/sfx-tile-click.wav", frame: 5124, volume: 0.72 },
  { id: "s12-flyout-volume", file: "audio/sfx-hover-tick.wav", frame: 5194, volume: 0.68 },
  { id: "s12-flyout-cal", file: "audio/sfx-tile-click.wav", frame: 5264, volume: 0.72 },
  { id: "s12-flyout-tray", file: "audio/sfx-hover-tick.wav", frame: 5334, volume: 0.68 },

  { id: "s13-liquid-card", file: "audio/sfx-tile-click.wav", frame: 5448, volume: 0.76 },
  { id: "s13-finale-pop", file: "audio/sfx-spring-pop.wav", frame: 5576, volume: 0.8 },
];
