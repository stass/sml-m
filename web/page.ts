// page: the page as a visitor has it.  It runs the example that the visitor chose, the
// first one at first, as it ships or as the visitor changed it, and draws what the
// board's worker says of it.  The compiler's worker comes behind the first example.

import { madeBuilder, type Page as BuildersPage } from "./builder.ts";
import { madeConsole, saidIn, textOf, type Said } from "./console.ts";
import { madeDesk } from "./desk.ts";
import { madeFigures } from "./figures.ts";
import { madeHands, type Dial } from "./hands.ts";
import { madeInterstate75w } from "./interstate75w.ts";
import { madeWall } from "./led_wall.ts";
import { madeMicrobit } from "./microbit.ts";
import { madeOpening } from "./opening.ts";
import { constants, library, type Board, type Library, type Mark, type Part, type Placed } from "./page_tables.ts";
import { madePico } from "./pico.ts";
import type { Over, Picture } from "./picture.ts";
import { madePlayer, type Program } from "./player.ts";
import { madePrograms } from "./programs.ts";
import { madeSharing } from "./sharing.ts";
import { madeSeat } from "./seat.ts";
import { madeTeller } from "./teller.ts";
import { isTurn, named, show, unseenIn } from "./text.ts";
import type { Texts } from "./texts.ts";

const HINT = "Point at a pin, a part or a line of the project file.";
const WORDS: Readonly<Partial<Record<Part, string>>> = {
  light: "a light", button: "a button", potentiometer: "a knob", buzzer: "a buzzer", strip: "a strip of color LEDs",
  screen: "a screen", dht11: "a thermometer", dht22: "a thermometer", panel: "a panel of 64 by 32 LEDs",
  matrix: "a square of 25 LEDs",
};
const called = (part: Part): string => WORDS[part] ?? "nothing that this page draws";

const byId = (id: string): HTMLElement => document.getElementById(id)!;
const board = byId("board");
const go = byId("go") as HTMLButtonElement;
const over: Over = { buttons: [byId("key"), byId("other-key")], potentiometer: byId("grip") };
const out = byId("out");
// The time for which the page has been seen.  The board's stands still with it.
let seenFor = 0;
let seenSince = document.hidden ? undefined : performance.now();
const seen = (): number => seenFor + (seenSince === undefined ? 0 : performance.now() - seenSince);
function hide(hidden: boolean): void {
  seenFor = seen();
  seenSince = hidden ? undefined : performance.now();
  player.hide(hidden);
}
const teller = madeTeller({ now: seen, speak, list: (text) => show(byId("shows"), text) });
const console = madeConsole(out, teller);
const drawnOf = (name: Board): HTMLElement => board.querySelector(`[data-board="${name}"]`)!;
const pictures: Readonly<Record<Board, Picture>> = {
  pico: madePico(drawnOf("pico"), over),
  interstate75w: madeInterstate75w(drawnOf("interstate75w"), madeWall, over),
  microbit: madeMicrobit(drawnOf("microbit"), over),
};
// The board that is drawn, on which the program shown runs: at first the one that the site
// shows.
const FIRST = board.querySelector<HTMLElement>(".drawn:not([hidden])")!.dataset["board"] as Board;
let picture = pictures[FIRST];
const tabs = [...byId("tabs").querySelectorAll<HTMLButtonElement>("button")];

// A screen reader says each element that is put here, the same words again too.
function speak(text: string): void {
  const line = document.createElement("p");
  show(line, text);
  byId("voice").replaceChildren(line);
}

const said = (text: string): Said => ({ text, isOfBoard: false });
const linesIn = (text: string): string[] => text.split("\n").filter((line) => line !== "");

// What the button says and does follows from this alone.  A board that is broken stays
// so until the page is loaded again.
let state: "coming" | "builds" | "stopped" | "runs" | "broken" = "coming";
const isAtWork = (): boolean => state === "runs" || state === "builds";
function become(next: typeof state): void {
  if (state === "broken") return;
  state = next;
  // A button that is disabled in earnest loses the focus.
  go.setAttribute("aria-disabled", String(state === "coming" || state === "broken"));
  go.textContent = isAtWork() ? "Stop" : "Run";
  go.classList.toggle("on", isAtWork());
  picture.darken();
  teller.place([]);
}

// The program is not running, and why.
function rests(...lines: Said[]): void {
  become("stopped");
  console.printAfresh(lines);
}

let bench: readonly Placed[] = [];
let stands: readonly boolean[] = [];
function lay(placed: readonly Placed[]): void {
  bench = placed;
  stands = picture.place(bench);
  hands.place(bench, stands);
}

// The LEDs in rows and columns are one part on many contacts.
const nameOf = ({ part, contacts }: Placed): string =>
  (part === "matrix" ? called(part) : `${called(part)} on ${contacts.join(", ")}`);

// "a, b and c"
const listed = (names: readonly string[]): string =>
  names.length < 2 ? names.join("") : `${names.slice(0, -1).join(", ")} and ${names.at(-1)}`;

// Which parts the board has for the program, and which devices have none here.
function benchSaid(leftOut: number): Said[] {
  const parts = [...new Set(bench.filter((_, device) => stands[device]).map(nameOf))];
  const without = bench.filter((_, device) => !stands[device])
    .map(({ field, contacts }) => said(`${field}, on ${contacts.join(", ")}, has no part here.`));
  return [
    said(parts.length === 0 ? "Running." : `Running, with ${listed(parts)}.`), ...without,
    ...(leftOut === 0 ? [] : [said(`${leftOut} more have no part here.`)]),
  ];
}

// A worker of the page, which speaks until it is ended and not after.
function madeWorker<Message>(file: string, take: (message: Message) => void, fell: () => void, name = ""): Worker {
  const worker = new Worker(new URL(file, import.meta.url), { type: "module", name });
  worker.onmessage = ({ data }: MessageEvent<Message>) => take(data);
  worker.onerror = fell;
  return worker;
}
function end(worker: Worker | undefined): void {
  if (worker === undefined) return;
  worker.onmessage = null;
  worker.onerror = null;
  worker.terminate();
}

const seat = madeSeat<Worker>(FIRST, {
  made: (name) => madeWorker("board_worker.js", player.take, boardFell, name), ended: end, player: () => player,
});

// What smlmc said of the program that runs.
let ofBuild: readonly Said[] = [];
// Since when the program has waited for nothing; undefined once that is said of it.
let busySince: number | undefined;
let isBusySaid = false;

// Says once of a program that it has waited for nothing for a second.
function noteBusy(isBusy: boolean): void {
  const now = performance.now();
  busySince = isBusy ? busySince ?? now : undefined;
  if (isBusySaid || busySince === undefined || now - busySince < 1000) return;
  isBusySaid = true;
  console.print([said("Busy: the program has waited for nothing for a second.")]);
}

const player = madePlayer({
  send: (message) => seat.worker().postMessage(message),
  atFrame: (work) => void requestAnimationFrame(work),
  started(message) {
    lay(message.bench);
    teller.place(bench.map((placed, device) => ({ part: stands[device] && placed.width > 0 ? placed.part : "none", name: nameOf(placed) })));
    console.printAfresh([...ofBuild, ...benchSaid(message.leftOut)]);
    builder.load();
  },
  refused({ why, words, marks }) {
    const lines = linesIn(textOf(words)).map((text) => ({ text, isOfBoard: true }));
    rests(...(lines.length === 0 ? [said(`The board does not start this program (${why}).`)] : lines));
    showMistakes(marks);
    builder.load();
  },
  shown(message) {
    for (const { device, reading } of message.changes) {
      picture.show(device, reading);
      teller.show(device, reading);
    }
    console.print(saidIn(message));
    const faults = message.lines.flatMap(({ marks }) => marks);
    if (faults.length > 0) desk.mark(faults.slice(-1));
    noteBusy(message.activity === "busy");
  },
  silent: () => renewBoard("The board did not answer for a while and was reset. Press Run to start the program again."),
});

// Ends the board, and the next program makes another.
function renewBoard(why: string): void {
  seat.clear();
  if (state === "runs") rests(said(why));
}

// Where no board ever answered, none has come, or none can run here.
function boardFell(): void {
  const how = seat.fell();
  if (how === "none_runs") return broken();
  renewBoard(how === "not_come" ? "The board did not come. Press Run to ask for it again."
    : "The board failed at this program, which is a defect of this page, and was reset.");
}

// Draws the board of the program shown.  Another one's worker is of no use to it.
function draw(name: Board): void {
  if (name === seat.board()) return;
  lay([]);
  drawnOf(seat.board()).hidden = true;
  seat.change(name);
  picture = pictures[name];
  drawnOf(name).hidden = false;
  if (state !== "broken") console.printAfresh([said("The board is coming.")]);
}

const dial = (of: Dial["of"]): Dial =>
  ({ of, slider: byId(of) as HTMLInputElement, label: byId(`${of}-dial`), told: byId(`${of}-told`) });
const hands = madeHands({
  keys: over.buttons, knob: over.potentiometer, slider: byId("turn") as HTMLInputElement, label: byId("turning"),
  dials: [dial("temperature"), dial("humidity")],
  does(...what) {
    teller.hand();
    player.set(...what);
  },
  picture: { press: (button, down) => picture.press(button, down), turn: (share) => picture.turn(share) },
});

function ownStorage(): Storage | undefined {
  try {
    return localStorage;
  } catch {
    return undefined;
  }
}

// What there is to say of the signs in the texts that do not show.
function unseenSaid(): Said[] {
  const { program, project } = desk.texts();
  const unseen = [...new Set(unseenIn(`${program}\n${project}`).map(({ sign }) => sign))];
  return [
    ...(unseen.length === 0 ? [] : [said(`A red bar stands for a sign that does not show: ${unseen.slice(0, 8).map(named).join(", ")}${unseen.length > 8 ? ` and ${unseen.length - 8} more` : ""}.`)]),
    ...(unseen.some(isTurn) ? [said("One of them turns the text around: from there on in its line, the caret may stand at another letter than it seems.")] : []),
  ];
}

// The texts are what runs, so a change ends the program.
function changed(isKept: boolean): void {
  sharing.forget();
  if (!callOff()) return;
  const where = !isKept ? " This browser keeps no text for the page, so a reload loses it."
    : desk.link() !== undefined ? " This browser keeps your text with the link that you opened." : "";
  rests(said(`Changed. Press Run.${where}`), ...unseenSaid());
}

// The place for a program that comes in a link.
const SHARED = "shared";
const desk = madeDesk(tabs.map(({ dataset }) => dataset["example"]!).filter((name) => name !== SHARED), SHARED, {
  sheet: (name) => document.querySelector(`.sheet[data-of="${name}"]`)!,
  back: byId("back"),
  storage: ownStorage(),
  changed,
  replaced: () => choose(desk.name()),
  run: () => {
    if (state !== "coming") start();
  },
});

// Marks what an answer to Run is about, and brings its words into view.
function showMistakes(places: readonly Mark[]): void {
  desk.mark(places);
  out.scrollIntoView({ block: "nearest" });
}

const tabOf = (name: string): HTMLButtonElement => tabs.find(({ dataset }) => dataset["example"] === name)!;
// The board that each example is for, and the program that came in a link.
let boardOfLink: Board = FIRST;
const boardOf = (name: string): Board => (name === SHARED ? boardOfLink : tabOf(name).dataset["board"] as Board);

async function fetched(name: string): Promise<Uint8Array> {
  const answer = await fetch(new URL(name, import.meta.url));
  if (!answer.ok) throw new Error(`${name}: ${answer.status}`);
  return new Uint8Array(await answer.arrayBuffer());
}

const programs = madePrograms(async (name): Promise<Program> => {
  const [image, places] = await Promise.all(["img", "places"].map((kind) => fetched(`${name}.${kind}`)));
  const named = tabOf(name).dataset["libraries"]!.split(" ");
  return { image: image!, places: places!, libraries: (Object.keys(library) as Library[]).filter((name) => named.includes(name)) };
});

let compilerWorker: Worker | undefined;
// The versions are the first that wasm_of_ocaml's manual names for its modules.
const WITHOUT_COMPILER = "This browser cannot run the compiler, so here the examples run as they are. A changed program needs Chrome 119, Firefox 122 or Safari 18.2, on an iPhone iOS 18.2, or a later one; or smlmc on a computer.";
const GAVE_UP: Readonly<Record<Parameters<BuildersPage["gaveUp"]>[0], string>> = {
  deep: "The program is nested too deep for this page, or is too long a chain. smlmc on a computer goes further.",
  long: "The program takes too long to build in this page. smlmc on a computer takes the time that it needs.",
  defect: "The compiler failed at this program, which is a defect of the compiler. It is ready for another.",
  lost: "The compiler did not come. Press Run to ask for it again.",
};
const builder = madeBuilder({
  renew() {
    end(compilerWorker);
    compilerWorker = madeWorker("compiler_worker.js", builder.take, builder.fell);
  },
  send: (message) => compilerWorker!.postMessage(message),
  built({ said: words, ...program }) {
    ofBuild = linesIn(words).map(said);
    run(program);
  },
  failed({ said: words, marks }) {
    rests(...linesIn(words).map((text, i) => ({ text, isOfBoard: i === 0 })));
    showMistakes(marks);
  },
  gaveUp: (why) => rests(said(GAVE_UP[why])),
  unable() {
    desk.readOnly();
    show(byId("honest"), WITHOUT_COMPILER);
    if (state === "builds") rests(said(WITHOUT_COMPILER));
  },
});

// Ends what runs or is to run.  A broken board stays as it is, and false is given.
function callOff(): boolean {
  player.stop();
  builder.callOff();
  programs.callOff();
  desk.mark([]);
  ofBuild = [];
  return state !== "broken";
}

function run(program: Program): void {
  busySince = undefined;
  isBusySaid = false;
  become("runs");
  player.run(program, crypto.getRandomValues(new Uint32Array(1))[0]!);
}

// A text as its file has it.
const whole = (text: string): string => (text.endsWith("\n") ? text : `${text}\n`);
const bytesIn = (text: string): number => new TextEncoder().encode(text).length;

// The two texts of what is shown, or that they are too long.
function wholeTexts(): Texts | string {
  const { program, project } = desk.texts();
  const texts = { program: whole(program), project: whole(project) };
  return bytesIn(texts.program) <= constants.programBytes && bytesIn(texts.project) <= constants.projectBytes ? texts
    : `This page takes a program of ${constants.programBytes} bytes and a project file of ${constants.projectBytes}, and here is more.`;
}

const sharing = madeSharing({
  button: byId("share"), field: byId("link") as HTMLInputElement, told: byId("told"),
  address: () => location.href,
  texts() {
    const texts = wholeTexts();
    return typeof texts === "string" ? texts : { board: seat.board(), ...desk.texts() };
  },
});

// Builds what the visitor wrote, and runs it.
function build(): void {
  const texts = wholeTexts();
  if (typeof texts === "string") return rests(said(texts));
  become("builds");
  console.printAfresh([said(builder.isReady() ? "Building." : "The compiler is loading, and then it builds this.")]);
  builder.build({ name: desk.name(), ...texts });
}

function start(): void {
  if (!callOff()) return;
  if (!desk.isShipped()) return build();
  become("coming");
  programs.ask(desk.name(), run, () => rests(said("The program did not come. Press Run to ask for it again.")));
}

function stop(): void {
  callOff();
  rests(said("Stopped."));
}

function broken(): void {
  callOff();
  become("broken");
  console.printAfresh([said(DOES_NOT_RUN)]);
}

function choose(name: string): void {
  desk.choose(name);
  sharing.forget();
  draw(boardOf(name));
  lay([]);
  for (const tab of tabs) tab.setAttribute("aria-pressed", String(tab === tabOf(name)));
  for (const each of document.querySelectorAll<HTMLElement>("[data-of]")) {
    each.hidden = each.dataset["of"] !== name;
  }
  pointAt(undefined);
  if (desk.isShipped()) return start();
  // A text of the visitor's own waits for Run, and so does one that came in a link.
  if (!callOff()) return;
  rests(
    said(desk.isOfLink() ? "This program came in a link. Read it, then press Run." : "This is your own text. Press Run."),
    ...unseenSaid(),
  );
  builder.load();
}

const follow = madeOpening({
  fragment: () => location.hash.slice(1), shown: desk.link, last: desk.lastLink,
  hold(link, { board: name, ...texts }) {
    boardOfLink = name;
    desk.hold(link, texts);
    tabOf(SHARED).hidden = false;
  },
  show: () => choose(SHARED), begin: () => choose(desk.name()), say: sharing.say,
});
// A defect here leaves no text under which another would run.
const followed = (): Promise<void> => follow().catch(broken);

// The line of the project file and the part in the picture that a device joins are
// marked together.
function pointAt(device: number | undefined, words = HINT): void {
  const placed = device === undefined ? undefined : bench[device];
  const contact = placed?.contacts[0];
  picture.mark(device);
  show(byId("info"), contact === undefined ? words
    : `${placed!.field}: ${called(placed!.part)} on ${picture.described(contact)}`);
  desk.light(placed?.field);
}
board.addEventListener("pointerover", ({ target }) => {
  const under = target as Element;
  pointAt(picture.deviceAt(under), under.closest<SVGElement>("[data-says]")?.dataset["says"]);
});
const tools = byId("tools");
function pointAtKey(key: string | undefined): void {
  const device = bench.findIndex(({ field }) => field === key);
  pointAt(device < 0 ? undefined : device);
}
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

hide(document.hidden);
document.addEventListener("visibilitychange", () => hide(document.hidden));
setInterval(() => {
  player.second();
  if (!document.hidden) teller.second();
  builder.second();
}, 1000);
madeFigures(byId);
go.addEventListener("click", () => {
  if (isAtWork()) return stop();
  if (state !== "stopped") return;
  start();
  // Where the button stays in sight it is pressed far below the board too.
  if (getComputedStyle(go).position === "sticky") board.scrollIntoView({ block: "nearest" });
});
for (const tab of tabs) tab.addEventListener("click", () => choose(tab.dataset["example"]!));
addEventListener("hashchange", () => void followed());
// The address is followed first, and then what the visitor pressed before has the last word.
void followed().then(makeHeldPresses);
