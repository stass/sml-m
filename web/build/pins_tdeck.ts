// pins_tdeck: the parts of a LilyGO T-Deck, which has no contact that a program uses, and its
// two pictures: from the front, and a plain T-Deck from the back.
//
// The parts and their places are from the maker's picture "Board Function" and its photographs
// (lilygo.cc/products/t-deck), and what is at the Grove socket from the README of its
// repository (Xinyuan-LilyGO/T-Deck at ddd0450).

import { CENTERED, COLORS, DRAWN, PRESSED, box, labels, named, words } from "./pinned.ts";
import type { Contact, Edge, PageTable, Way } from "./pins.ts";

type Room = readonly [left: number, top: number, width: number, height: number];
type Part = Contact & { readonly is: NonNullable<Contact["is"]>; readonly at: Room; readonly drawn: (at: Room) => string };

const WIDTH = 360;
const HEIGHT = 400;
const BELOW_HEIGHT = 328;
const [LEFT, TOP, RIGHT, FOOT] = [84, 16, 276, 304];
const MIDDLE = WIDTH / 2;

const body = (): string => `<path d="M${LEFT + 8} ${TOP}H${RIGHT - 8}a8 8 0 0 1 8 8V${FOOT - 36}a36 36 0 0 1 -36 36H${LEFT + 36}a36 36 0 0 1 -36 -36V${TOP + 8}a8 8 0 0 1 8 -8Z" fill="${COLORS.ink}"/>`;

// A part of the front: its form, and its name on it.
const glass = ([left, top, width, height]: Room): string => box(left + 4, top + 4, width - 8, height - 8, DRAWN) + named(MIDDLE, top + height / 2, "screen", "part");
const ball = ([left, top]: Room): string =>
  `<circle cx="${MIDDLE}" cy="${top + 20}" r="8" fill="${COLORS.sun}"/><circle cx="${MIDDLE}" cy="${top + 20}" r="12" ${DRAWN}/>` + named(left + 39, top + 20, "trackball", "part");
function keys([left, top]: Room): string {
  const key = (row: number, place: number): string => box(left + 9 + 17 * place, top + 4 + 20 * row, 13, 15, DRAWN);
  return [0, 1, 2].flatMap((row) => Array.from({ length: 10 }, (_, place) => key(row, place))).join("") + named(MIDDLE, top + 75, "keyboard", "part");
}
const usb = (): string =>
  box(MIDDLE - 24, FOOT - 10, 48, 20, `fill="${COLORS.sun}" stroke="${COLORS.ink}" stroke-width="1.5" stroke-dasharray="3 2"`) +
  words(MIDDLE, FOOT + 4, "USB", 11, COLORS.ink, CENTERED);

// What is at the edge has its name beside that, and what is inside has it below the board.
function atEdge(side: "left" | "right", name: string, y: number): Pick<Part, "at" | "drawn"> {
  const [x, from, away] = side === "left" ? [LEFT, 0, -8] : [RIGHT, RIGHT, 8];
  return {
    at: [from, y - 14, LEFT, 28],
    drawn: () => labels(x + away, y, side, name, "control", []) +
      box(x - 4, y - 9, 8, 18, `fill="${COLORS.sun}" stroke="${COLORS.ink}" stroke-width="1.5"`),
  };
}
const inside = (name: string, kind: "part" | "control", x: number, y: number, width: number): Pick<Part, "at" | "drawn"> =>
  ({ at: [x - width / 2, y - 14, width, 28], drawn: () => named(x, y, name, kind) });

const ballWay = (way: string): Way => ({ what: `A step ${way}`, line: `${way} = { at = "TRACKBALL_${way.toUpperCase()}", pull = "up" }`, type: "Pin.input" });

type Told = Omit<Part, "id" | "spoken"> & { readonly id?: string };
const parts: readonly Part[] = ([
  { printed: "screen", place: "The front, above", at: [LEFT + 4, TOP + 4, 184, 130], drawn: glass,
    is: { kind: "part", says: "320 dots wide and 240 high, in color. The library screen draws on it, and it is dark until a program lights it" },
    ways: [{ what: "Its bus", line: 'bus = { at = "SPI", select = "SCREEN_CS", rate = 40000000 }', type: "Spi.device", note: "40,000,000 is the fastest rate" },
      { what: "The line that tells a command from a color", line: 'command = { at = "SCREEN_DC", end = "hold" }', type: "Pin.output", note: "No other end is taken" },
      { what: "The light behind the glass", line: 'light = { at = "BACKLIGHT", end = "low" }', type: "Pin.output", note: "On or off, and no step between. No other end is taken" }],
    takes: ["SPI", "SCREEN_CS", "SCREEN_DC", "BACKLIGHT"], more: { at: "5-draw-on-the-screen", says: "Draw on the screen" } },
  { printed: "trackball", place: "Under the screen", at: [LEFT + 4, 152, 184, 40], drawn: ball,
    is: { kind: "part", says: "Each step of the ball turns a pin from high to low or back. Pressed, it is the button BOOT as well: do not hold it down while the board starts" },
    ways: [...["up", "down", "left", "right"].map(ballWay), { what: "A press", line: 'press = { at = "TRACKBALL_PRESS", pull = "up" }', type: "Pin.input", note: "Low while the ball is pressed. No other pull is taken" }],
    takes: ["TRACKBALL_UP", "TRACKBALL_DOWN", "TRACKBALL_LEFT", "TRACKBALL_RIGHT", "TRACKBALL_PRESS"], more: { at: "4-read-the-trackball", says: "Read the trackball" } },
  { printed: "keyboard", place: "The front, below", at: [LEFT + 4, 194, 184, 90], drawn: keys,
    is: { kind: "part", says: "It has a processor of its own and gives one key at a time. The library keyboard reads it" },
    ways: [{ what: "The keys", line: 'keys = { at = "INTERNAL", address = 0x55 }', type: "I2c.device", note: "The bus inside the board takes no other address" }],
    takes: ["INTERNAL"], more: { at: "the-keyboard-and-the-speaker", says: "The keyboard and the speaker" } },
  { printed: "speaker", place: "Inside", ...inside("speaker", "part", 48, 344, 76),
    is: { kind: "part", says: "The library sound plays notes and effects on it" },
    ways: [{ what: "Sounds", line: 'speaker = "SPEAKER"', type: "Samples.output" }],
    takes: ["SPEAKER"], more: { at: "the-keyboard-and-the-speaker", says: "The keyboard and the speaker" } },
  { printed: "microphones", place: "Inside, two of them", ...inside("microphones", "part", 294, 344, 108),
    is: { kind: "part", says: "How loud it is, and recorded speech. No light says that the board listens: have your program say it on the screen" },
    ways: [{ what: "How loud it is, and speech", line: 'microphone = "MICROPHONE"', type: "Samples.input", note: "One of the two is heard. No light says that the board listens: have your program say it on the screen" }],
    takes: ["MICROPHONE"], more: { at: "the-microphones", says: "The microphones" } },
  { printed: "Grove", place: "The left edge, above", ...atEdge("left", "Grove", 66),
    is: { kind: "control", says: "A socket for a part with four wires, printed RX, TX, VCC and GND. SML/M does not use it yet: leave it empty. On a T-Deck Plus the receiver for satellite positions is joined to it" } },
  { printed: "RST", place: "The left edge, under the socket", ...atEdge("left", "RST", 106),
    is: { kind: "control", says: "It starts the board again, and the program with it. Keep your finger off the trackball meanwhile" } },
  { printed: "card", place: "The right edge, above", ...atEdge("right", "card", 76),
    is: { kind: "control", says: "The socket for a memory card. SML/M does not use it yet: leave it empty" } },
  { printed: "switch", place: "The right edge, in the middle", ...atEdge("right", "switch", 176),
    is: { kind: "control", says: "It switches the board on and off. With the cable alone pulled a battery keeps the board running, if one is joined" } },
  { printed: "USB", place: "The lower edge", at: [MIDDLE - 34, 286, 68, 32],
    drawn: usb,
    is: { kind: "control", says: "The cable to your computer: smlm puts SML/M and your programs on the board through it" } },
  { printed: "radio", place: "Inside", ...inside("radio", "control", 124, 344, 60),
    is: { kind: "control", says: "LoRa, for messages over a long way, on the boards that were bought with it. SML/M does not use it yet, nor the chip's Wi-Fi. The chip's Bluetooth is `RADIO`, for messages to other boards" } },
  { printed: "battery", place: "Inside. A plain T-Deck has a socket for one", ...inside("battery", "control", 196, 344, 72),
    is: { kind: "control", says: "No program can ask yet how full it is. A lithium battery joined the wrong way round can burn, and the socket BAT has no sign for plus that we could find: ask LilyGO which side it is before you join one of your own" } },
  { printed: "touch", place: "The glass of the screen", ...inside("touch", "control", 48, 376, 76),
    is: { kind: "control", says: "The glass can feel a finger. SML/M does not use that yet" } },
] satisfies readonly Told[]).map((part) => ({ id: part.printed.toLowerCase(), spoken: `${part.printed}: ${part.place.toLowerCase()}`, ...part }));

const drawnPart = ({ at, drawn }: Part): string => box(...at, PRESSED) + drawn(at);

// A plain T-Deck from the back, as it comes out of its box.
function below(): string {
  const tag = (x: number, y: number, name: string, width = 64): string => box(x - width / 2, y - 14, width, 28, DRAWN) + words(x, y + 4, name, 11, COLORS.sun, CENTERED);
  return body() + tag(116, 76, "card", 56) + tag(180, 50, "ESP32-S3") + tag(244, 66, "Grove", 56) + tag(252, 106, "RST", 40) + tag(112, 176, "switch", 48) +
    tag(180, 158, "speaker") + tag(118, 244, "BAT", 40) + tag(172, 244, "SPEAKR", 56) + tag(236, 256, "radio", 52) +
    usb();
}

function markdown(): PageTable[] {
  const rows = parts.flatMap(({ printed, ways = [] }) => ways.map(({ what, line, type, note }) => [`**${printed}**`, what, `\`${line}\``, `\`${type}\``, note ?? ""]));
  const others = parts.filter(({ is }) => is.kind === "control").map(({ printed, place, is }) => [`**${printed}**`, place, is.says]);
  return [
    { heading: "### What a program uses", head: ["Part", "For", "The line, under `[devices]`", "Its type in the program", "What to know"], rows },
    { heading: "### What is for your hand, and what SML/M does not use yet", head: ["Part", "Where", "What to know"], rows: others },
  ];
}

export const tdeck: Edge<Part> = {
  page: "docs/t-deck.md", name: "LilyGO T-Deck", tables: ["tdeck"], contacts: parts, lights: [], every: [], select: "", markdown,
  width: WIDTH, height: HEIGHT, belowHeight: BELOW_HEIGHT,
  above: (_, around) => body() + parts.map((part) => around(part, drawnPart(part))).join(""),
  below, spot: ({ at }) => at,
};
