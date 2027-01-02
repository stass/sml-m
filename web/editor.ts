// editor: a text that the visitor changes, in the browser's own field for one, so that a
// phone's keyboard, undo and a screen reader work as they do everywhere.  The field's
// letters are clear, and what is seen is the same text drawn beneath it, with its words,
// the line of a mistake and the signs that do not show.  Both are of one font and break
// no line, so each letter lies on its own, but behind a sign that turns the direction of
// the text: the field obeys it, and what is drawn does not.

import type { Mark } from "./page_tables.ts";
import type { Painted, Piece } from "./paint.ts";
import { fill, showBarred } from "./text.ts";

export type Editor = {
  text(): string;
  // Puts the text there as if nobody had written.
  put(text: string): void;
  readOnly(): void;
  // Marks these places, in place of others.  A folded text is opened, and one that scrolls is
  // brought to the first of them.
  mark(marks: readonly Mark[]): void;
  // Lights the lines, counted from 0, that are asked for.
  light(isLit: (line: string) => boolean): void;
  // The line at this height of the window.
  lineAt(y: number): string | undefined;
  // The line that the caret is in, when what is typed goes here.
  lineOfCaret(): string | undefined;
};

const utf8 = new TextDecoder("utf-8", { ignoreBOM: true });
const bytesOf = new TextEncoder();

// Where the byte that a column names, from 1, begins in the line.
const indexOf = (line: string, column: number): number =>
  utf8.decode(bytesOf.encode(line).subarray(0, column - 1)).length;

// From and behind what a mark covers of the line.  What it covers is never nothing: at
// the end of a line it is the last letter there.
export function covered(line: string, { from, to }: Pick<Mark, "from" | "to">): readonly [number, number] {
  if (from === 0) return [0, line.length];
  const last = [...line].at(-1)?.length ?? 0;
  const start = Math.min(indexOf(line, from), line.length - last);
  return [start, to === 0 ? line.length : Math.max(start + 1, indexOf(line, to + 1))];
}

// The pieces with a cut at each of these places of their line.
export function cut(pieces: readonly Piece[], places: readonly number[]): Piece[] {
  let from = 0;
  return pieces.flatMap((piece) => {
    const start = from;
    from += piece.text.length;
    const ends = [...places.filter((place) => place > start && place < from), from];
    return ends.map((end, i) => ({ ...piece, text: piece.text.slice((ends[i - 1] ?? start) - start, end - start) }));
  });
}

// An editor in the place, whose one child is the text drawn.  Changed is told of each
// change that the visitor makes, and run when a key asks for Run.  Every other key is the
// browser's, Tab among them, which leaves the field.
export function madeEditor(place: HTMLElement, name: string, paint: (text: string) => Painted, changed: () => void, run: () => void): Editor {
  const ink = place.firstElementChild as HTMLElement;
  const field = document.createElement("textarea");
  let lines: string[] = [];
  let marks: readonly Mark[] = [];

  const lineDrawn = (pieces: readonly Piece[], at: number): HTMLElement => {
    const line = document.createElement("span");
    const spans = marks.filter((mark) => mark.line === at + 1).map((mark) => covered(lines[at]!, mark));
    if (spans.length > 0) line.className = "bad";
    let from = 0;
    for (const piece of cut(pieces, spans.flat())) {
      const node = document.createElement(piece.tag ?? "span");
      showBarred(node, piece.text);
      if (spans.some(([start, end]) => from >= start && from < end)) node.className = "at";
      from += piece.text.length;
      line.append(node);
    }
    return line;
  };
  const draw = (): void => {
    lines = field.value.split("\n");
    fill(ink, paint(field.value).map(lineDrawn));
    field.setAttribute("aria-invalid", String(marks.length > 0));
  };

  field.value = ink.textContent!.replace(/\n$/, "");
  field.spellcheck = false;
  field.wrap = "off";
  for (const [key, value] of [["aria-label", name], ["aria-describedby", "keys"], ["autocapitalize", "off"], ["autocomplete", "off"], ["autocorrect", "off"]]) {
    field.setAttribute(key!, value!);
  }
  ink.setAttribute("aria-hidden", "true");
  field.addEventListener("input", () => {
    marks = [];
    draw();
    changed();
  });
  field.addEventListener("keydown", (event) => {
    if (event.key !== "Enter" || !(event.metaKey || event.ctrlKey)) return;
    event.preventDefault();
    run();
  });
  place.append(field);
  draw();

  return {
    text: () => field.value,
    put(text) {
      field.value = text;
      marks = [];
      draw();
    },
    readOnly() {
      field.readOnly = true;
    },
    mark(now) {
      // The same place again, of a process that fails time after time, moves nothing.
      if (JSON.stringify(now) === JSON.stringify(marks)) return;
      marks = now;
      draw();
      const line = ink.children[(now[0]?.line ?? 0) - 1];
      const scrolls = place.parentElement!;
      if (!(line instanceof HTMLElement)) return;
      const folded = place.closest("details");
      if (folded !== null) folded.open = true;
      const at = line.querySelector<HTMLElement>(".at");
      const above = line.offsetTop - scrolls.scrollTop;
      if (above < 0 || above + line.offsetHeight > scrolls.clientHeight) {
        scrolls.scrollTop = line.offsetTop - scrolls.clientHeight / 3;
      }
      const right = at === null ? 0 : at.offsetLeft + at.offsetWidth;
      scrolls.scrollLeft = right < scrolls.clientWidth ? 0 : at!.offsetLeft - scrolls.clientWidth / 3;
    },
    light(isLit) {
      lines.forEach((line, at) => ink.children[at]?.classList.toggle("lit", isLit(line)));
    },
    lineAt(y) {
      const at = [...ink.children].findIndex((line) => {
        const { top, bottom } = line.getBoundingClientRect();
        return y >= top && y < bottom;
      });
      return lines[at];
    },
    lineOfCaret: () =>
      (document.activeElement === field ? lines[field.value.slice(0, field.selectionStart).split("\n").length - 1] : undefined),
  };
}
