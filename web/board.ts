// board: the board that a page draws, as its worker has it: the WebAssembly module,
// the loop that runs a program in it, and the answers to the page's messages.
//
// It speaks only to answer: once for each run and each question, in their order.
// What changes between two questions waits in the module for the next.

import { contacts } from "./contacts.ts";
import {
  constants, level, showing, startByCode,
  type Activity, type Change, type FromBoard, type Line, type Placed, type Start, type ToBoard,
} from "./page_tables.ts";

// What the module exports of runtime/ports/page/page.h, which says what each does.
type Module = {
  memory: WebAssembly.Memory;
  room_for(bytes: number): number;
  // libraries: a bit for each that the program's project file names (spec/page).
  start(chance: number, libraries: number): number;
  run(fuel: number): number;
  wake_time(): number;
  stop(): void;
  level(pin: number): number;
  brightness(pin: number): number;
  next_line(): number;
  line_address(): number;
  lines_lost(): number;
  line_cut(): number;
};

export type Around = {
  // Microseconds from some start.  It never goes back.
  now(): number;
  // Does work once, after at least so many milliseconds, and after the messages that
  // are here by then.
  after(milliseconds: number, work: () => void): void;
  answer(message: FromBoard): void;
};

export type Board = (message: ToBoard) => void;

// The fuel of one run: from one to three milliseconds of work on a desk computer.
const GRANT = 500_000;
// The longest that a browser's timer waits.  A longer wait goes on behind it.
const LONGEST_WAIT_MS = 2 ** 31 - 1;

type Light = { readonly pin: number; brightness: number };

// A board of the module's bytes, which takes the page's messages.
export async function madeBoard(bytes: BufferSource, around: Around): Promise<Board> {
  // When the board was paused, if it is, and for how long in all before that.
  let pausedAt: number | undefined;
  let pausedFor = 0;
  const clock = (): number => (pausedAt ?? around.now()) - pausedFor;

  const { instance } = await WebAssembly.instantiate(bytes, { page: { clock } });
  const module = instance.exports as unknown as Module;

  let activity: Activity = "quiet";
  let lights: readonly Light[] = [];
  // The number of the loop's next turn.  A turn that is due under another is called off.
  let turn = 0;

  const bytesAt = (address: number, count: number): Uint8Array =>
    new Uint8Array(module.memory.buffer, address >>> 0, count);

  function nextTurn(microseconds: number): void {
    const mine = ++turn;
    around.after(Math.min(Math.ceil(microseconds / 1000), LONGEST_WAIT_MS), () => {
      if (mine === turn) takeTurn();
    });
  }

  function takeTurn(): void {
    module.run(GRANT);
    const wake = module.wake_time();
    activity = wake === 0 ? "busy" : wake === Infinity ? "quiet" : "waits";
    if (activity !== "quiet") nextTurn(Math.max(0, wake - clock()));
  }

  function pause(): void {
    pausedAt ??= around.now();
    turn++;
  }

  function resume(): void {
    if (pausedAt === undefined) return;
    pausedFor += around.now() - pausedAt;
    pausedAt = undefined;
    if (activity !== "quiet") nextTurn(0);
  }

  function stop(): void {
    module.stop();
    activity = "quiet";
    lights = [];
    turn++;
  }

  function start(image: Uint8Array, chance: number): Start {
    stop();
    resume();
    const room = module.room_for(image.length);
    if (room === 0) return "no_memory";
    bytesAt(room, image.length).set(image);
    return startByCode[module.start(chance, 0)] ?? "not_loaded";
  }

  // A light on each pin that the program drives, whatever device the module tells of on
  // it, so the fields have no names here.  A pin is driven once its
  // process has opened it, so this is asked behind the first turn.  A pin that is first
  // driven later has no light.
  function bench(): Placed[] {
    const driven = Object.entries(contacts).filter(([, pin]) => module.level(pin) !== level.released.code);
    lights = driven.map(([, pin]) => ({ pin, brightness: 0 }));
    const { width, height } = showing.light;
    return driven.map(([contact]) => ({ field: "", part: "light", contacts: [contact], width, height }));
  }

  function run(number: number, image: Uint8Array, chance: number): FromBoard {
    const why = start(image, chance);
    if (why !== "started") return { message: "refused", run: number, why, words: new Uint8Array(), marks: [] };
    takeTurn();
    return { message: "started", run: number, bench: bench(), leftOut: 0 };
  }

  function changes(): Change[] {
    const changed: Change[] = [];
    lights.forEach((light, device) => {
      const brightness = module.brightness(light.pin);
      if (brightness !== light.brightness) changed.push({ device, reading: brightness, lost: 0 });
      light.brightness = brightness;
    });
    return changed;
  }

  // The lines that the program said, as many as a frame holds, and how many the board
  // had no room for behind the last of them.
  function said(): { lines: Line[]; lost: number } {
    const lines: Line[] = [];
    while (lines.length < constants.frameLines) {
      const count = module.next_line();
      const lost = module.lines_lost() >>> 0;
      if (count < 0) return { lines, lost };
      const text = bytesAt(module.line_address(), count).slice();
      lines.push({ by: "program", text, cut: module.line_cut() !== 0, lost, marks: [] });
    }
    return { lines, lost: 0 };
  }

  return (message) => {
    switch (message.message) {
      case "run":
        return around.answer(run(message.run, message.image, message.chance));
      case "ask":
        return around.answer({ message: "shown", run: message.run, activity, changes: changes(), ...said() });
      case "pause":
        return pause();
      case "resume":
        return resume();
      case "stop":
        return stop();
      case "set":
        // No part that is on this bench takes a value.
        return;
    }
  };
}
