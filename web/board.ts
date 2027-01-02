// board: the board that a page draws, as its worker has it: the WebAssembly module,
// the loop that runs a program in it, and the answers to the page's messages.
//
// It speaks only to answer: once for each run and each question, in their order.
// What changes between two questions waits in the module for the next.

import {
  constants, library, partByCode, showing, showingByCode, startByCode, takes,
  type Activity, type Change, type FromBoard, type Line, type Mark, type Part, type Placed, type RunMessage,
  type SetMessage, type Start, type ToBoard,
} from "./page_tables.ts";

// What the module exports of runtime/ports/page/page.h, which says what each does.
type Module = {
  memory: WebAssembly.Memory;
  room_for(bytes: number): number;
  project_room_for(bytes: number): number;
  // libraries: a bit for each that the program's project file names.
  start(chance: number, libraries: number): number;
  run(fuel: number): number;
  wake_time(): number;
  stop(): void;
  brightness(pin: number): number;
  pitch(pin: number): number;
  devices(): number;
  device_part(device: number): number;
  device_pin(device: number): number;
  device_contact(device: number): number;
  device_field(device: number): number;
  device_field_bytes(device: number): number;
  device_leds(device: number): number;
  device_colors(device: number): number;
  device_dots(device: number): number;
  device_state(device: number): number;
  // Takes the levels that the loudspeaker played since the last time, and gives their count.
  device_levels(device: number): number;
  levels_address(): number;
  // Not 0 where the part took the value.
  set(device: number, what: number, value: number): number;
  next_line(): number;
  line_address(): number;
  lines_lost(): number;
  line_cut(): number;
  words(): number;
  words_address(): number;
  // Of the line of the words that begins there: above 0 a line of the program, below 0
  // one of the project file.
  words_about(offset: number): number;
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

// What a part of the bench shows, with the reading that the page was told last.  Bytes of
// the module are there until its next call.  A reading of something that flows, as sound does,
// is what came since the one before: each that is not empty is news, the same bytes again too.
type Reading = { readonly device: number; readonly flows: boolean; readonly now: () => Change["reading"]; last: Change["reading"] };

const isSame = (one: Change["reading"], other: Change["reading"]): boolean =>
  typeof one === "number" || typeof other === "number" ? one === other
    : one.length === other.length && one.every((byte, i) => byte === other[i]);

const isNews = ({ flows, last }: Reading, now: Change["reading"]): boolean =>
  (flows && typeof now !== "number" ? now.length > 0 : !isSame(now, last));

const NEWLINE = 0x0a;
const utf8 = new TextDecoder("utf-8", { ignoreBOM: true });

// A number that a parameter of the module holds as it is.  Of any other, WebAssembly
// takes the low 32 bits.
const fitsSigned = (value: number): boolean => value === (value | 0);
const fitsUnsigned = (value: number): boolean => value === value >>> 0;

// Words of smlm as a line of a message, which has room for so many bytes, and what they
// are about, as the module tells it.
export function ofBoard(words: Uint8Array, about = 0): Line {
  const text = words.slice(0, constants.wordsBytes);
  const marks: Mark[] = about === 0 ? [] : [{ source: about > 0 ? "program" : "project", line: Math.abs(about), from: 0, to: 0 }];
  return { by: "board", text, cut: text.length < words.length, lost: 0, marks };
}

// A board of the module's bytes, which takes the page's messages.
export async function madeBoard(bytes: BufferSource, around: Around): Promise<Board> {
  // When the board was paused, if it is, and for how long in all before that.
  let pausedAt: number | undefined;
  let pausedFor = 0;
  const clock = (): number => (pausedAt ?? around.now()) - pausedFor;

  const { instance } = await WebAssembly.instantiate(bytes, { page: { clock } });
  const module = instance.exports as unknown as Module;

  let activity: Activity = "quiet";
  let readings: readonly Reading[] = [];
  // The words that a frame had no room for.
  let unsaid: Line[] = [];
  // The number of the loop's next turn.  A turn that is due under another is called off.
  let turn = 0;

  const bytesAt = (address: number, count: number): Uint8Array =>
    new Uint8Array(module.memory.buffer, address >>> 0, count);

  // Takes a turn when the program has something to do next.
  function awaitTurn(): void {
    const mine = ++turn;
    const wake = module.wake_time();
    if (wake === Infinity) return;
    const milliseconds = Math.ceil(Math.max(0, wake - clock()) / 1000);
    around.after(Math.min(milliseconds, LONGEST_WAIT_MS), () => {
      if (mine === turn) takeTurn();
    });
  }

  function takeTurn(): void {
    module.run(GRANT);
    const wake = module.wake_time();
    activity = wake === 0 ? "busy" : wake === Infinity ? "quiet" : "waits";
    awaitTurn();
  }

  function pause(): void {
    pausedAt ??= around.now();
    turn++;
  }

  function resume(): void {
    if (pausedAt === undefined) return;
    pausedFor += around.now() - pausedAt;
    pausedAt = undefined;
    awaitTurn();
  }

  function stop(): void {
    module.stop();
    activity = "quiet";
    readings = [];
    unsaid = [];
    turn++;
  }

  function handOver(bytes: Uint8Array, room: number): boolean {
    if (room !== 0) bytesAt(room, bytes.length).set(bytes);
    return room !== 0;
  }

  function start({ image, places, libraries, chance }: RunMessage): Start {
    stop();
    resume();
    if (!handOver(image, module.room_for(image.length))) return "no_memory";
    // Without the places the words are those for an image alone.
    handOver(places, module.project_room_for(places.length));
    const bits = libraries.reduce((sum, name) => sum | (1 << library[name].code), 0);
    return startByCode[module.start(chance, bits)] ?? "not_loaded";
  }

  // What smlm says of the program since the last time.
  function words(): Uint8Array {
    const count = module.words();
    return bytesAt(module.words_address(), count).slice();
  }

  // The same, a line at a time.
  function wordLines(): Line[] {
    const all = words();
    const lines: Line[] = [];
    for (let from = 0, end; (end = all.indexOf(NEWLINE, from)) >= 0; from = end + 1) {
      lines.push(ofBoard(all.subarray(from, end), module.words_about(from)));
    }
    return lines;
  }

  function contactOf(device: number): string {
    const rest = new Uint8Array(module.memory.buffer, module.device_contact(device) >>> 0);
    return utf8.decode(rest.subarray(0, rest.indexOf(0)));
  }

  function placed(device: number): Placed {
    const code = module.device_part(device);
    const shows = showingByCode[code];
    const { width, height } = shows === undefined ? { width: 0, height: 0 } : showing[shows];
    const part = partByCode[code] ?? "none";
    const leds = module.device_leds(device);
    // Of the rows and columns of LEDs the first shows them all, and each other one nothing.
    const isShown = part !== "matrix" || leds > 0;
    return {
      field: utf8.decode(bytesAt(module.device_field(device), module.device_field_bytes(device))),
      part, contacts: [contactOf(device)], width: part === "strip" ? leds : isShown ? width : 0, height: isShown ? height : 0,
    };
  }

  // What a part shows, and what it shows before a program acts.
  const colors = (device: number): Uint8Array => bytesAt(module.device_colors(device), 3 * module.device_leds(device));
  type Read = { readonly now: (device: number) => Change["reading"]; readonly first: (placed: Placed) => Change["reading"]; readonly flows?: true };
  const state: Read = { now: (device) => module.device_state(device), first: () => 0 };
  const levels = (device: number): Uint8Array => {
    const count = module.device_levels(device);
    return bytesAt(module.levels_address(), 2 * count);
  };
  const reads: Readonly<Partial<Record<Part, Read>>> = {
    light: { now: (device) => module.brightness(module.device_pin(device)), first: () => 0 },
    buzzer: { now: (device) => module.pitch(module.device_pin(device)), first: () => 0 },
    strip: { now: colors, first: ({ width }) => new Uint8Array(3 * width) },
    panel: { now: colors, first: ({ width, height }) => new Uint8Array(3 * width * height) },
    matrix: { now: colors, first: ({ width, height }) => new Uint8Array(3 * width * height) },
    screen: {
      now: (device) => bytesAt(module.device_dots(device), showing.screen.width * showing.screen.height),
      first: ({ width, height }) => new Uint8Array(width * height),
    },
    microphone: state,
    other_board: state,
    loudspeaker: { now: levels, first: () => new Uint8Array(0), flows: true },
  };

  function run(message: RunMessage): FromBoard {
    const why = start(message);
    if (why !== "started") {
      // The first line of the words says where, if any does.
      const { text, marks } = ofBoard(words(), module.words_about(0));
      return { message: "refused", run: message.run, why, words: text, marks };
    }
    const bench = Array.from({ length: module.devices() }, (_, device) => placed(device));
    readings = bench.flatMap((placed, device) => {
      const read = reads[placed.part];
      return read === undefined || placed.width === 0 ? [] : [{ device, flows: read.flows ?? false, now: () => read.now(device), last: read.first(placed) }];
    });
    takeTurn();
    // The module's bench has a place for each device that the board can give.
    return { message: "started", run: message.run, bench, leftOut: 0 };
  }

  // A hand's value for a part.  A program that waits for it goes on at once.
  function set({ device, what, value }: SetMessage): void {
    if (!fitsUnsigned(device) || !fitsSigned(value)) return;
    const taken = module.set(device, takes[what].code, value) !== 0;
    if (taken && pausedAt === undefined && module.wake_time() === 0) awaitTurn();
  }

  function changes(): Change[] {
    const changed: Change[] = [];
    for (const reading of readings) {
      const now = reading.now();
      if (!isNews(reading, now)) continue;
      reading.last = typeof now === "number" ? now : now.slice();
      changed.push({ device: reading.device, reading: reading.last, lost: 0 });
    }
    return changed;
  }

  // What was said, as many lines as a frame holds: the program's, and once those are
  // taken the board's words.  Where the board had no room for a line, the next says so,
  // or the frame.
  function said(): { lines: Line[]; lost: number } {
    const room = constants.frameLines;
    const lines = unsaid.splice(0, room);
    while (lines.length < room) {
      const count = module.next_line();
      const lost = module.lines_lost() >>> 0;
      if (count >= 0) {
        const text = bytesAt(module.line_address(), count).slice();
        lines.push({ by: "program", text, cut: module.line_cut() !== 0, lost, marks: [] });
        continue;
      }
      const [first, ...more] = wordLines();
      if (first === undefined) return { lines, lost };
      unsaid = [{ ...first, lost }, ...more];
      lines.push(...unsaid.splice(0, room - lines.length));
      break;
    }
    return { lines, lost: 0 };
  }

  return (message) => {
    switch (message.message) {
      case "run":
        return around.answer(run(message));
      case "ask":
        return around.answer({ message: "shown", run: message.run, activity, changes: changes(), ...said() });
      case "pause":
        return pause();
      case "resume":
        return resume();
      case "stop":
        return stop();
      case "set":
        return set(message);
    }
  };
}
