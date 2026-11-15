const STORE_SEED: Record<string, Record<string, unknown>> = {
  "settings.json": {
    opt_language: "id",
    opt_theme: "dark",
    opt_opacity: 1.0,
    opt_blur: 68,
  },
};

export class Store {
  private readonly data: Map<string, unknown>;

  constructor(initial?: Record<string, unknown>) {
    this.data = new Map(Object.entries(initial ?? {}));
  }

  async get<T>(key: string): Promise<T | undefined> {
    return this.data.get(key) as T | undefined;
  }

  async set(key: string, value: unknown): Promise<void> {
    this.data.set(key, value);
  }

  async delete(key: string): Promise<boolean> {
    return this.data.delete(key);
  }

  async save(): Promise<void> {
    return undefined;
  }
}

const storeCache = new Map<string, Store>();

export async function load(
  path: string,
  options?: Record<string, unknown>,
): Promise<Store> {
  void options;
  let store = storeCache.get(path);
  if (!store) {
    store = new Store(STORE_SEED[path]);
    storeCache.set(path, store);
  }
  return store;
}
