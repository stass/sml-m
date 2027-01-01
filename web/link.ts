// link: a program and its project file as the part of an address after its #, and back.
// A browser sends that part to no server.  What a link holds is whatever its maker wrote,
// so it is read within bounds: its length, and that of each text while it is unpacked.

import { board as boards, constants, linkForm, refusal, type Board, type Refusal } from "./page_tables.ts";
import type { Texts } from "./texts.ts";

// The texts with the board that they were written for.
export type Linked = Texts & { readonly board: Board };

// "no_program": the fragment is a place in the page, or nothing.
export type Reading = Linked | Refusal | "no_program";

const LETTERS = constants.linkAlphabet;
const valueOf: ReadonlyMap<string, number> = new Map([...LETTERS].map((letter, value) => [letter, value]));
const toBytes = new TextEncoder();
const toText = new TextDecoder("utf-8", { fatal: true, ignoreBOM: true });

function encoded(bytes: Uint8Array): string {
  let text = "";
  let held = 0;
  let bits = 0;
  for (const byte of bytes) {
    held = (held << 8 | byte) & 0xffff;
    for (bits += 8; bits >= 6; bits -= 6) text += LETTERS[held >> (bits - 6) & 63];
  }
  return bits === 0 ? text : text + LETTERS[held << (6 - bits) & 63];
}

// The bytes, or undefined where the piece is none that encoded gives.
function decoded(piece: string): Uint8Array<ArrayBuffer> | undefined {
  const bytes = new Uint8Array(Math.floor(piece.length * 6 / 8));
  let at = 0;
  let held = 0;
  let bits = 0;
  for (const letter of piece) {
    const value = valueOf.get(letter);
    if (value === undefined) return undefined;
    held = (held << 6 | value) & 0xffff;
    bits += 6;
    if (bits < 8) continue;
    bits -= 8;
    bytes[at++] = held >> bits;
  }
  const isLeft = (held & (1 << bits) - 1) !== 0;
  return bits === 6 || isLeft ? undefined : bytes;
}

// Bytes go into a stream a few at a time.  A browser may give all that comes of one piece
// before it asks whether anyone wants more, and a byte can become a thousand.
const STEP = 256;

// What the stream makes of the bytes, or undefined once that is more than most.
async function through(stream: GenericTransformStream, bytes: Uint8Array<ArrayBuffer>, most: number): Promise<Uint8Array<ArrayBuffer> | undefined> {
  let from = 0;
  const source = new ReadableStream<Uint8Array<ArrayBuffer>>({
    pull(into) {
      if (from >= bytes.length) return into.close();
      into.enqueue(bytes.slice(from, from + STEP));
      from += STEP;
    },
  }, { highWaterMark: 0 });
  const reader = source.pipeThrough<Uint8Array<ArrayBuffer>>(stream).getReader();
  const pieces: Uint8Array<ArrayBuffer>[] = [];
  let length = 0;
  for (;;) {
    const { done, value } = await reader.read();
    if (done) return new Uint8Array(await new Blob(pieces).arrayBuffer());
    length += value.length;
    if (length > most) {
      reader.cancel().catch(() => {});
      return undefined;
    }
    pieces.push(value);
  }
}

// One text of a link, or why there is none.
async function half(piece: string, isCompressed: boolean, most: number): Promise<{ readonly text: string } | Refusal> {
  let bytes = decoded(piece);
  if (bytes === undefined) return "not_encoded";
  if (isCompressed) {
    try {
      bytes = await through(new DecompressionStream("deflate-raw"), bytes, most);
    } catch {
      return "not_expanded";
    }
  }
  if (bytes === undefined || bytes.length > most) return "text_too_long";
  try {
    return { text: toText.decode(bytes) };
  } catch {
    return "not_text";
  }
}

// Whether this is a link to a program, sound or damaged, and no place in a page and no
// program's name.
export const isLink = (fragment: string): boolean => fragment.includes(constants.linkSeparator);

export async function read(fragment: string): Promise<Reading> {
  if (!isLink(fragment)) return "no_program";
  if (fragment.length > constants.linkChars) return "too_long";
  const [marker, ...pieces] = fragment.split(constants.linkSeparator);
  const form = Object.values(linkForm).find((each) => each.marker === marker!.slice(0, 1));
  const board = (Object.keys(boards) as Board[]).find((each) => boards[each].marker === marker!.slice(1));
  if (form === undefined || board === undefined) return "unknown_form";
  const [first, second] = pieces;
  if (first === undefined || second === undefined || pieces.length > 2) return "not_two_texts";
  const project = await half(first, form.compressed, constants.projectBytes);
  const program = await half(second, form.compressed, constants.programBytes);
  if (typeof project !== "string" && typeof program !== "string") return { board, project: project.text, program: program.text };
  // Of two reasons the one that comes first is given.
  const [why] = [project, program].filter((each) => typeof each === "string").sort((one, other) => refusal[one].rank - refusal[other].rank);
  return why!;
}

// The fragment for texts within the bounds: compressed where the browser has the means
// and the link gets shorter by it.
export async function written({ board, project, program }: Linked): Promise<string> {
  const texts = [project, program].map((text) => toBytes.encode(text));
  const inForm = (form: keyof typeof linkForm, pieces: readonly Uint8Array[]): string =>
    [linkForm[form].marker + boards[board].marker, ...pieces.map(encoded)].join(constants.linkSeparator);
  const plain = inForm("plain", texts);
  try {
    const pressed = await Promise.all(texts.map((text) => through(new CompressionStream("deflate-raw"), text, Infinity)));
    const deflated = inForm("deflated", pressed.map((each) => each!));
    return deflated.length < plain.length ? deflated : plain;
  } catch {
    return plain;
  }
}
