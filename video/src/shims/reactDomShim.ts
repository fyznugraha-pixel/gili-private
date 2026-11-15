import * as RealReactDom from "react-dom-original";
import type { ReactNode } from "react";

export * from "react-dom-original";
export default RealReactDom;

let inlinePortalDepth = 0;

export function pushInlinePortalScope(): () => void {
  inlinePortalDepth += 1;
  return () => {
    inlinePortalDepth = Math.max(0, inlinePortalDepth - 1);
  };
}

export function createPortal(
  children: ReactNode,
  container: Element | DocumentFragment,
  key?: string | null,
) {
  if (inlinePortalDepth > 0) {
    return children;
  }
  const scopedHost =
    typeof document !== "undefined"
      ? document.querySelector("[data-gili-modal-stage='true']") ||
        document.querySelector("[data-gili-portal-host='true']")
      : null;
  if (scopedHost) {
    return RealReactDom.createPortal(children, scopedHost, key);
  }
  return RealReactDom.createPortal(children, container, key);
}
