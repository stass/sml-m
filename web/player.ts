// player: what runs programs in a page: the editors, Run, the drawn board and what is
// said below it.  A page holds one.  The programs, each in a sheet of its own, and the boards
// are in the page's text, where the site's build has put them with every element that is
// looked for here (build/player.ts).

import { benchSaid, nameOf } from "./bench_words.ts";
import { madeBuilder, type Page as BuildersPage } from "./builder.ts";
import { madeConsole, saidIn, textOf, type Said } from "./console.ts";
import { madeDesk } from "./desk.ts";
import { madeHands, type Dial } from "./hands.ts";
import { madeInterstate75w } from "./interstate75w.ts";
import { madeWall } from "./led_wall.ts";
import type { Linked } from "./link.ts";
import { madeMicrobit } from "./microbit.ts";
import { constants, library, type Board, type Library, type Mark, type Placed } from "./page_tables.ts";
import { madePico } from "./pico.ts";
import type { Over, Picture } from "./picture.ts";
import { madePointer } from "./pointer.ts";
import { madePrograms } from "./programs.ts";
import { madeRuns, type Program } from "./runs.ts";
import { madeSeat } from "./seat.ts";
import { madeTeller } from "./teller.ts";
import { isTurn, named, show, unseenIn } from "./text.ts";
import { fileOf, SHARED, type Texts } from "./texts.ts";
import { end, madeWorker } from "./workers.ts";

export type Page = {
  // When the compiler comes, which is most of what a visitor can load: once the board has
  // answered to the first program, or once a text is not the one that ships.
  compiler: "behind_first_program" | "at_first_change";
  // Other texts are shown than before, those of another program or changed ones, or none can
  // be changed any more.
  changed(): void;
};

export type Player = {
  // The program that is shown.  Until one is chosen that is the one that the visitor
  // changed last of this page's, or the first, and nothing of a board is asked for.
  name(): string;
  // Shows the program.  One that ships runs at once.  A text of the visitor's own, and one
  // that came in a link, waits for Run.
  choose(name: string): void;
  // What puts the visitor's text of the program shown in the place of this one's too, to be
  // chosen then; nothing where there is none, or where this one has a text of the visitor's.
  carry(name: string): (() => void) | undefined;
  // The texts shown, with their board, or why they are more than this page takes.
  texts(): Linked | string;
  // Puts a link's program in the place that the page has for one, which is called SHARED,
  // or what the visitor made of it before.  A page without that place opens no link.
  hold(link: string, held: Linked): void;
  // The link of the program shown, if it came in one, and the link whose program the
  // visitor changed last.
  link(): string | undefined;
  lastLink(): string | undefined;
  // The page has failed: nothing runs until it is loaded again.
  fail(): void;
};

// The versions are the first that wasm_of_ocaml's manual names for its modules.
const WITHOUT_COMPILER = "This browser cannot run the compiler, so here the programs run as they are. A changed program needs Chrome 119, Firefox 122 or Safari 18.2, on an iPhone iOS 18.2, or a later one; or smlmc on a computer.";
const GAVE_UP: Readonly<Record<Parameters<BuildersPage["gaveUp"]>[0], string>> = {
  deep: "The program is nested too deep for this page, or is too long a chain. smlmc on a computer goes further.",
  long: "The program takes too long to build in this page. smlmc on a computer takes the time that it needs.",
  defect: "The compiler failed at this program, which is a defect of the compiler. It is ready for another.",
  lost: "The compiler did not come. Press Run to ask for it again.",
};

const PICTURES: Readonly<Record<Board, (drawn: HTMLElement, over: Over) => Picture>> = {
  pico: madePico,
  interstate75w: (drawn, over) => madeInterstate75w(drawn, madeWall, over),
  microbit: madeMicrobit,
};

const byId = (id: string): HTMLElement => document.getElementById(id)!;
const said = (text: string): Said => ({ text, isOfBoard: false });
const linesIn = (text: string): string[] => text.split("\n").filter((line) => line !== "");

// A text as its file has it.
const whole = (text: string): string => (text.endsWith("\n") ? text : `${text}\n`);
const bytesIn = (text: string): number => new TextEncoder().encode(text).length;

// The time for which the page has been seen.  The board's stands still with it.
function madeSeenTime(): { now(): number; hide(hidden: boolean): void } {
  let before = 0;
  let since = document.hidden ? undefined : performance.now();
  const now = (): number => before + (since === undefined ? 0 : performance.now() - since);
  return {
    now,
    hide(hidden) {
      before = now();
      since = hidden ? undefined : performance.now();
    },
  };
}

// A screen reader says each element that is put here, the same words again too.
function speak(text: string): void {
  const line = document.createElement("p");
  show(line, text);
  byId("voice").replaceChildren(line);
}

function ownStorage(): Storage | undefined {
  try {
    return localStorage;
  } catch {
    return undefined;
  }
}

// What there is to say of the signs in the texts that do not show.
function unseenSaid({ program, project }: Texts): Said[] {
  const unseen = [...new Set(unseenIn(`${program}\n${project}`).map(({ sign }) => sign))];
  return [
    ...(unseen.length === 0 ? [] : [said(`A red bar stands for a sign that does not show: ${unseen.slice(0, 8).map(named).join(", ")}${unseen.length > 8 ? ` and ${unseen.length - 8} more` : ""}.`)]),
    ...(unseen.some(isTurn) ? [said("One of them turns the text around: from there on in its line, the caret may stand at another letter than it seems.")] : []),
  ];
}

// A file of the site, whose addresses are told from where the page's code lies, and not from
// where a page does.
async function fetched(name: string): Promise<Uint8Array> {
  const answer = await fetch(new URL(name, import.meta.url));
  if (!answer.ok) throw new Error(`${name}: ${answer.status}`);
  return new Uint8Array(await answer.arrayBuffer());
}

export function madePlayer(page: Page): Player {
  const board = byId("board");
  const go = byId("go") as HTMLButtonElement;
  const out = byId("out");
  const over: Over = { buttons: [byId("key"), byId("other-key")], potentiometer: byId("grip") };
  // Each board that the page draws, and each program that it has.
  const drawings = new Map([...board.querySelectorAll<HTMLElement>(".drawn")].map((drawn) => {
    const name = drawn.dataset["board"] as Board;
    return [name, { drawn, picture: PICTURES[name](drawn, over) }] as const;
  }));
  const sheets = new Map([...document.querySelectorAll<HTMLElement>(".sheet")].map((sheet) => [sheet.dataset["of"]!, sheet] as const));

  const seen = madeSeenTime();
  const teller = madeTeller({ now: seen.now, speak, list: (text) => show(byId("shows"), text) });
  const console = madeConsole(out, teller);

  const runs = madeRuns({
    send: (message) => seat.worker().postMessage(message),
    atFrame: (work) => void requestAnimationFrame(work),
    started(message) {
      lay(message.bench);
      teller.place(bench.map((placed, device) => ({ part: stands[device] && placed.width > 0 ? placed.part : "none", name: nameOf(placed) })));
      console.printAfresh([...ofBuild, ...benchSaid(bench, stands, message.leftOut).map(said)]);
      loadCompiler("behind_first_program");
    },
    refused({ why, words, marks }) {
      const lines = linesIn(textOf(words)).map((text) => ({ text, isOfBoard: true }));
      rests(...(lines.length === 0 ? [said(`The board does not start this program (${why}).`)] : lines));
      showMistakes(marks);
      loadCompiler("behind_first_program");
    },
    shown(message) {
      for (const { device, reading } of message.changes) {
        picture().show(device, reading);
        teller.show(device, reading);
      }
      console.print(saidIn(message));
      const faults = message.lines.flatMap(({ marks }) => marks);
      if (faults.length > 0) desk.mark(faults.slice(-1));
      noteBusy(message.activity === "busy");
    },
    silent: () => renewBoard("The board did not answer for a while and was reset. Press Run to start the program again."),
  });

  // The board that is drawn, on which the program shown runs: at first the one that the site
  // shows.
  const first = [...drawings].find(([, { drawn }]) => !drawn.hidden)![0];
  const seat = madeSeat<Worker>(first, {
    made: (name) => madeWorker("board_worker.js", runs.take, boardFell, name), ended: end, runs: () => runs,
  });
  const picture = (): Picture => drawings.get(seat.board())!.picture;

  // Ends the board, and the next program makes another.
  function renewBoard(why: string): void {
    seat.clear();
    if (state === "runs") rests(said(why));
  }

  // Where no board ever answered, none has come, or none can run here.
  function boardFell(): void {
    const how = seat.fell();
    if (how === "none_runs") return fail();
    renewBoard(how === "not_come" ? "The board did not come. Press Run to ask for it again."
      : "The board failed at this program, which is a defect of this page, and was reset.");
  }

  // Draws the board of the program shown.  Another one's worker is of no use to it.
  function draw(name: Board): void {
    if (name === seat.board()) return;
    lay([]);
    drawings.get(seat.board())!.drawn.hidden = true;
    seat.change(name);
    drawings.get(name)!.drawn.hidden = false;
    if (state !== "broken") console.printAfresh([said("The board is coming.")]);
  }

  let bench: readonly Placed[] = [];
  let stands: readonly boolean[] = [];
  function lay(placed: readonly Placed[]): void {
    bench = placed;
    stands = picture().place(bench);
    hands.place(bench, stands);
  }

  const dial = (of: Dial["of"]): Dial =>
    ({ of, slider: byId(of) as HTMLInputElement, label: byId(`${of}-dial`), told: byId(`${of}-told`) });
  const hands = madeHands({
    keys: over.buttons, knob: over.potentiometer, slider: byId("turn") as HTMLInputElement, label: byId("turning"),
    dials: [dial("temperature"), dial("humidity")],
    does(...what) {
      teller.hand();
      runs.set(...what);
    },
    picture: { press: (button, down) => picture().press(button, down), turn: (share) => picture().turn(share) },
  });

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
    picture().darken();
    teller.place([]);
  }

  // The program is not running, and why.
  function rests(...lines: Said[]): void {
    become("stopped");
    console.printAfresh(lines);
  }

  const desk = madeDesk([...sheets.keys()], {
    sheet: (name) => sheets.get(name)!,
    back: byId("back"),
    storage: ownStorage(),
    changed,
    replaced: () => choose(desk.name()),
    run: () => {
      if (state !== "coming") start();
    },
  });

  // The texts are what runs, so a change ends the program.
  function changed(isKept: boolean): void {
    page.changed();
    if (!callOff()) return;
    loadCompiler("at_first_change");
    const where = !isKept ? " This browser keeps no text for the page, so a reload loses it."
      : desk.link() !== undefined ? " This browser keeps your text with the link that you opened." : "";
    rests(said(`Changed. Press Run.${where}`), ...unseenSaid(desk.texts()));
  }

  // Marks what an answer to Run is about, and brings its words into view.
  function showMistakes(places: readonly Mark[]): void {
    desk.mark(places);
    out.scrollIntoView({ block: "nearest" });
  }

  // The board that each program is for, that of a link's program too once one is held.
  const boardOf = new Map([...sheets].map(([name, { dataset }]) => [name, (dataset["board"] ?? first) as Board]));

  const programs = madePrograms(async (name): Promise<Program> => {
    const [image, places] = await Promise.all(["img", "places"].map((kind) => fetched(`${name}.${kind}`)));
    const named = sheets.get(name)!.dataset["libraries"]!.split(" ");
    return { image: image!, places: places!, libraries: (Object.keys(library) as Library[]).filter((name) => named.includes(name)) };
  });

  // What smlmc said of the program that runs.
  let ofBuild: readonly Said[] = [];
  let compilerWorker: Worker | undefined;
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
      page.changed();
      show(byId("honest"), WITHOUT_COMPILER);
      // A text that was changed already would wait for a Run that builds nothing.
      if (state === "builds" || (state === "stopped" && !desk.isShipped())) rests(said(WITHOUT_COMPILER));
    },
  });
  function loadCompiler(when: Page["compiler"]): void {
    if (when === page.compiler) builder.load();
  }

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

  // Ends what runs or is to run.  A broken board stays as it is, and false is given.
  function callOff(): boolean {
    runs.stop();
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
    runs.run(program, crypto.getRandomValues(new Uint32Array(1))[0]!);
  }

  // The two texts of what is shown, or that they are too long.
  function wholeTexts(): Texts | string {
    const { program, project } = desk.texts();
    const texts = { program: whole(program), project: whole(project) };
    return bytesIn(texts.program) <= constants.programBytes && bytesIn(texts.project) <= constants.projectBytes ? texts
      : `This page takes a program of ${constants.programBytes} bytes and a project file of ${constants.projectBytes}, and here is more.`;
  }

  // Builds what the visitor wrote, and runs it.
  function build(): void {
    const texts = wholeTexts();
    if (typeof texts === "string") return rests(said(texts));
    become("builds");
    console.printAfresh([said(builder.isReady() ? "Building." : "The compiler is loading, and then it builds this.")]);
    builder.build({ name: fileOf(desk.name()), ...texts });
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

  function fail(): void {
    callOff();
    become("broken");
    console.printAfresh([said(DOES_NOT_RUN)]);
  }

  function choose(name: string): void {
    desk.choose(name);
    page.changed();
    draw(boardOf.get(name)!);
    lay([]);
    for (const each of document.querySelectorAll<HTMLElement>("[data-of]")) {
      each.hidden = each.dataset["of"] !== name;
    }
    pointAtNothing();
    if (desk.isShipped()) return start();
    // A text of the visitor's own waits for Run, and so does one that came in a link.
    if (!callOff()) return;
    rests(
      said(desk.isOfLink() ? "This program came in a link. Read it, then press Run." : "This is your own text. Press Run."),
      ...unseenSaid(desk.texts()),
    );
    builder.load();
  }

  const pointAtNothing = madePointer({ board, tools: byId("tools"), info: byId("info"), desk, bench: () => bench, picture });

  function hide(): void {
    seen.hide(document.hidden);
    runs.hide(document.hidden);
  }
  hide();
  document.addEventListener("visibilitychange", hide);
  setInterval(() => {
    runs.second();
    if (!document.hidden) teller.second();
    builder.second();
  }, 1000);
  go.addEventListener("click", () => {
    if (isAtWork()) return stop();
    if (state !== "stopped") return;
    start();
    // Where the button stays in sight it is pressed far below the board too.
    if (getComputedStyle(go).position === "sticky") board.scrollIntoView({ block: "nearest" });
  });

  return {
    name: desk.name,
    choose,
    carry: desk.carry,
    texts() {
      const texts = wholeTexts();
      return typeof texts === "string" ? texts : { board: seat.board(), ...desk.texts() };
    },
    hold(link, { board: name, ...texts }) {
      boardOf.set(SHARED, name);
      desk.hold(link, texts);
    },
    link: desk.link,
    lastLink: desk.lastLink,
    fail,
  };
}
