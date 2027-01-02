// page: the landing page.  It holds the player, the list of examples to choose from, the
// link that a program is shared by, and the three figures below.

import { madeFigures } from "./figures.ts";
import { madeOpening } from "./opening.ts";
import { madePlayer } from "./player.ts";
import { madeSharing } from "./sharing.ts";
import { SHARED } from "./texts.ts";

const byId = (id: string): HTMLElement => document.getElementById(id)!;
const tabs = [...byId("tabs").querySelectorAll<HTMLButtonElement>("button")];
const tabOf = (name: string): HTMLButtonElement => tabs.find(({ dataset }) => dataset["example"] === name)!;

// What was said of a link is of no use once the texts are others.
const player = madePlayer({
  begins: "when_chosen", info: byId("info"), honest: byId("honest"), changed: () => sharing.forget(),
});

const sharing = madeSharing({
  button: byId("share"), field: byId("link") as HTMLInputElement, told: byId("told"),
  address: () => location.href, texts: player.texts,
});

function choose(name: string): void {
  for (const each of document.querySelectorAll<HTMLElement>("[data-of]")) each.hidden = each.dataset["of"] !== name;
  player.choose(name);
  for (const tab of tabs) tab.setAttribute("aria-pressed", String(tab === tabOf(name)));
}

const follow = madeOpening({
  fragment: () => location.hash.slice(1), shown: player.link, last: player.lastLink,
  hold(link, held) {
    player.hold(link, held);
    tabOf(SHARED).hidden = false;
  },
  show: () => choose(SHARED), begin: () => choose(player.name()), say: sharing.say,
});
// A defect here leaves no text under which another would run.
const followed = (): Promise<void> => follow().catch(player.fail);

madeFigures(byId);
for (const tab of tabs) tab.addEventListener("click", () => choose(tab.dataset["example"]!));
addEventListener("hashchange", () => void followed());
// The address is followed first, and then what the visitor pressed before has the last word.
void followed().then(makeHeldPresses);
