import React from "react";
import { Composition } from "remotion";
import { V0TestScene } from "./scenes/V0TestScene";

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
    </>
  );
};
