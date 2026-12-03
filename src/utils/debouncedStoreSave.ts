type SaveableStore = {
  set: (key: string, value: unknown) => Promise<void>;
  save: () => Promise<void>;
};

const pendingValues = new Map<string, { store: SaveableStore; value: unknown }>();
let flushTimer: ReturnType<typeof setTimeout> | null = null;

/**
 * Buffers frequent store writes (e.g. slider drags) and flushes to disk once idle.
 */
export function persistStoreKeyDebounced(
  store: SaveableStore | null | undefined,
  key: string,
  value: unknown,
  delayMs = 250
): void {
  if (!store) return;
  pendingValues.set(key, { store, value });
  if (flushTimer) clearTimeout(flushTimer);
  flushTimer = setTimeout(async () => {
    flushTimer = null;
    const entries = Array.from(pendingValues.entries());
    pendingValues.clear();
    let lastStore: SaveableStore | null = null;
    for (const [k, entry] of entries) {
      lastStore = entry.store;
      try {
        await entry.store.set(k, entry.value);
      } catch {}
    }
    if (lastStore) {
      try {
        await lastStore.save();
      } catch {}
    }
  }, delayMs);
}
