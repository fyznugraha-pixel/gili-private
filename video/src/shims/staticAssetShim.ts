const STATIC_ASSET_PREFIX =
  /^\/(assets|logo|icons|gili-icons|notif-sound)(\/|$)|^\/(qris-support\.png|tauri\.svg|vite\.svg|azan2\.mp3)$/;

export function rewriteGiliStaticPath(value: string): string {
  if (!value.startsWith("/") || value.startsWith("//") || value.startsWith("/public/")) {
    return value;
  }
  return STATIC_ASSET_PREFIX.test(value) ? `/public${value}` : value;
}

let shimInstalled = false;

export function installStaticAssetPathShim(): void {
  if (shimInstalled || typeof window === "undefined" || typeof HTMLImageElement === "undefined") {
    return;
  }
  shimInstalled = true;

  const imgSrcDescriptor = Object.getOwnPropertyDescriptor(HTMLImageElement.prototype, "src");
  if (imgSrcDescriptor?.set && imgSrcDescriptor.get) {
    Object.defineProperty(HTMLImageElement.prototype, "src", {
      configurable: true,
      enumerable: imgSrcDescriptor.enumerable ?? true,
      get() {
        return imgSrcDescriptor.get!.call(this);
      },
      set(value: string) {
        imgSrcDescriptor.set!.call(this, rewriteGiliStaticPath(String(value)));
      },
    });
  }

  const originalSetAttribute = Element.prototype.setAttribute;
  Element.prototype.setAttribute = function patchedSetAttribute(name: string, value: string) {
    if (name === "src" && this instanceof HTMLImageElement) {
      return originalSetAttribute.call(this, name, rewriteGiliStaticPath(value));
    }
    return originalSetAttribute.call(this, name, value);
  };
}
