// paint: a text of the editor in pieces, a line at a time, for whoever draws it: the
// comments, strings and words of a program, the tables of a project file.  It is a
// painter's view of the languages and no more: what a text means is smlmc's to say.

export type Piece = { readonly text: string; readonly tag?: "b" | "i" };
export type Painted = readonly (readonly Piece[])[];

const WORDS = new Set((
  "and andalso case datatype else end fn fun if in let limit not of orelse region sig struct structure then val"
).split(" "));

// A comment, a string or a word.  What is not closed goes to the end, of the text or of
// its line, so no text is searched twice.
const TOKENS = /\(\*[^]*?(?:\*\)|$)|"(?:\\.|[^"\\\n])*"?|[A-Za-z_][\w']*/g;

export function paintedProgram(text: string): Painted {
  const lines: Piece[][] = [[]];
  let plain = "";
  const add = (piece: Piece): void => {
    if (piece.text !== "") lines.at(-1)!.push(piece);
  };
  const flush = (): void => {
    plain.split("\n").forEach((part, i) => {
      if (i > 0) lines.push([]);
      add({ text: part });
    });
    plain = "";
  };
  let end = 0;
  for (const { 0: token, index } of text.matchAll(TOKENS)) {
    plain += text.slice(end, index);
    end = index + token.length;
    if (token.startsWith("(*")) {
      flush();
      token.split("\n").forEach((part, i) => {
        if (i > 0) lines.push([]);
        add({ text: part, tag: "i" });
      });
    } else if (WORDS.has(token)) {
      flush();
      add({ text: token, tag: "b" });
    } else {
      plain += token;
    }
  }
  plain += text.slice(end);
  flush();
  return lines;
}

export const paintedProject = (text: string): Painted =>
  text.split("\n").map((line) =>
    line === "" ? [] : [/^\s*\[.*\]\s*$/.test(line) ? { text: line, tag: "b" } : { text: line }]);
