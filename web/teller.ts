// teller: what the board does as text, for a visitor who does not see it: what the parts
// show now, to be read at any time, and what is new, for a screen reader to say no faster
// than a person can follow.

import { otherByCode, type Change, type Other, type Part } from "./page_tables.ts";

type Reading = Change["reading"];

// What stands for a device of the bench, with its name, as "a light on GP15", or no part
// where the picture has none.
export type Named = { readonly part: Part; readonly name: string };

export type Teller = {
  // The devices of the program that has started, or none once it has ended.
  place(devices: readonly Named[]): void;
  show(device: number, reading: Reading): void;
  // The page's own words, which are said at once and in place of all that waits.
  say(lines: readonly string[]): void;
  // What the program and the board said.
  wrote(lines: readonly string[]): void;
  // A hand did something, and what changes by it is news.
  hand(): void;
  // To be called each second.
  second(): void;
};

export type Page = {
  // In milliseconds, without the time in which nobody sees the page and the board rests.
  now(): number;
  // Has a screen reader say it.
  speak(text: string): void;
  // Shows it at the place where it can be read at any time.
  list(text: string): void;
};

// How long a voice takes for a letter, and what it leaves free behind each saying.
const LETTER_MS = 70;
const PAUSE_MS = 1500;
// What has changed so many times, with never this long between, goes on changing: that is
// said once, and not each change.  A few changes at once are no such row.
const IN_A_ROW = 3;
const LASTS_MS = 2000;
const REST_MS = 5000;
// The lines of what was said that a voice reads.  The rest stands in the page.
const PAGE_LINES = 6;
const WRITTEN_LINES = 3;

// A frame in which a light goes on or off shows a share of it, so a share that has not
// lasted so long is none.  That of a wave wavers by less than the other from frame to frame.
const SHARE_MS = 100;
const WAVERS = 0.03;

// How often something changes that has so long from one change to the next.
export function often(ms: number): string {
  if (ms < 100) return "many times a second";
  const [times, seconds] = [Math.round(1000 / ms), Math.round(ms / 1000)];
  if (times > 1) return `${times} times a second`;
  return seconds > 1 ? `every ${seconds} seconds` : "every second";
}

// The hues around the circle, each up to an angle.
const HUES = [[15, "red"], [45, "orange"], [70, "yellow"], [165, "green"], [200, "cyan"], [255, "blue"], [300, "purple"], [340, "pink"], [360, "red"]] as const;

export function colorNamed([red, green, blue]: readonly [number, number, number]): string {
  const [most, least] = [Math.max(red, green, blue), Math.min(red, green, blue)];
  if (most === 0) return "dark";
  if (least > most * 0.6) return "white";
  const by = most - least;
  const sixth = most === red ? (green - blue) / by : most === green ? 2 + (blue - red) / by : 4 + (red - green) / by;
  const angle = (60 * sixth + 360) % 360;
  return HUES.find(([to]) => angle <= to)![1];
}

// The colors of LEDs from the first on, each with how many in a row have it.
type Run = { readonly color: string; count: number };
function runsOf(colors: Uint8Array): readonly Run[] {
  const runs: Run[] = [];
  for (let i = 0; i < colors.length; i += 3) {
    const color = colorNamed([colors[i]!, colors[i + 1]!, colors[i + 2]!]);
    const last = runs.at(-1);
    if (last?.color === color) last.count++;
    else runs.push({ color, count: 1 });
  }
  return runs;
}

// Of a strip as many as one can keep in mind.
const MOST_RUNS = 4;
function stripSaid(colors: Uint8Array): string {
  const runs = runsOf(colors);
  if (runs.length > MOST_RUNS) return "shows many colors";
  return runs.length === 1 ? `is ${runs[0]!.color}` : `shows ${runs.map(({ color, count }) => `${count} ${color}`).join(", ")}`;
}

// The LEDs of a panel, or of a board, are a picture, unless all have one color.
function panelSaid(colors: Uint8Array): string {
  const runs = runsOf(colors);
  return runs.length === 1 ? `is ${runs[0]!.color}` : "shows a picture";
}

// What a part shows, at first before the program acts, and what of it goes on changing,
// each behind the part's name.
const TALKS: Readonly<Record<Other, string>> = { silent: "is silent", hears: "hears this one", speaks: "speaks" };
type Words = { readonly first: Reading; readonly shows: (reading: Reading) => string; readonly goesOn: string };
const WORDS: Readonly<Partial<Record<Part, Words>>> = {
  light: {
    first: 0,
    shows: (share) => (share === 0 ? "is off" : share === 1 ? "is on" : `is at ${Math.round(100 * Number(share))} % of its brightness`),
    goesOn: "changes",
  },
  buzzer: { first: 0, shows: (hertz) => (hertz === 0 ? "is silent" : `plays ${Math.round(Number(hertz))} Hz`), goesOn: "changes its pitch" },
  strip: { first: new Uint8Array(3), shows: (colors) => stripSaid(colors as Uint8Array), goesOn: "changes its colors" },
  panel: { first: new Uint8Array(3), shows: (colors) => panelSaid(colors as Uint8Array), goesOn: "changes its picture" },
  matrix: { first: new Uint8Array(3), shows: (colors) => panelSaid(colors as Uint8Array), goesOn: "changes its picture" },
  microphone: { first: 0, shows: (listens) => (listens === 1 ? "listens" : "is off"), goesOn: "goes on and off" },
  loudspeaker: { first: new Uint8Array(0), shows: (levels) => ((levels as Uint8Array).length > 0 ? "plays a sound" : "is silent"), goesOn: "plays sounds" },
  other_board: { first: 0, shows: (code) => TALKS[otherByCode[Number(code)] ?? "silent"], goesOn: "hears and speaks" },
  screen: { first: new Uint8Array(1), shows: (dots) => ((dots as Uint8Array).includes(1) ? "shows a picture" : "is dark"), goesOn: "changes its picture" },
};

// Something that changes: since when it has without a rest, when it did the last few
// times, and what was said of it last, a text or that it goes on.
const GOES_ON = Symbol();
type Source = {
  since: number;
  times: readonly number[];
  said: string | typeof GOES_ON | undefined;
  // What it was for a while since then, too short for a saying.
  missed: string | undefined;
  readonly text: () => string;
  readonly goesOn: (often: string) => string;
};

// To be called before the change, which is noted at this time.
function changes(source: Source, now: number): void {
  const isRow = now - (source.times.at(-1) ?? -Infinity) < REST_MS;
  if (!isRow) source.since = now;
  source.times = isRow ? [...source.times, now].slice(-IN_A_ROW) : [now];
  if (source.said !== undefined && source.said !== source.text()) source.missed = source.text();
}

// How often it changes, if it goes on and on.
function oftenOf({ since, times }: Source, now: number): string | undefined {
  const last = times.at(-1);
  if (last === undefined || times.length < IN_A_ROW || last - since < LASTS_MS || now - last >= REST_MS) return undefined;
  return often((last - times[0]!) / (IN_A_ROW - 1));
}

function textOf(source: Source, now: number): string {
  const how = oftenOf(source, now);
  return how === undefined ? source.text() : source.goesOn(how);
}

// What is new of it, or nothing.
function newOf(source: Source, now: number): string[] {
  const text = textOf(source, now);
  const saying = oftenOf(source, now) === undefined ? text : GOES_ON;
  const { said, missed } = source;
  source.said = saying;
  source.missed = undefined;
  if (saying === said) return saying === GOES_ON || missed === undefined ? [] : [missed, text];
  return text === "" ? [] : [text];
}

// A part, what it shows, and since when a light has shown a share, with the last one.
type Told = Source & { readonly part: Part; shown: Reading; share: { readonly of: number; readonly since: number } | undefined };

function toldOf({ part, name }: Named): Told | undefined {
  const words = WORDS[part];
  if (words === undefined) return undefined;
  const begin = `${name[0]!.toUpperCase()}${name.slice(1)}`;
  const told: Told = {
    part, since: 0, times: [], said: undefined, missed: undefined, shown: words.first, share: undefined,
    text: () => `${begin} ${words.shows(told.shown)}.`,
    goesOn: (often) => `${begin} ${words.goesOn} ${often}.`,
  };
  return told;
}

export function madeTeller(page: Page): Teller {
  let parts: readonly (Told | undefined)[] = [];
  const sources = (): Source[] => [writing, ...parts.filter((part) => part !== undefined)];
  let written: readonly string[] = [];
  const writing: Source = {
    since: 0, times: [], said: undefined, missed: undefined,
    text: () => (written.length === 0 ? "" : `Below the board: ${written.join(" ")}`),
    goesOn: (often) => `The program writes ${often}. Its last lines stand below the board.`,
  };
  let quietUntil = 0;
  let listed: string | undefined;

  function speak(lines: readonly string[]): void {
    const text = lines.join(" ");
    page.speak(text);
    quietUntil = page.now() + PAUSE_MS + LETTER_MS * text.length;
  }

  function take(part: Told, reading: Reading): void {
    changes(part, page.now());
    part.shown = reading;
  }

  function takeShare(part: Told): void {
    const { share, shown } = part;
    if (share === undefined || page.now() - share.since < SHARE_MS) return;
    const isWavering = shown !== 0 && shown !== 1 && Math.abs(share.of - Number(shown)) <= WAVERS;
    if (!isWavering) take(part, share.of);
  }

  function list(): void {
    const lines = parts.flatMap((part) => (part === undefined ? [] : [textOf(part, page.now())]));
    const text = lines.length === 0 ? "The parts show nothing now." : lines.join(" ");
    if (text !== listed) page.list(text);
    listed = text;
  }
  list();

  return {
    place(devices) {
      parts = devices.map(toldOf);
      list();
    },
    show(device, reading) {
      const part = parts[device];
      if (part === undefined) return;
      const isShare = typeof reading === "number" && part.part === "light" && reading > 0 && reading < 1;
      part.share = isShare ? { of: reading, since: part.share?.since ?? page.now() } : undefined;
      if (!isShare && reading !== part.shown) take(part, reading);
    },
    say(lines) {
      written = [];
      writing.times = [];
      writing.said = undefined;
      speak(lines.length <= PAGE_LINES ? lines : [...lines.slice(0, PAGE_LINES), "More of it stands below the board."]);
    },
    wrote(lines) {
      written = [...(typeof writing.said === "string" ? [] : written), ...lines].slice(-WRITTEN_LINES);
      if (writing.said !== GOES_ON) writing.said = undefined;
      changes(writing, page.now());
    },
    hand() {
      // What changes from now on begins a row of its own, but for what goes on and on already.
      for (const source of sources()) {
        if (oftenOf(source, page.now()) === undefined) source.times = [];
      }
    },
    second() {
      for (const part of parts) if (part !== undefined) takeShare(part);
      list();
      if (page.now() < quietUntil) return;
      const news = sources().flatMap((source) => newOf(source, page.now()));
      if (news.length > 0) speak(news);
    },
  };
}
