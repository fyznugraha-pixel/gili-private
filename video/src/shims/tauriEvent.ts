export type UnlistenFn = () => void;

export interface Event<T> {
  event: string;
  id: number;
  payload: T;
}

type EventCallback<T> = (event: Event<T>) => void;

const listenersMap = new Map<string, Set<EventCallback<unknown>>>();
let nextEventId = 1;

export async function listen<T>(
  event: string,
  handler: EventCallback<T>,
): Promise<UnlistenFn> {
  let set = listenersMap.get(event);
  if (!set) {
    set = new Set();
    listenersMap.set(event, set);
  }
  const typedHandler = handler as EventCallback<unknown>;
  set.add(typedHandler);
  return () => {
    set?.delete(typedHandler);
  };
}

export async function once<T>(
  event: string,
  handler: EventCallback<T>,
): Promise<UnlistenFn> {
  const unlisten = await listen<T>(event, (ev) => {
    unlisten();
    handler(ev);
  });
  return unlisten;
}

export async function emit<T>(event: string, payload?: T): Promise<void> {
  const set = listenersMap.get(event);
  if (!set) return;
  const evObj: Event<unknown> = {
    event,
    id: nextEventId++,
    payload,
  };
  for (const fn of Array.from(set)) {
    fn(evObj);
  }
}
