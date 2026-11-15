import { useLayoutEffect, useRef } from "react";
import { continueRender, delayRender } from "remotion";

export function setReactInputValue(
  element: HTMLInputElement | HTMLTextAreaElement,
  nextValue: string,
): boolean {
  if (element.value === nextValue) {
    return false;
  }

  const prototype =
    element instanceof HTMLTextAreaElement
      ? HTMLTextAreaElement.prototype
      : HTMLInputElement.prototype;
  const descriptor = Object.getOwnPropertyDescriptor(prototype, "value");
  const previousValue = element.value;

  if (descriptor?.set) {
    descriptor.set.call(element, nextValue);
  } else {
    element.value = nextValue;
  }

  const tracker = (
    element as HTMLInputElement & { _valueTracker?: { setValue: (v: string) => void } }
  )._valueTracker;
  tracker?.setValue(previousValue);

  element.dispatchEvent(new Event("input", { bubbles: true }));
  element.dispatchEvent(new Event("change", { bubbles: true }));
  return true;
}

export function setRangeSliderValue(
  element: HTMLInputElement,
  nextValue: number,
): boolean {
  const stringValue = String(nextValue);
  if (element.value === stringValue) {
    return false;
  }

  const descriptor = Object.getOwnPropertyDescriptor(HTMLInputElement.prototype, "value");
  const previousValue = element.value;

  if (descriptor?.set) {
    descriptor.set.call(element, stringValue);
  } else {
    element.value = stringValue;
  }

  const tracker = (
    element as HTMLInputElement & { _valueTracker?: { setValue: (v: string) => void } }
  )._valueTracker;
  tracker?.setValue(previousValue);

  element.dispatchEvent(new Event("input", { bubbles: true }));
  element.dispatchEvent(new Event("change", { bubbles: true }));
  return true;
}

export function clickButtonMatching(
  root: ParentNode | null | undefined,
  predicate: (button: HTMLButtonElement) => boolean,
): boolean {
  if (!root) {
    return false;
  }
  const buttons = root.querySelectorAll<HTMLButtonElement>("button");
  for (const button of buttons) {
    if (!button.disabled && predicate(button)) {
      button.click();
      return true;
    }
  }
  return false;
}

export function normalizeButtonLabel(button: Element): string {
  return (button.textContent ?? "").replace(/\s+/g, " ").trim();
}

export function scrollContainerTo(
  container: Element | null | undefined,
  scrollTop: number,
): boolean {
  if (!container) {
    return false;
  }
  if (Math.abs(container.scrollTop - scrollTop) <= 2) {
    return false;
  }
  container.scrollTop = scrollTop;
  return true;
}

const MAX_SETTLE_MS = 2500;

/**
 * Drives DOM state inside uncontrolled Gili UI components synchronously with
 * Remotion frame renders and holds screenshot capture until React commits.
 */
export function useGiliDomInteraction(
  label: string,
  depsKey: string,
  driveStep: () => boolean,
): void {
  const driveRef = useRef(driveStep);
  driveRef.current = driveStep;

  useLayoutEffect(() => {
    const settledNow = driveRef.current();
    if (settledNow) {
      return;
    }

    const handle = delayRender(`gili-dom-sync:${label}`);
    const startedAt = performance.now();
    let cancelled = false;
    let rafId = 0;

    const finish = () => {
      if (!cancelled) {
        cancelled = true;
        continueRender(handle);
      }
    };

    const tick = () => {
      if (cancelled) {
        return;
      }
      const done = driveRef.current();
      if (done || performance.now() - startedAt >= MAX_SETTLE_MS) {
        rafId = requestAnimationFrame(finish);
        return;
      }
      rafId = requestAnimationFrame(tick);
    };

    rafId = requestAnimationFrame(tick);

    return () => {
      cancelAnimationFrame(rafId);
      finish();
    };
  }, [label, depsKey]);
}
