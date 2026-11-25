import React from "react";
import { DropShelfPanel, type StashedFile } from "../components/ui/DropShelfPanel";
import { ClipboardPanel, type ClipboardItem } from "../components/ui/ClipboardPanel";
import { NotificationCenterPanel } from "../components/ui/NotificationCenterPanel";
import { AiChatPanel } from "../components/ui/aichat/AiChatPanel";
import { PanelFrame } from "../components/ui/PanelNavHeader";
import type { NotificationHistoryItem } from "../services/notificationHistoryService";

const FIXED_MS = new Date(2026, 10, 24, 9, 41, 0).getTime();

let utilityDateFrozen = false;
function ensureUtilityClock() {
  if (utilityDateFrozen || typeof window === "undefined") return;
  utilityDateFrozen = true;
  const RealDate = window.Date;
  class ParityDate extends RealDate {
    constructor(...args: any[]) {
      if (args.length === 0) {
        super(FIXED_MS);
      } else {
        super(...(args as [any]));
      }
    }
    static now() {
      return FIXED_MS;
    }
  }
  (window as any).Date = ParityDate;
}

const EXPANDED_TABS = [
  "media_expanded",
  "quick_control",
  "todo",
  "pomodoro",
  "drop_shelf",
  "sys_monitor",
  "clipboard",
  "mini_note",
];

const MOCK_CLIPBOARD: ClipboardItem[] = [
  {
    id: "cb1",
    type: "text",
    text: "https://github.com/gili-app/island/releases/tag/v5.3.0",
    timestamp: FIXED_MS - 2 * 60_000,
    pinned: true,
  },
  {
    id: "cb2",
    type: "text",
    text: "cargo test -p gili-core -p gili-native-gfx -p gili-notch --no-fail-fast",
    timestamp: FIXED_MS - 18 * 60_000,
    pinned: false,
  },
];

const MOCK_NOTIFS: NotificationHistoryItem[] = [
  {
    id: "nf1",
    appName: "Chrome",
    title: "Chrome · Design Team",
    body: "New mockup uploaded for Gili Native verification.",
    timestamp: new Date(2026, 10, 24, 9, 38, 0).getTime(),
    category: "message",
    read: false,
  },
  {
    id: "nf2",
    appName: "Discord",
    title: "Discord",
    body: "@faiz build passed on feat/native-migration",
    timestamp: new Date(2026, 10, 24, 9, 15, 0).getTime(),
    category: "message",
    read: false,
  },
  {
    id: "nf3",
    appName: "System",
    title: "System",
    body: "Battery reached 88% while charging.",
    timestamp: new Date(2026, 10, 24, 8, 40, 0).getTime(),
    category: "system",
    read: true,
  },
];

const TARGET_META: Record<
  string,
  { title: string; pageIndex: number; hideTitleBar?: boolean; isNotif?: boolean }
> = {
  "notch-tab-shelf": { title: "Drop Shelf", pageIndex: 4 },
  "notch-tab-clipboard": { title: "Clipboard", pageIndex: 6 },
  "notch-tab-notif": { title: "Notifications", pageIndex: 1, isNotif: true },
  "notch-tab-aichat": { title: "AI Chat", pageIndex: 3, hideTitleBar: true },
};

export const NotchUtilityParityView: React.FC<{ target: string; coverUrl: string }> = ({
  target,
  coverUrl,
}) => {
  ensureUtilityClock();
  const meta = TARGET_META[target] ?? { title: "Drop Shelf", pageIndex: 4 };
  const fixedDate = new Date(FIXED_MS);

  const mockShelfFiles: StashedFile[] = [
    {
      id: "sf1",
      name: "gili-roadmap.pdf",
      path: "C:/Users/faiz/Documents/gili-roadmap.pdf",
      ext: "pdf",
      addedAt: FIXED_MS - 60_000,
      sizeFormatted: "1.4 MB",
    },
    {
      id: "sf2",
      name: "notch-preview.png",
      path: "C:/Users/faiz/Pictures/notch-preview.png",
      ext: "png",
      addedAt: FIXED_MS - 120_000,
      sizeFormatted: "420 KB",
      thumbnail: coverUrl,
    },
    {
      id: "sf3",
      name: "release-assets.zip",
      path: "C:/Users/faiz/Downloads/release-assets.zip",
      ext: "zip",
      addedAt: FIXED_MS - 180_000,
      sizeFormatted: "18.2 MB",
    },
  ];

  return (
    <PanelFrame
      title={meta.title}
      hasPrev={meta.pageIndex > 0}
      hasNext={meta.pageIndex < EXPANDED_TABS.length - 1}
      onPrev={() => {}}
      onNext={() => {}}
      onToggleSettings={() => {}}
      isSettingsActive={false}
      onToggleNotifications={() => {}}
      isNotificationsActive={Boolean(meta.isNotif)}
      unreadNotificationsCount={3}
      totalPages={EXPANDED_TABS.length}
      currentPageIndex={meta.pageIndex}
      tabs={EXPANDED_TABS}
      optLanguage="en"
      hideTitleBar={meta.hideTitleBar}
      battery={{ percent: 88, is_charging: true }}
      time={fixedDate}
      weather={{ temp: "28°C", code: 0 }}
      camActive={false}
      micActive={false}
      isLightMode={false}
      themeMode="solid"
    >
      {target === "notch-tab-shelf" && (
        <DropShelfPanel
          files={mockShelfFiles}
          onRemoveFile={() => {}}
          onClearAll={() => {}}
          isLightMode={false}
        />
      )}

      {target === "notch-tab-clipboard" && (
        <ClipboardPanel
          items={MOCK_CLIPBOARD}
          onCopyItem={() => {}}
          onDeleteItem={() => {}}
          onTogglePinItem={() => {}}
          onClearAll={() => {}}
        />
      )}

      {target === "notch-tab-notif" && (
        <NotificationCenterPanel
          notifications={MOCK_NOTIFS}
          onUpdateNotifications={() => {}}
          isDndActive={false}
          isLightMode={false}
        />
      )}

      {target === "notch-tab-aichat" && (
        <AiChatPanel
          onPrevTab={() => {}}
          onNextTab={() => {}}
          hasNext={true}
          accentColor="#3882F6"
          optLanguage="en"
          handoff={{
            nonce: 1,
            messages: [
              {
                id: "u1",
                role: "user",
                content: "How does DirectComposition keep Gili Notch at 120fps?",
                timestamp: FIXED_MS - 30_000,
              },
              {
                id: "a1",
                role: "assistant",
                content:
                  "DirectComposition renders into a premultiplied Direct2D swap chain composited directly by the Windows DWM, eliminating WebView2 IPC and DOM reflows.",
                timestamp: FIXED_MS - 10_000,
                tokens: 42,
                provider: "gemini",
                modelId: "gemini-2.5-flash",
                modelName: "Gemini 2.5 Flash",
                tier: "T1",
                lengthMode: "normal",
              },
            ],
          }}
        />
      )}
    </PanelFrame>
  );
};
