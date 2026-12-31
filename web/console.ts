// console: what the program, the board and the page say, the last lines of it.

import type { ShownMessage } from "./page_tables.ts";
import { show } from "./text.ts";

const LINES_KEPT = 3;

const utf8 = new TextDecoder("utf-8", { ignoreBOM: true });

export const textOf = (bytes: Uint8Array): string => utf8.decode(bytes);

// A line, and whether it is the board's or the compiler's, on what became of the program.
export type Said = { readonly text: string; readonly isOfBoard: boolean };

const lostWords = (count: number): Said[] =>
  count === 0 ? [] : [{ text: count === 1 ? "(1 line was not kept)" : `(${count} lines were not kept)`, isOfBoard: false }];

// The lines of a frame, and where some are missing between them.
export const saidIn = ({ lines, lost }: Pick<ShownMessage, "lines" | "lost">): Said[] => [
  ...lines.flatMap((line) => [
    ...lostWords(line.lost),
    { text: textOf(line.text) + (line.cut ? "..." : ""), isOfBoard: line.by === "board" },
  ]),
  ...lostWords(lost),
];

export type Console = {
  print(lines: readonly Said[]): void;
  // The same in place of all that was said, and each line of it whatever their number.
  printAfresh(lines: readonly Said[]): void;
};

// The most that is printed at once: a text may have thousands of mistakes.
const LINES_AT_ONCE = 100;

const bounded = (lines: readonly Said[]): Said[] =>
  lines.length <= LINES_AT_ONCE ? [...lines]
    : [...lines.slice(0, LINES_AT_ONCE), { text: `(${lines.length - LINES_AT_ONCE} more lines)`, isOfBoard: false }];

export function madeConsole(element: Element): Console {
  let kept: Said[] = [];
  function draw(lines: Said[]): void {
    kept = lines;
    element.replaceChildren(...kept.map(({ text, isOfBoard }) => {
      const line = document.createElement("span");
      line.classList.toggle("board", isOfBoard);
      show(line, text);
      return line;
    }));
  }
  return {
    print(lines) {
      if (lines.length > 0) draw([...kept, ...lines].slice(-LINES_KEPT));
    },
    // The same again is not said again by a screen reader.
    printAfresh(lines) {
      const next = bounded(lines);
      if (JSON.stringify(next) !== JSON.stringify(kept)) draw(next);
    },
  };
}
