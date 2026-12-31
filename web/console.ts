// console: what the program and the page say, the last lines of it.

import type { ShownMessage } from "./page_tables.ts";
import { show } from "./text.ts";

const LINES_KEPT = 3;

const utf8 = new TextDecoder("utf-8", { ignoreBOM: true });
const lostWords = (count: number): string[] =>
  count === 0 ? [] : [count === 1 ? "(1 line was not kept)" : `(${count} lines were not kept)`];

// The lines of a frame, and where some are missing between them.
export const saidIn = ({ lines, lost }: Pick<ShownMessage, "lines" | "lost">): string[] =>
  [...lines.flatMap((line) => [...lostWords(line.lost), utf8.decode(line.text) + (line.cut ? "..." : "")]), ...lostWords(lost)];

export type Console = {
  print(lines: readonly string[]): void;
  // The same in place of all that was said.
  printAfresh(line: string): void;
};

export function madeConsole(element: Element): Console {
  let kept: string[] = [];
  function print(lines: readonly string[]): void {
    if (lines.length === 0) return;
    kept = [...kept, ...lines].slice(-LINES_KEPT);
    show(element, ...kept);
  }
  return {
    print,
    printAfresh(line) {
      kept = [];
      print([line]);
    },
  };
}
