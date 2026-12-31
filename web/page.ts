// page: the page as a visitor has it.  It starts the board's worker, runs the example
// that the visitor chose, the first one at first, and draws what the worker says of it.

import { madeConsole, saidIn, textOf, type Said } from "./console.ts";
import { madeFigures } from "./figures.ts";
import { madeHands } from "./hands.ts";
import { madeMarks } from "./marks.ts";
import { library, type Library, type Part, type Placed } from "./page_tables.ts";
import { madePicture } from "./picture.ts";
import { madePlayer, type Program } from "./player.ts";
import { madePrograms } from "./programs.ts";
import { show } from "./text.ts";
import { canStand, type Placeable } from "./wiring.ts";

const HINT = "Point at a pin, a part or a line of the project file.";
const WORDS: Readonly<Record<Placeable, string>> = {
  light: "a light", button: "a button", potentiometer: "a knob", buzzer: "a buzzer",
};
const called = (part: Part): string => (canStand(part) ? WORDS[part] : "nothing that this page draws");

const byId = (id: string): HTMLElement => document.getElementById(id)!;
const board = byId("board");
const go = byId("go") as HTMLButtonElement;
const over = { button: byId("key"), potentiometer: byId("grip") };
const console = madeConsole(byId("out"));
const picture = madePicture(board, over);
const marks = madeMarks([...byId("levels").children]);
const tabs = [...byId("tabs").querySelectorAll<HTMLButtonElement>("button")];

const said = (text: string): Said => ({ text, isOfBoard: false });

// What the button says and does follows from this alone.  A board that is broken stays
// so until the page is loaded again.
let state: "coming" | "stopped" | "runs" | "broken" = "coming";
function become(next: typeof state): void {
  if (state === "broken") return;
  state = next;
  // A button that is disabled in earnest loses the focus.
  go.setAttribute("aria-disabled", String(state === "coming" || state === "broken"));
  go.textContent = state === "runs" ? "Stop" : "Run";
  go.classList.toggle("on", state === "runs");
  picture.darken();
  marks.reset();
}

let bench: readonly Placed[] = [];
let stands: readonly boolean[] = [];
function lay(placed: readonly Placed[]): void {
  bench = placed;
  stands = picture.place(bench);
  hands.place(bench, stands);
}

// "a, b and c"
const listed = (names: readonly string[]): string =>
  names.length < 2 ? names.join("") : `${names.slice(0, -1).join(", ")} and ${names.at(-1)}`;

// Which parts the board has for the program, and which devices have none here.
function benchSaid(leftOut: number): Said[] {
  const parts = bench.filter((_, device) => stands[device])
    .map(({ part, contacts }) => `${called(part)} on ${contacts.join(", ")}`);
  const without = bench.filter((_, device) => !stands[device])
    .map(({ field, contacts }) => said(`${field}, on ${contacts.join(", ")}, has no part here.`));
  return [
    said(parts.length === 0 ? "Running." : `Running, with ${listed(parts)}.`), ...without,
    ...(leftOut === 0 ? [] : [said(`${leftOut} more have no part here.`)]),
  ];
}

const worker = new Worker(new URL("board_worker.js", import.meta.url), { type: "module" });
const player = madePlayer({
  send: (message) => worker.postMessage(message),
  atFrame: (work) => void requestAnimationFrame(work),
  started(message) {
    lay(message.bench);
    // The board tells of a light once it is on.
    if (bench.some(({ part }) => part === "light")) marks.mark(false);
    console.printAfresh(benchSaid(message.leftOut));
  },
  refused({ why, words }) {
    become("stopped");
    const lines = textOf(words).split("\n").filter((line) => line !== "");
    console.printAfresh(lines.length === 0
      ? [said(`The board does not start this program (${why}).`)]
      : lines.map((text) => ({ text, isOfBoard: true })));
  },
  shown(message) {
    const light = bench.findIndex(({ part }) => part === "light");
    for (const { device, reading } of message.changes) {
      if (typeof reading !== "number") continue;
      picture.show(device, reading);
      if (device === light) marks.mark(reading >= 0.5);
    }
    console.print(saidIn(message));
  },
});
const hands = madeHands({
  key: over.button, knob: over.potentiometer, slider: byId("turn") as HTMLInputElement, label: byId("turning"),
  picture, does: player.set,
});

// The tab of the example that the visitor chose.
let chosen = tabs[0]!;

async function fetched(name: string): Promise<Uint8Array> {
  const answer = await fetch(new URL(name, import.meta.url));
  if (!answer.ok) throw new Error(`${name}: ${answer.status}`);
  return new Uint8Array(await answer.arrayBuffer());
}

const programs = madePrograms(async (name): Promise<Program> => {
  const [image, places] = await Promise.all(["img", "places"].map((kind) => fetched(`${name}.${kind}`)));
  const named = tabs.find(({ dataset }) => dataset["example"] === name)!.dataset["libraries"]!.split(" ");
  return { image: image!, places: places!, libraries: (Object.keys(library) as Library[]).filter((name) => named.includes(name)) };
});

function start(): void {
  if (state === "broken") return;
  player.stop();
  become("coming");
  programs.ask(chosen.dataset["example"]!, (program) => {
    become("runs");
    player.run(program, crypto.getRandomValues(new Uint32Array(1))[0]!);
  }, () => {
    become("stopped");
    console.printAfresh([said("The program did not come. Press Run to ask for it again.")]);
  });
}

function stop(): void {
  player.stop();
  become("stopped");
  console.printAfresh([said("Stopped.")]);
}

function broken(): void {
  programs.callOff();
  player.stop();
  become("broken");
  console.printAfresh([said("The board does not run here. Loading the page again may help; an old browser cannot run it.")]);
}

function choose(tab: HTMLButtonElement): void {
  chosen = tab;
  lay([]);
  for (const each of tabs) each.setAttribute("aria-pressed", String(each === tab));
  for (const each of document.querySelectorAll<HTMLElement>("[data-of]")) {
    each.hidden = each.dataset["of"] !== tab.dataset["example"];
  }
  pointAt(undefined);
  start();
}

// The line of the project file and the part in the picture that a device joins are
// marked together.
function pointAt(device: number | undefined, words = HINT): void {
  const placed = device === undefined ? undefined : bench[device];
  const contact = placed?.contacts[0];
  picture.mark(device);
  show(byId("info"), contact === undefined ? words
    : `${placed!.field}: ${called(placed!.part)} on ${picture.described(contact)}`);
  for (const line of document.querySelectorAll<HTMLElement>(".project [data-names]")) {
    line.classList.toggle("lit", contact !== undefined && line.dataset["names"] === contact);
  }
}
board.addEventListener("pointerover", ({ target }) => {
  const under = target as Element;
  pointAt(picture.deviceAt(under), under.closest<SVGElement>("[data-says]")?.dataset["says"]);
});
const tools = byId("tools");
tools.addEventListener("pointerover", ({ target }) => {
  const contact = (target as Element).closest<HTMLElement>("[data-names]")?.dataset["names"];
  const device = bench.findIndex(({ contacts }) => contact !== undefined && contacts.includes(contact));
  pointAt(device < 0 ? undefined : device);
});
for (const place of [board, tools]) place.addEventListener("pointerleave", () => pointAt(undefined));

worker.onmessage = ({ data }) => player.take(data);
worker.onerror = broken;
player.hide(document.hidden);
document.addEventListener("visibilitychange", () => player.hide(document.hidden));
madeFigures(byId);
go.addEventListener("click", () => {
  if (state === "runs") stop();
  else if (state === "stopped") start();
});
for (const tab of tabs) tab.addEventListener("click", () => choose(tab));
choose(chosen);
