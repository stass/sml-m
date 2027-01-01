// pointer: the line of the project file and the part in the picture that a device joins
// are marked together, by what a pointer is on or by where the caret is.

import { called } from "./bench_words.ts";
import type { Desk } from "./desk.ts";
import type { Placed } from "./page_tables.ts";
import type { Picture } from "./picture.ts";
import { show } from "./text.ts";

const HINT = "Point at a pin, a part or a line of the project file.";

export type Page = {
  board: HTMLElement;
  // What lies around the editors.
  tools: HTMLElement;
  // Where the words for what is marked stand.
  info: HTMLElement;
  desk: Pick<Desk, "light" | "keyAt" | "keyAtCaret">;
  // Those of the program and the board that are shown now.
  bench(): readonly Placed[];
  picture(): Pick<Picture, "mark" | "described" | "deviceAt">;
};

// Hears the pointer and the caret.  The function that is given takes every mark away.
export function madePointer({ board, tools, info, desk, bench, picture }: Page): () => void {
  function pointAt(device: number | undefined, words = HINT): void {
    const placed = device === undefined ? undefined : bench()[device];
    const contact = placed?.contacts[0];
    picture().mark(device);
    show(info, contact === undefined ? words
      : `${placed!.field}: ${called(placed!.part)} on ${picture().described(contact)}`);
    desk.light(placed?.field);
  }
  function pointAtKey(key: string | undefined): void {
    const device = bench().findIndex(({ field }) => field === key);
    pointAt(device < 0 ? undefined : device);
  }

  board.addEventListener("pointerover", ({ target }) => {
    const under = target as Element;
    pointAt(picture().deviceAt(under), under.closest<SVGElement>("[data-says]")?.dataset["says"]);
  });
  tools.addEventListener("pointermove", ({ target, clientY }) =>
    pointAtKey((target as Element).closest(".project") === null ? desk.keyAtCaret() : desk.keyAt(clientY)));
  for (const place of [board, tools]) {
    // A finger that is lifted leaves too, and what it asked for stays.
    place.addEventListener("pointerleave", ({ pointerType }) => {
      if (pointerType !== "touch") pointAtKey(desk.keyAtCaret());
    });
  }
  // In the project file the caret points as well, wherever a key or a finger has put it,
  // until the focus goes elsewhere.  A press on the board has already pointed there.
  for (const moved of ["keyup", "click"]) {
    tools.addEventListener(moved, ({ target }) => {
      if ((target as Element).closest(".project") !== null) pointAtKey(desk.keyAtCaret());
    });
  }
  tools.addEventListener("focusout", ({ relatedTarget: next }) => {
    if (next !== null && !board.contains(next as Node)) pointAt(undefined);
  });
  return () => pointAt(undefined);
}
