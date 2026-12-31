// opening: what the address holds after its #, followed when the page begins and whenever
// it changes: a program in a link, which is shown and waits for Run, or a place in the
// page, at which nothing changes.

import { read } from "./link.ts";
import type { Refusal } from "./page_tables.ts";
import type { Texts } from "./texts.ts";

export type Page = {
  // What the address holds after its # now.
  fragment(): string;
  // The link whose program is shown, and the one whose program the visitor changed last.
  shown(): string | undefined;
  last(): string | undefined;
  // Puts what a link holds in the place for it, and shows that place.
  hold(link: string, texts: Texts): void;
  show(): void;
  // Begins with a program of the page's own.
  begin(): void;
  // Says this of a link, in place of what was said of one before.
  say(text: string): void;
};

const REFUSED: Readonly<Record<Refusal, string>> = {
  too_long: "The link is longer than any link to a program, so nothing was taken from it.",
  unknown_form: "The link is of a kind that this page does not know, so nothing was taken from it.",
  not_two_texts: "The link does not hold one program and its project file: a part of it is missing, or more was added.",
  not_encoded: "The link is damaged: a part of it is missing, or a letter was changed.",
  text_too_long: "The link's program or its project file is longer than this page takes.",
  not_expanded: "The link's program cannot be unpacked: the link is damaged, or this browser is too old for it.",
  not_text: "The link holds something that is no text, so nothing was taken from it.",
};

// The function that follows the address as it is now.
export function madeOpening(page: Page): () => Promise<void> {
  let isBegun = false;
  let isHeld = false;
  let isRefused = false;

  function hold(link: string, texts: Texts): void {
    isHeld = true;
    page.hold(link, texts);
  }

  // The program that the visitor changed last of those that came in links is at hand,
  // though the address has lost its link.
  async function offerLast(): Promise<void> {
    const link = page.last();
    if (link === undefined) return;
    const reading = await read(link);
    if (typeof reading !== "string" && !isHeld) hold(link, reading);
  }

  // Says why a link was refused, or takes that away, and nothing else that is said.
  function tell(refused: Refusal | undefined): void {
    if (refused !== undefined) page.say(REFUSED[refused]);
    else if (isRefused) page.say("");
    isRefused = refused !== undefined;
  }

  return async () => {
    const link = page.fragment();
    // Back at it from a place in the page, or from a link that was refused.
    if (link === page.shown()) return tell(undefined);
    const reading = await read(link);
    // Another came meanwhile, and is followed by itself.
    if (link !== page.fragment()) return;
    if (typeof reading !== "string") {
      isBegun = true;
      tell(undefined);
      hold(link, reading);
      return page.show();
    }
    const begins = !isBegun;
    isBegun = true;
    if (begins) page.begin();
    tell(reading === "no_program" ? undefined : reading);
    if (begins) await offerLast();
  };
}
