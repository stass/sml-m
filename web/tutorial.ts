// tutorial: a page of the guide with a board in it.  Each step of its text is a program of
// the player's, which stands beside the text on a wide screen and in the step that was
// chosen on a narrow one.  Without this script the page is its text, and shows no control.

import { madePlayer } from "./player.ts";

const byId = (id: string): HTMLElement => document.getElementById(id)!;
const aside = byId("player");
const beside = aside.parentElement!;
const toBoard = byId("to-board");
// As guide.css has it.
const isWide = matchMedia("(min-width: 901px) and (min-height: 640px)");

// A step in the text: its program, the buttons below it and what the player calls it.
const steps = [...document.querySelectorAll<HTMLElement>("[data-step]")].map((element) => ({
  element,
  name: element.dataset["step"]!,
  ways: element.querySelector<HTMLElement>(".ways")!,
  tryIt: element.querySelector<HTMLElement>(".do")!,
  carry: element.querySelector<HTMLElement>(".carry")!,
}));

const player = madePlayer({
  compiler: "at_first_change",
  changed() {
    for (const { name, carry } of steps) carry.hidden = player.carry(name) === undefined;
  },
});

// Puts the player where its program stands, and says there that it is on the board.
function settle(): void {
  for (const { element, name, ways } of steps) {
    const isShown = name === player.name();
    element.classList.toggle("shown", isShown);
    ways.hidden = isShown;
    const place = isWide.matches ? beside : element;
    if (isShown && aside.parentElement !== place) move(place);
  }
}

// What is moved loses the focus, which a reader who types there has to keep.
function move(place: HTMLElement): void {
  const focused = document.activeElement as HTMLElement | null;
  const isInside = aside.contains(focused);
  place.append(aside);
  if (isInside) focused!.focus({ preventScroll: true });
}

function choose(name: string): void {
  player.choose(name);
  settle();
}

// The reader asks for a step.  The text above it may have lost the player.
function take(name: string): void {
  isBegun = true;
  choose(name);
  aside.focus({ preventScroll: true });
  if (!isWide.matches) aside.scrollIntoView({ block: "start", behavior: "instant" });
}

for (const { name, tryIt, carry } of steps) {
  tryIt.addEventListener("click", () => take(name));
  carry.addEventListener("click", () => {
    player.carry(name)?.();
    take(name);
  });
}

// The board is asked for once it comes into sight, and begins by itself.
let isBegun = false;
new IntersectionObserver((seen) => {
  const isSeen = seen.at(-1)!.isIntersecting;
  toBoard.hidden = isSeen;
  if (!isSeen || isBegun) return;
  isBegun = true;
  choose(player.name());
}).observe(aside);

aside.hidden = false;
settle();
isWide.addEventListener("change", settle);
makeHeldPresses();
