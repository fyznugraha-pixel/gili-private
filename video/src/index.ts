import { registerRoot } from "remotion";
import { installStaticAssetPathShim } from "./shims/staticAssetShim";
import { RemotionRoot } from "./Root";

installStaticAssetPathShim();
registerRoot(RemotionRoot);
