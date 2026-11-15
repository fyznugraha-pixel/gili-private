import "./styles/giliVideo.css";
import React from "react";
import { Composition } from "remotion";
import { V0TestScene } from "./scenes/V0TestScene";
import { V3SystemTestScene } from "./scenes/V3SystemTestScene";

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
    </>
  );
};
