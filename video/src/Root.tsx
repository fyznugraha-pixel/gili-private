import "./styles/giliVideo.css";
import React from "react";
import { Composition } from "remotion";
import { V0TestScene } from "./scenes/V0TestScene";
import { V3SystemTestScene } from "./scenes/V3SystemTestScene";
import { V4PioneerScene } from "./scenes/V4PioneerScene";
import { V5CutdownScene } from "./scenes/V5CutdownScene";
import { V5ExtendedScene } from "./scenes/V5ExtendedScene";

export const RemotionRoot: React.FC = () => {
  return (
    <>
      <Composition
        id="V0Test"
        component={V0TestScene}
        durationInFrames={180}
        fps={60}
        width={1920}
        height={1080}
        defaultProps={{
          headline: "Gili untuk Windows",
          subtitle: "Dari notch di atas layar hingga taskbar dock di bawah.",
        }}
      />

      <Composition
        id="V3SystemTest"
        component={V3SystemTestScene}
        durationInFrames={480}
        fps={60}
        width={1080}
        height={1920}
        defaultProps={{
          layout: "9x16",
          showSafeZoneDebug: false,
        }}
      />

      <Composition
        id="V3SystemTest16x9"
        component={V3SystemTestScene}
        durationInFrames={480}
        fps={60}
        width={1920}
        height={1080}
        defaultProps={{
          layout: "16x9",
          showSafeZoneDebug: false,
        }}
      />

      <Composition
        id="V4Pioneer"
        component={V4PioneerScene}
        durationInFrames={3600}
        fps={60}
        width={1080}
        height={1920}
        defaultProps={{
          layout: "9x16",
          withAudio: true,
        }}
      />

      <Composition
        id="V4Pioneer16x9"
        component={V4PioneerScene}
        durationInFrames={3600}
        fps={60}
        width={1920}
        height={1080}
        defaultProps={{
          layout: "16x9",
          withAudio: true,
        }}
      />

      <Composition
        id="V5Main9x16"
        component={V5ExtendedScene}
        durationInFrames={5760}
        fps={60}
        width={1080}
        height={1920}
        defaultProps={{
          layout: "9x16",
          withAudio: true,
        }}
      />

      <Composition
        id="V5Desktop16x9"
        component={V5ExtendedScene}
        durationInFrames={5760}
        fps={60}
        width={1920}
        height={1080}
        defaultProps={{
          layout: "16x9",
          withAudio: true,
        }}
      />

      <Composition
        id="TikTok30s"
        component={V5CutdownScene}
        durationInFrames={1800}
        fps={60}
        width={1080}
        height={1920}
        defaultProps={{
          variant: "30s",
          layout: "9x16",
          withAudio: true,
        }}
      />

      <Composition
        id="TikTok15s"
        component={V5CutdownScene}
        durationInFrames={900}
        fps={60}
        width={1080}
        height={1920}
        defaultProps={{
          variant: "15s",
          layout: "9x16",
          withAudio: true,
        }}
      />
    </>
  );
};
