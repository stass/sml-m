// hands: what a visitor's hand does at the parts that take something: a button that is
// down while a pointer or a key is on it, a knob that is dragged around or moved by a
// slider, and a thermometer with a slider for each of its two numbers.

import { takes, type Placed, type Takes } from "./page_tables.ts";
import type { Picture } from "./picture.ts";
import { show } from "./text.ts";
import { HALF_TURN } from "./wiring.ts";

export type Hands = {
  // The bench of a program that has started, and which of its devices the picture has.
  place(bench: readonly Placed[], stands: readonly boolean[]): void;
};

// A slider of the thermometer, with the label around it and the words that say its value.
export type Dial = {
  readonly of: "temperature" | "humidity";
  readonly slider: HTMLInputElement;
  readonly label: HTMLElement;
  readonly told: Element;
};

type Around = {
  // What lies over the drawn button and over the drawn knob, and the knob's slider with
  // the label around it.
  readonly key: HTMLElement;
  readonly knob: HTMLElement;
  readonly slider: HTMLInputElement;
  readonly label: HTMLElement;
  readonly dials: readonly Dial[];
  readonly picture: Pick<Picture, "press" | "turn">;
  does(device: number, what: Takes, value: number): void;
};

// A press lasts at least so long, however short the tap: a program looks at a button some
// hundred times a second.
const SHORTEST_PRESS_MS = 60;
// Nearer than so many pixels to its middle, a hand has no direction.
const NEAREST = 6;

// The knob's share of its turn once a hand has gone around it from one angle to another,
// in degrees, by the shorter way.  A knob stops at either end.
export function turned(share: number, from: number, to: number): number {
  const by = ((((to - from + 180) % 360) + 360) % 360) - 180;
  return Math.min(1, Math.max(0, share + by / (2 * HALF_TURN)));
}

export const valueAt = (what: Takes, share: number): number =>
  Math.round(takes[what].low + share * (takes[what].high - takes[what].low));

// A value of a thermometer, which is in tenths, in words.
const UNITS = { temperature: "\u00B0C", humidity: "%" } as const;
export const valueSaid = (what: Takes, tenths: number): string => {
  const { name, step } = takes[what];
  const digits = step % 10 === 0 ? 0 : 1;
  return `${(tenths / 10).toFixed(digits)} ${UNITS[name as Dial["of"]]}`;
};

export function madeHands({ key, knob, slider, label, dials, picture, does }: Around): Hands {
  let button: number | undefined;
  let potentiometer: number | undefined;
  let share = 0;

  function press(down: boolean): void {
    picture.press(down);
    if (button !== undefined) does(button, "pressed", valueAt("pressed", down ? 1 : 0));
  }

  function turnTo(next: number): void {
    share = next;
    picture.turn(share);
    slider.valueAsNumber = share * Number(slider.max);
    slider.setAttribute("aria-valuetext", `${Math.round(100 * share)} %`);
    if (potentiometer !== undefined) does(potentiometer, "turn", valueAt("turn", share));
  }

  // What one pointer does here, from where it comes down until it is lifted, wherever it
  // goes.  Another that comes meanwhile does nothing.
  type Hold = { down(event: PointerEvent): void; move?(event: PointerEvent): void; up?(): void };
  function held(element: HTMLElement, { down, move, up }: Hold): void {
    let pointer: number | undefined;
    element.addEventListener("pointerdown", (event) => {
      const { pointerId, button: which } = event;
      if (which !== 0 || (pointer !== undefined && pointer !== pointerId)) return;
      pointer = pointerId;
      element.setPointerCapture(pointerId);
      down(event);
    });
    element.addEventListener("pointermove", (event) => {
      if (event.pointerId === pointer) move?.(event);
    });
    element.addEventListener("lostpointercapture", (event) => {
      if (event.pointerId !== pointer) return;
      pointer = undefined;
      up?.();
    });
    // A finger that rests asks for no menu here.
    element.addEventListener("contextmenu", (event) => event.preventDefault());
  }

  // The angle at which the pointer is from the knob's middle, or none.
  function angleOf({ clientX, clientY }: PointerEvent): number | undefined {
    const { left, top, width, height } = knob.getBoundingClientRect();
    const [across, up] = [clientX - left - width / 2, top + height / 2 - clientY];
    return Math.hypot(across, up) < NEAREST ? undefined : (Math.atan2(across, up) * 180) / Math.PI;
  }

  // What holds the button: a pointer, or a key by its name.  Another that comes meanwhile
  // does nothing.
  let holder: string | undefined;
  let pressedAt = 0;
  let release: number | undefined;
  function take(by: string): void {
    if (holder !== undefined) return;
    holder = by;
    clearTimeout(release);
    pressedAt = performance.now();
    press(true);
  }
  function letGo(by: string): void {
    if (holder !== by) return;
    holder = undefined;
    release = setTimeout(() => press(false), pressedAt + SHORTEST_PRESS_MS - performance.now());
  }
  held(key, {
    down() {
      // The keys need the focus, which not every browser gives to a button that is clicked:
      // one of them takes it away again, as what it does by itself at mousedown.
      key.focus({ preventScroll: true });
      take("pointer");
    },
    up: () => letGo("pointer"),
  });
  key.addEventListener("mousedown", (event) => event.preventDefault());
  const presses = (event: KeyboardEvent): boolean => event.key === " " || event.key === "Enter";
  key.addEventListener("keydown", (event) => {
    if (!presses(event) || event.ctrlKey || event.metaKey || event.altKey) return;
    // The page does not scroll by it.
    event.preventDefault();
    if (!event.repeat) take(event.key);
  });
  key.addEventListener("keyup", (event) => {
    if (!presses(event)) return;
    event.preventDefault();
    letGo(event.key);
  });
  key.addEventListener("blur", () => {
    if (holder !== undefined && holder !== "pointer") letGo(holder);
  });
  // A click with no pointer behind it is a screen reader's.
  key.addEventListener("click", ({ detail }) => {
    if (detail !== 0) return;
    take("click");
    letGo("click");
  });

  let angle: number | undefined;
  held(knob, {
    down(event) {
      angle = angleOf(event);
    },
    move(event) {
      const now = angleOf(event);
      if (now !== undefined && angle !== undefined) turnTo(turned(share, angle, now));
      angle = now ?? angle;
    },
  });
  slider.addEventListener("input", () => turnTo(slider.valueAsNumber / Number(slider.max)));

  // The slider's own number is in tenths, which nobody reads.
  function sayValue({ slider, told }: Dial, what: Takes): void {
    const value = valueSaid(what, slider.valueAsNumber);
    show(told, value);
    slider.setAttribute("aria-valuetext", value);
  }

  // What each dial sets now, and at which device.
  type Set = { readonly device: number; readonly what: Takes };
  const sets = new Map<Dial, Set>();
  for (const dial of dials) {
    dial.slider.addEventListener("input", () => {
      const set = sets.get(dial);
      if (set === undefined) return;
      sayValue(dial, set.what);
      does(set.device, set.what, dial.slider.valueAsNumber);
    });
  }

  // Puts the dial at the first device that takes what it sets, or away.
  function placeDial(dial: Dial, deviceOf: (part: Placed["part"]) => number | undefined): void {
    const [found] = (Object.keys(takes) as Takes[]).flatMap((what) => {
      const device = takes[what].name === dial.of ? deviceOf(takes[what].part) : undefined;
      return device === undefined ? [] : [{ device, what }];
    });
    dial.label.hidden = found === undefined;
    sets.delete(dial);
    if (found === undefined) return;
    sets.set(dial, found);
    const { low, high, step, start } = takes[found.what];
    dial.slider.min = String(low);
    dial.slider.max = String(high);
    dial.slider.step = String(step);
    dial.slider.valueAsNumber = start;
    sayValue(dial, found.what);
  }

  return {
    place(bench, stands) {
      const deviceOf = (part: Placed["part"]): number | undefined => {
        const device = bench.findIndex((placed, i) => placed.part === part && stands[i]);
        return device < 0 ? undefined : device;
      };
      // Each part is as the board has it before a hand.
      potentiometer = undefined;
      const { low, high, start } = takes.turn;
      turnTo((start - low) / (high - low));
      // A key that goes up when the button is not there is not heard.
      holder = undefined;
      clearTimeout(release);
      picture.press(false);
      button = deviceOf("button");
      potentiometer = deviceOf("potentiometer");
      label.hidden = potentiometer === undefined;
      for (const dial of dials) placeDial(dial, deviceOf);
    },
  };
}
