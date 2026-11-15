export interface Monitor {
  name: string | null;
  size: { width: number; height: number };
  position: { x: number; y: number };
  scaleFactor: number;
}

const noopWindow = {
  label: "main",
  hide: async () => undefined,
  show: async () => undefined,
  close: async () => undefined,
  destroy: async () => undefined,
  minimize: async () => undefined,
  isMaximized: async () => false,
  toggleMaximize: async () => undefined,
  setSize: async () => undefined,
  setPosition: async () => undefined,
  setFocus: async () => undefined,
  onFocusChanged: async (cb?: (event: unknown) => void) => {
    void cb;
    return () => undefined;
  },
  onResized: async (cb?: () => void) => {
    void cb;
    return () => undefined;
  },
  onMoved: async (cb?: () => void) => {
    void cb;
    return () => undefined;
  },
  isVisible: async () => true,
  scaleFactor: async () => 1,
};

export function getCurrentWindow() {
  return noopWindow;
}

export function getCurrentWebview() {
  return noopWindow;
}

export async function availableMonitors(): Promise<Monitor[]> {
  return [
    {
      name: "DISPLAY1",
      size: { width: 1920, height: 1080 },
      position: { x: 0, y: 0 },
      scaleFactor: 1,
    },
    {
      name: "DISPLAY2",
      size: { width: 2560, height: 1440 },
      position: { x: 1920, y: 0 },
      scaleFactor: 1,
    },
  ];
}

export async function primaryMonitor(): Promise<Monitor | null> {
  const list = await availableMonitors();
  return list[0] ?? null;
}
