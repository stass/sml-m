// bench_words: how the page names the parts on the bench.

import type { Part, Placed } from "./page_tables.ts";

const WORDS: Readonly<Partial<Record<Part, string>>> = {
  light: "a light", button: "a button", potentiometer: "a knob", buzzer: "a buzzer", strip: "a strip of color LEDs",
  screen: "a screen", dht11: "a thermometer", dht22: "a thermometer", panel: "a panel of 64 by 32 LEDs",
  matrix: "a square of 25 LEDs", microphone: "a microphone", loudspeaker: "a speaker", other_board: "another board nearby",
};
export const called = (part: Part): string => WORDS[part] ?? "nothing that this page draws";

// The LEDs in rows and columns are one part on many contacts, and what a board has one of is not
// on any.
const ALONE: readonly Part[] = ["matrix", "microphone", "loudspeaker", "other_board"];
export const nameOf = ({ part, contacts }: Placed): string =>
  (ALONE.includes(part) ? called(part) : `${called(part)} on ${contacts.join(", ")}`);

// "a, b and c"
const listed = (names: readonly string[]): string =>
  names.length < 2 ? names.join("") : `${names.slice(0, -1).join(", ")} and ${names.at(-1)}`;

// Which parts the board has for the program, and which devices have none here: stands says it
// of each device of the bench, and as many as leftOut are not on it.
export function benchSaid(bench: readonly Placed[], stands: readonly boolean[], leftOut: number): string[] {
  const parts = [...new Set(bench.filter((_, device) => stands[device]).map(nameOf))];
  const without = bench.filter((_, device) => !stands[device])
    .map(({ field, contacts }) => `${field}, on ${contacts.join(", ")}, has no part here.`);
  return [
    parts.length === 0 ? "Running." : `Running, with ${listed(parts)}.`, ...without,
    ...(leftOut === 0 ? [] : [`${leftOut} more have no part here.`]),
  ];
}
