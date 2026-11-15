export type DownloadEvent =
  | { event: "Started"; data: { contentLength?: number } }
  | { event: "Progress"; data: { chunkLength: number } }
  | { event: "Finished" };

export type Update = {
  version: string;
  currentVersion: string;
  body?: string;
  downloadAndInstall: (onEvent?: (event: DownloadEvent) => void) => Promise<void>;
};

export async function getVersion(): Promise<string> {
  return "5.0.0";
}

export async function openUrl(url: string): Promise<void> {
  void url;
  return undefined;
}

export async function readText(): Promise<string> {
  return "";
}

export async function writeText(text: string): Promise<void> {
  void text;
  return undefined;
}

export async function enable(): Promise<void> {
  return undefined;
}

export async function disable(): Promise<void> {
  return undefined;
}

export async function isEnabled(): Promise<boolean> {
  return false;
}

export interface ShortcutCallbackEvent {
  state: "Pressed" | "Released";
  shortcut: string;
}

export async function register(
  shortcut: string | string[],
  handler: (event: ShortcutCallbackEvent) => void,
): Promise<void> {
  void shortcut;
  void handler;
  return undefined;
}

export async function unregister(shortcut: string | string[]): Promise<void> {
  void shortcut;
  return undefined;
}

export async function unregisterAll(): Promise<void> {
  return undefined;
}

export async function check(): Promise<Update | null> {
  return null;
}

export interface DragPayloadEvent {
  result?: string;
}

export async function startDrag(
  options: unknown,
  onEvent?: (payload: DragPayloadEvent) => void,
): Promise<void> {
  void options;
  void onEvent;
  return undefined;
}

export class LogicalSize {
  constructor(
    public width: number,
    public height: number,
  ) {}
}

export class LogicalPosition {
  constructor(
    public x: number,
    public y: number,
  ) {}
}

export class PhysicalSize {
  constructor(
    public width: number,
    public height: number,
  ) {}
}

export class PhysicalPosition {
  constructor(
    public x: number,
    public y: number,
  ) {}
}
