// page: the page as a visitor has it.  It starts the board's worker, runs the first
// example and draws what the worker says of it.

import { madeConsole, saidIn } from "./console.ts";
import { madeFigures } from "./figures.ts";
import { madeMarks } from "./marks.ts";
import type { Placed } from "./page_tables.ts";
import { madePicture } from "./picture.ts";
import { madePlayer } from "./player.ts";
import { show } from "./text.ts";

const FIRST = "blink.img";
const HINT = "Point at a pin, the light or a line of the project file.";

const byId = (id: string): HTMLElement => document.getElementById(id)!;
const board = byId("board");
const project = byId("project");
const go = byId("go") as HTMLButtonElement;
const console = madeConsole(byId("out"));
const picture = madePicture(board);
const marks = madeMarks([...byId("levels").children]);

// What the button says and does follows from this alone.  A board that is broken stays
// so until the page is loaded again.
let state: "coming" | "stopped" | "runs" | "broken" = "coming";
function become(next: typeof state): void {
  if (state === "broken") return;
  state = next;
  go.disabled = state === "coming" || state === "broken";
  go.textContent = state === "runs" ? "Stop" : "Run";
  go.classList.toggle("on", state === "runs");
  picture.darken();
  marks.reset();
}

let bench: readonly Placed[] = [];

const worker = new Worker(new URL("board_worker.js", import.meta.url), { type: "module" });
const player = madePlayer({
  send: (message) => worker.postMessage(message),
  atFrame: (work) => void requestAnimationFrame(work),
  started(message) {
    bench = message.bench;
    picture.place(bench);
    const lights = bench.flatMap(({ contacts }) => contacts);
    console.printAfresh(lights.length === 0 ? "Running." : `Running, with a light on ${lights.join(", ")}.`);
  },
  refused({ why }) {
    become("stopped");
    console.printAfresh(`The board does not start this program (${why}).`);
  },
  shown(message) {
    for (const { device, reading } of message.changes) {
      if (typeof reading !== "number") continue;
      picture.lighten(device, reading);
      if (device === 0) marks.mark(reading >= 0.5);
    }
    console.print(saidIn(message));
  },
});

function run(image: Uint8Array): void {
  become("runs");
  player.run(image, crypto.getRandomValues(new Uint32Array(1))[0]!);
}

function stop(): void {
  player.stop();
  become("stopped");
  console.printAfresh("Stopped.");
}

function broken(): void {
  player.stop();
  become("broken");
  console.printAfresh("The board does not run here. Loading the page again may help; an old browser cannot run it.");
}

async function begin(): Promise<void> {
  const answer = await fetch(new URL(FIRST, import.meta.url));
  if (!answer.ok) throw new Error(`${FIRST}: ${answer.status}`);
  const image = new Uint8Array(await answer.arrayBuffer());
  if (state === "broken") return;
  go.addEventListener("click", () => (state === "runs" ? stop() : run(image)));
  run(image);
}

// The line of the project file and the light in the picture that a contact joins are
// marked together.
function point(contact: string | undefined, words: string): void {
  show(byId("info"), words);
  for (const line of project.querySelectorAll<HTMLElement>("[data-names]")) {
    line.classList.toggle("lit", contact !== undefined && line.dataset["names"] === contact);
  }
  board.querySelector("#light")!.classList.toggle("lit", contact !== undefined);
}
function pointAt(contact: string | undefined, words = HINT): void {
  const isHeld = bench.some(({ contacts }) => contact !== undefined && contacts.includes(contact));
  if (contact !== undefined && isHeld) point(contact, `a light on ${picture.described(contact)}`);
  else point(undefined, words);
}
board.addEventListener("pointerover", ({ target }) => {
  const under = target as Element;
  const named = under.closest<SVGElement>("[data-says]");
  const lights = under.closest("#light") === null ? undefined : bench[0]?.contacts[0];
  pointAt(lights ?? named?.dataset["contact"], named?.dataset["says"]);
});
project.addEventListener("pointerover", ({ target }) =>
  pointAt((target as Element).closest<HTMLElement>("[data-names]")?.dataset["names"]));
for (const place of [board, project]) place.addEventListener("pointerleave", () => pointAt(undefined));
pointAt(undefined);

worker.onmessage = ({ data }) => player.take(data);
worker.onerror = broken;
player.hide(document.hidden);
document.addEventListener("visibilitychange", () => player.hide(document.hidden));
madeFigures(byId);
begin().catch(broken);
