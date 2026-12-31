// hands: what a visitor's hand does at the parts that take something: a button that is
// down while a pointer is on it, and a knob that is dragged around or moved by a slider.

import { takes, type Placed, type Takes } from "./page_tables.ts";
import type { Picture } from "./picture.ts";
import { HALF_TURN } from "./wiring.ts";

export type Hands = {
  // The bench of a program that has started, and which of its devices the picture has.
  place(bench: readonly Placed[], stands: readonly boolean[]): void;
};

type Around = {
  // What lies over the drawn button and over the drawn knob, and the knob's slider with
  // the label around it.
  readonly key: HTMLElement;
  readonly knob: HTMLElement;
  readonly slider: HTMLInputElement;
  readonly label: HTMLElement;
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

export function madeHands({ key, knob, slider, label, picture, does }: Around): Hands {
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

  let pressedAt = 0;
  let release: number | undefined;
  held(key, {
    down() {
      clearTimeout(release);
      pressedAt = performance.now();
      press(true);
    },
    up() {
      release = setTimeout(() => press(false), pressedAt + SHORTEST_PRESS_MS - performance.now());
    },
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
      picture.press(false);
      button = deviceOf("button");
      potentiometer = deviceOf("potentiometer");
      label.hidden = potentiometer === undefined;
    },
  };
}
