// pinned: what the pictures of the boards' pins have in common, in units of the picture: the
// colors, a box, words, and a name in its box with a word or two beside it.

import type { Contact, Facts } from "./pins.ts";

export const COLORS = { sun: "#FFCE4A", pale: "#FFE7A3", red: "#F83B1D", ink: "#14110C" };

const rounded = (number: number): number => Number(number.toFixed(2));
export const box = (x: number, y: number, width: number, height: number, look: string): string =>
  `<rect x="${rounded(x)}" y="${rounded(y)}" width="${rounded(width)}" height="${rounded(height)}" ${look}/>`;
export const words = (x: number, y: number, text: string, size: number, color: string, more = ""): string =>
  `<text x="${rounded(x)}" y="${rounded(y)}" font-size="${size}" font-weight="700" fill="${color}"${more}>${text}</text>`;
export const CENTERED = ' text-anchor="middle"';
export const ENDING = ' text-anchor="end"';
// A line of the drawn board, and the room in which a press counts.
export const DRAWN = `fill="none" stroke="${COLORS.sun}" stroke-width="1.5"`;
export const PRESSED = 'fill="none" pointer-events="all"';

const LOOKS = {
  supply: [`fill="${COLORS.red}"`, COLORS.ink],
  ground: [`fill="${COLORS.ink}"`, COLORS.sun],
  control: [`fill="none" stroke="${COLORS.ink}" stroke-width="1.5" stroke-dasharray="3 2"`, COLORS.ink],
  part: [`fill="${COLORS.pale}"`, COLORS.ink],
  pin: [`fill="${COLORS.pale}"`, COLORS.ink],
} as const;
type Kind = keyof typeof LOOKS;
export const kindOf = ({ is }: Contact): Kind => is?.kind ?? "pin";

// So wide is a name in its box, and a word beside it.
export const nameWidth = (name: string): number => 7.6 * name.length + 11;
const wordWidth = (word: string): number => 6 * word.length + 7;

// A name around the middle of its box.
export const named = (middle: number, y: number, name: string, kind: Kind): string =>
  box(middle - nameWidth(name) / 2, y - 10, nameWidth(name), 20, LOOKS[kind][0]) + words(middle, y + 4.4, name, 12.5, LOOKS[kind][1], CENTERED);

// A name from at on, to the left or to the right, and the words behind it.
export function labels(at: number, y: number, side: "left" | "right", name: string, kind: Kind, behind: readonly string[]): string {
  const outward = side === "left" ? -1 : 1;
  const next = (width: number): number => {
    const middle = at + outward * width / 2;
    at += outward * (width + 3);
    return middle;
  };
  return named(next(nameWidth(name)), y, name, kind) +
    behind.map((word) => words(next(wordWidth(word)), y + 3.8, word, 10.5, COLORS.ink, CENTERED)).join("");
}

// What a pin has on the two buses, in the words of most boards.
export const spiWord = ({ spi }: Facts): string | undefined => spi && { clock: "SCK", "data out": "MOSI", "data in": "MISO" }[spi];
