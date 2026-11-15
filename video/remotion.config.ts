import path from "node:path";
import { Config } from "@remotion/cli/config";
import { enableTailwind } from "@remotion/tailwind";

Config.setRspack(true);
Config.setVideoImageFormat("png");
Config.setOverwriteOutput(true);
Config.setDefaultPremountInSeconds(2);

const videoRoot = process.cwd();
const rootSrcDir = path.resolve(videoRoot, "../src");
const reactDir = path.resolve(videoRoot, "node_modules/react");
const realReactDomDir = path.resolve(videoRoot, "node_modules/react-dom");
const shimsDir = path.resolve(videoRoot, "src/shims");

Config.overrideBundlerConfig((currentConfiguration) => {
  const withTailwind = enableTailwind(currentConfiguration, {
    configLocation: path.resolve(videoRoot, "tailwind.config.js"),
  });

  const existingPlugins = Array.isArray(withTailwind.plugins)
    ? withTailwind.plugins
    : [];

  return {
    ...withTailwind,
    resolve: {
      ...withTailwind.resolve,
      modules: [
        path.resolve(videoRoot, "node_modules"),
        ...(withTailwind.resolve?.modules || ["node_modules"]),
      ],
      alias: {
        ...(withTailwind.resolve?.alias || {}),
        react: reactDir,
        "react-dom-original": realReactDomDir,
        "react-dom$": path.resolve(shimsDir, "reactDomShim.ts"),
        "react-dom/client": path.resolve(realReactDomDir, "client"),
        [path.resolve(rootSrcDir, "hooks/useWindowsPinnedApps")]: path.resolve(
          shimsDir,
          "useWindowsPinnedAppsShim.ts",
        ),
        [path.resolve(rootSrcDir, "hooks/useWindowsPinnedApps.ts")]: path.resolve(
          shimsDir,
          "useWindowsPinnedAppsShim.ts",
        ),
        [path.resolve(rootSrcDir, "utils/appLogoResolver")]: path.resolve(
          shimsDir,
          "appLogoResolverShim.ts",
        ),
        [path.resolve(rootSrcDir, "utils/appLogoResolver.ts")]: path.resolve(
          shimsDir,
          "appLogoResolverShim.ts",
        ),
        "@tauri-apps/api/core": path.resolve(shimsDir, "tauriCore.ts"),
        "@tauri-apps/api/event": path.resolve(shimsDir, "tauriEvent.ts"),
        "@tauri-apps/api/window": path.resolve(shimsDir, "tauriWindow.ts"),
        "@tauri-apps/api/webview": path.resolve(shimsDir, "tauriWindow.ts"),
        "@tauri-apps/api/app": path.resolve(shimsDir, "tauriPlugins.ts"),
        "@tauri-apps/api/dpi": path.resolve(shimsDir, "tauriPlugins.ts"),
        "@tauri-apps/plugin-store": path.resolve(shimsDir, "tauriStore.ts"),
        "@tauri-apps/plugin-opener": path.resolve(shimsDir, "tauriPlugins.ts"),
        "@tauri-apps/plugin-clipboard-manager": path.resolve(shimsDir, "tauriPlugins.ts"),
        "@tauri-apps/plugin-autostart": path.resolve(shimsDir, "tauriPlugins.ts"),
        "@tauri-apps/plugin-global-shortcut": path.resolve(shimsDir, "tauriPlugins.ts"),
        "@tauri-apps/plugin-updater": path.resolve(shimsDir, "tauriPlugins.ts"),
        "@crabnebula/tauri-plugin-drag": path.resolve(shimsDir, "tauriPlugins.ts"),
      },
    },
    plugins: [
      ...existingPlugins,
      {
        apply(compiler: {
          rspack?: {
            DefinePlugin?: new (defs: Record<string, string>) => {
              apply: (c: unknown) => void;
            };
          };
          webpack?: {
            DefinePlugin?: new (defs: Record<string, string>) => {
              apply: (c: unknown) => void;
            };
          };
        }) {
          const DefinePlugin =
            compiler.rspack?.DefinePlugin || compiler.webpack?.DefinePlugin;
          if (DefinePlugin) {
            new DefinePlugin({
              "import.meta.env.DEV": "false",
              "import.meta.env.PROD": "true",
              "import.meta.env.MODE": JSON.stringify("production"),
              "import.meta.env.VITE_GILI_FREE_URL": JSON.stringify(""),
            }).apply(compiler);
          }
        },
      },
    ],
  };
});
