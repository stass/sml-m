// sharing: the button that makes a link to the texts, the field that holds it, and the
// line beside them that says what became of a link, one made here or one that was opened.

import { written } from "./link.ts";
import type { Texts } from "./texts.ts";
import { show } from "./text.ts";

export type Sharing = {
  say(text: string): void;
  // The texts are others now: what was said of a link is of no use.
  forget(): void;
};

export type Page = {
  button: HTMLElement;
  field: HTMLInputElement;
  told: HTMLElement;
  // The page's address, with a link in it or without.
  address(): string;
  // The texts as they are now, or why they make no link.
  texts(): Texts | string;
};

export function madeSharing({ button, field, told, address, texts }: Page): Sharing {
  let turn = 0;

  function say(text: string): void {
    turn++;
    field.hidden = true;
    show(told, text);
  }

  async function share(): Promise<void> {
    const now = texts();
    if (typeof now === "string") return say(now);
    const mine = ++turn;
    const link = await written(now);
    if (mine !== turn) return;
    const url = new URL(address());
    url.search = "";
    url.hash = link;
    field.value = url.href;
    field.hidden = false;
    field.focus();
    // The newer way to copy is none for a page that comes over plain http.  This one works
    // on what is selected, and where it does not, the visitor's own hand does.
    const isCopied = document.execCommand("copy");
    show(told, `${isCopied ? "Copied." : "Copy this link."} The program and the project file are in the link itself, and nothing was sent.`);
  }

  button.addEventListener("click", () => void share());
  // All of it, with its beginning in view.
  field.addEventListener("focus", () => {
    field.select();
    field.scrollLeft = 0;
  });
  return { say, forget: () => say("") };
}
