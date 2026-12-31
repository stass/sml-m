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

// In this time a link is made as a rule; one that takes longer is not copied in WebKit.
const MAKING_MS = 50;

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
    const making = written(now);
    let made: string | undefined;
    making.then((link) => { made = link; }, () => {});
    // WebKit lets a script copy in the click's own work and in a timer that the click set,
    // and not in work that follows a stream's answer, as the making of a link does.  So a
    // link that is there after the timer is taken as it lies, and not awaited.
    await new Promise((passed) => setTimeout(passed, MAKING_MS));
    const link = made ?? await making;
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
