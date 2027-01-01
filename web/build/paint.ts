// paint: the text of a program or of a project file as HTML, with its comments,
// strings and words marked for the page's style.

import { paintedProgram, paintedProject, type Painted, type Piece } from "../paint.ts";

const MARKUP: Readonly<Record<string, string>> = { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" };
export const escaped = (text: string): string => text.replace(/[&<>"]/g, (sign) => MARKUP[sign]!);

const marked = ({ tag, text }: Piece): string => (tag === undefined ? escaped(text) : `<${tag}>${escaped(text)}</${tag}>`);

// A line in two parts: what it begins with, spaces or the sign of a comment, and the
// rest, which a narrow page can break and still keep to the right of the first.  What
// follows a break within code stands a little further in.
function hung(line: readonly Piece[]): string {
  const [{ text, tag } = { text: "", tag: undefined }, ...more] = line;
  const [beginning] = (tag === "i" ? /^(?:\(\* )? */ : /^ */).exec(text)!;
  const first = tag === undefined ? beginning : marked({ text: beginning, tag });
  const rest = tag === "b" ? line : [{ text: text.slice(beginning.length), ...(tag && { tag }) }, ...more];
  return `<span class="line"><span>${tag === "b" ? "" : first}</span><span${tag === "i" ? "" : ' class="step"'}>` +
    `${rest.map(marked).join("")}\n</span></span>`;
}

// A program to read.
export const painted = (program: string): string => paintedProgram(program.trimEnd()).map(hung).join("");

// A text as the page's editor draws it: a block for each line.
const drawn = (lines: Painted): string => lines.map((line) => `<span>${line.map(marked).join("")}\n</span>`).join("");
export const drawnProgram = (text: string): string => drawn(paintedProgram(text.trimEnd()));
export const drawnProject = (text: string): string => drawn(paintedProject(text.trimEnd()));

// A text that stands in a page to be read and copied, each line as it is.
const colored = (lines: Painted): string => lines.map((line) => line.map(marked).join("")).join("\n");
export const coloredProgram = (text: string): string => colored(paintedProgram(text));
export const coloredProject = (text: string): string => colored(paintedProject(text));
