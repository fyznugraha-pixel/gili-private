import React from "react";
import { AbsoluteFill } from "remotion";
import { VideoLayoutMode } from "../../theme/layoutPresets";
import { ScreenFrame } from "./ScreenFrame";

interface PioneerSplitLayoutProps {
  layout: VideoLayoutMode;
  visual: React.ReactNode;
  copy: React.ReactNode;
  topVisualHeight?: number;
  copyTop?: number;
}

export const PioneerSplitLayout: React.FC<PioneerSplitLayoutProps> = ({
  layout,
  visual,
  copy,
  topVisualHeight = 990,
  copyTop = 1128,
}) => {
  if (layout === "16x9") {
    return (
      <ScreenFrame layout="16x9">
        <div className="grid grid-cols-12 gap-8 items-center h-full">
          <div className="col-span-5">{copy}</div>
          <div className="col-span-7 flex justify-center">{visual}</div>
        </div>
      </ScreenFrame>
    );
  }

  return (
    <AbsoluteFill>
      <div
        style={{
          position: "absolute",
          top: 96,
          left: 0,
          width: 1080,
          height: topVisualHeight,
          display: "flex",
          flexDirection: "column",
          alignItems: "center",
          justifyContent: "center",
        }}
      >
        {visual}
      </div>

      <div
        style={{
          position: "absolute",
          top: copyTop,
          left: 64,
          width: 876,
          display: "flex",
          flexDirection: "column",
          justifyContent: "flex-start",
        }}
      >
        {copy}
      </div>
    </AbsoluteFill>
  );
};
