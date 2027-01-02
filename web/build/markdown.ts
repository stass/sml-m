// markdown: a page of docs/ as HTML.  It reads the forms that our pages use, as GitHub
// shows them: headings, paragraphs, lists, tables, blocks of code, and within a line code,
// bold words, links and pictures.  A form that it does not know is refused with its line,
// so nothing comes out otherwise than it was meant.  Each letter of the text gets into the
// HTML through escaped (paint.ts).

import { coloredProgram, coloredProject, escaped } from "./paint.ts";
import { refuse } from "./refusal.ts";

export type Heading = { readonly level: number; readonly anchor: string; readonly html: string };
export type Read = { readonly html: string; readonly headings: readonly Heading[] };

// A block with the whole of a file, whose name stands behind the block's language.  section is
// the last heading before it of the first two ranks, and line where the block begins.
export type Written = { readonly name: string; readonly text: string; readonly section: Heading | undefined; readonly line: number };

// A picture that is a paragraph alone, with the words for who does not see it, its section and
// its line as those of a block.
export type Pictured = { readonly from: string; readonly shown: string; readonly section: Heading | undefined; readonly line: number };

// What the page is read for: the address of what a link names and that of a picture; what
// stands in the place of a picture that is a paragraph alone, where the site has something
// else there; and what becomes of a block with the whole of a file, whose markup is given.
export type Around = {
  readonly linked: (to: string) => string;
  readonly pictured: (from: string) => string;
  readonly drawn?: (picture: Pictured) => string | undefined;
  readonly written?: (file: Written, markup: string) => string;
};

type Line = { readonly text: string; readonly number: number };

// Code within a line: as many accents behind it as before it.
const CODE = "(?<!`)(?<ticks>`+)(?!`)(?<code>[^]+?)(?<!`)\\k<ticks>(?!`)";
// A run of text with none of the signs that end it, but those within code.
const without = (signs: string): string => `(?:\`[^\`]*\`|\\\\.|[^\`\\\\${signs}])+`;
const PARTS = new RegExp([
  "\\\\(?<sign>[!-/:-@[-`{-~])",
  CODE,
  "!\\[(?<shown>[^\\]]*)\\]\\((?<from>[^()\\s]+)\\)",
  `\\[(?<words>${without("\\[\\]")})\\]\\((?<to>[^()\\s]+)\\)`,
  `\\*\\*(?<bold>${without("*")})\\*\\*`,
].join("|"), "gu");

// What GitHub would take for a mark, left over when all known ones are read: markup, a
// named sign, an accent or a star with no partner, words struck out or leaning, a link of
// another form, a line that ends by a backslash, and an address that it would make a link of.
const UNKNOWN = /<[a-z/!?]|&#?\w+;|`|\*(?!\s)|~~|(?<![\p{L}\p{N}])_(?!\s)|(?<!\s)_(?![\p{L}\p{N}])|\][([]|\\(?=\n|$)|https?:\/\//iu;

// What a language's blocks are colored by; any other block stands as it is.
const COLORED: Readonly<Record<string, (text: string) => string>> = { sml: coloredProgram, toml: coloredProject };

// The language that our readers know: where a program of ours follows a block of it at once, the
// two stand side by side.
const BEFORE = "python";

const FENCE = /^```(.*)$/;
// The word behind a block's language that is the name of a file.
const FILE = /^\S+\.\w+$/;
const HEADING = /^(#{1,3}) (.+)$/;
const ITEM = /^([-*]|\d+\.) +(?=\S)/;
const ROW = /^\|.*\|$/;
// What begins a block of a form that we do not use: a quotation, an entry with a plus, a
// parenthesis or a box to tick, a rule or a heading's underline, a table with no bars at its
// sides, a smaller heading or one that is closed, a named address.  A line that is set in is
// code to GitHub where no paragraph goes on in it.
const UNUSED = /^(?:>|\+ |\d+\) |\[[ x]\] |(?:-+|=+|\*{3,}|_{3,})$|:?-+:? *\|[-:| ]*$|#{4,} |#.* #+$|\[[^\]]+\]:)/i;
const SET_IN = /^ /;

// Ends a paragraph: what begins another block.  A number begins a list there only where it is 1.
const endsParagraph = ({ text }: Line): boolean =>
  text === "" || UNUSED.test(text) || FENCE.test(text) || HEADING.test(text) || ROW.test(text) || /^(?:[-*]|1\.) +\S/.test(text);

// The cells of a table's row.  A bar within one has a backslash before it, also in code.
const cellsOf = (row: string): string[] =>
  row.slice(1, -1).split(/(?<!\\)\|/).map((cell) => cell.trim().replaceAll("\\|", "|"));

// The anchor that GitHub gives a heading, from its words.
const anchorOf = (html: string): string =>
  html.replace(/<[^>]*>|&\w+;/g, "").toLowerCase().replace(/[^\p{L}\p{M}\p{N}_ -]/gu, "").replaceAll(" ", "-");

export function readMarkdown(file: string, markdown: string, { linked, pictured, drawn, written = (_, markup) => markup }: Around): Read {
  const headings: Heading[] = [];
  const sources = markdown.trimEnd().split("\n");
  const wrong = (why: string, { number }: Line): never => refuse(`${file}:${number}: ${why}`);

  // The words of a line, with what is marked within them.
  function inline(text: string, line: Line): string {
    const plain = (words: string): string => {
      const unknown = UNKNOWN.exec(words);
      if (unknown !== null) wrong(`a mark that the site does not read, or one with no end: ${words.slice(unknown.index, unknown.index + 20)}`, line);
      return escaped(words);
    };
    let html = "";
    let end = 0;
    for (const part of text.matchAll(PARTS)) {
      html += plain(text.slice(end, part.index)) + marked(part.groups!, line);
      end = part.index + part[0].length;
    }
    return html + plain(text.slice(end));
  }

  function marked({ sign, code, shown, from, words, to, bold }: Record<string, string | undefined>, line: Line): string {
    if (sign !== undefined) return escaped(sign);
    // A space at each end keeps an accent within from the marks.
    if (code !== undefined) return `<code>${escaped(code.replaceAll("\n", " ").replace(/^ (.*\S.*) $/, "$1"))}</code>`;
    if (from !== undefined) return `<img src="${escaped(pictured(from))}" alt="${escaped(shown!)}">`;
    if (to !== undefined) return `<a href="${escaped(linked(to))}">${inline(words!, line)}</a>`;
    return `<b>${inline(bold!, line)}</b>`;
  }

  function heading(line: Line): string {
    const [, marks, words] = HEADING.exec(line.text)!;
    const level = marks!.length;
    const html = inline(words!, line);
    const anchor = anchorOf(html);
    if (headings.some((other) => other.anchor === anchor)) wrong("a heading that the page has already", line);
    if ((level === 1) !== (headings.length === 0)) wrong("a page begins with its one heading of the first rank", line);
    headings.push({ level, anchor, html });
    return `<h${level} id="${escaped(anchor)}">${html}</h${level}>`;
  }

  function table(lines: readonly Line[]): string {
    const [head, rule, ...rows] = lines;
    if (rule === undefined || !/^\|(?: *-+ *\|)+$/.test(rule.text)) wrong("a table has a row of dashes below its head", head!);
    const count = cellsOf(head!.text).length;
    const row = (kind: "th" | "td", line: Line): string => {
      const cells = cellsOf(line.text);
      if (cells.length !== count) wrong(`a row of ${cells.length} cells in a table of ${count}`, line);
      return `<tr>${cells.map((cell) => `<${kind}>${inline(cell, line)}</${kind}>`).join("")}</tr>`;
    };
    if (cellsOf(rule!.text).length !== count) wrong("the row of dashes has not the cells of the head", rule!);
    return `<div class="table"><table><thead>${row("th", head!)}</thead>\n` +
      `<tbody>${rows.map((line) => row("td", line)).join("\n")}</tbody></table></div>`;
  }

  // The entries from the first line on: each with its lines, moved to where its text begins.
  function list(lines: readonly Line[]): string {
    const entries: Line[][] = [];
    let width = 0;
    for (const line of lines) {
      const mark = ITEM.exec(line.text)?.[0];
      if (mark !== undefined) {
        width = mark.length;
        entries.push([]);
      } else if (line.text.slice(0, width).trim() !== "") {
        wrong("a line of a list's entry begins before the entry's text", line);
      }
      entries.at(-1)!.push({ ...line, text: line.text.slice(width) });
    }
    const first = /^(\d+)\./.exec(lines[0]!.text)?.[1];
    const kind = first === undefined ? "ul" : "ol";
    const start = first === undefined || first === "1" ? "" : ` start="${first}"`;
    return `<${kind}${start}>\n${entries.map((entry) => `<li>${blocks(entry, true)}</li>`).join("\n")}\n</${kind}>`;
  }

  const section = (): Heading | undefined => headings.findLast(({ level }) => level <= 2);

  function code(lines: readonly Line[]): string {
    const [language, name, ...more] = FENCE.exec(lines[0]!.text)![1]!.split(" ");
    const text = lines.slice(1, -1).map((line) => line.text).join("\n");
    const markup = `<pre${language === BEFORE ? ` class="before"` : ""}>${(COLORED[language!] ?? escaped)(text)}</pre>`;
    if (name === undefined || more.length > 0 || !FILE.test(name)) return markup;
    return written({ name, text: `${text}\n`, section: section(), line: lines[0]!.number }, markup);
  }

  // How many lines from the first on are one block: up to its end, or to the first line
  // that is no part of it.
  const upTo = (lines: readonly Line[], isNext: (line: Line) => boolean): number => {
    const end = lines.findIndex((line, i) => i > 0 && isNext(line));
    return end < 0 ? lines.length : end;
  };

  function endOfList(lines: readonly Line[]): number {
    const isNumbered = /^\d/.test(lines[0]!.text);
    const isOutside = ({ text }: Line): boolean =>
      text !== "" && !text.startsWith("  ") && !(ITEM.test(text) && /^\d/.test(text) === isNumbered);
    const end = upTo(lines, isOutside);
    if (end < lines.length && lines[end - 1]!.text !== "" && !endsParagraph(lines[end]!)) {
      wrong("a line of a list's entry begins before the entry's text", lines[end]!);
    }
    return end;
  }

  // The blocks of these lines.  The first paragraph of a list's entry stands bare in it.
  function blocks(lines: readonly Line[], isEntry = false): string {
    const html: string[] = [];
    let rest = lines;
    const taken = (count: number): readonly Line[] => {
      const block = rest.slice(0, count);
      rest = rest.slice(count);
      return block;
    };
    while (rest.length > 0) {
      const [line] = rest as readonly [Line];
      if (line.text === "") {
        taken(1);
      } else if (UNUSED.test(line.text) || SET_IN.test(line.text)) {
        wrong(`a form that the site does not read: ${line.text.slice(0, 20)}`, line);
      } else if (FENCE.test(line.text)) {
        const end = rest.findIndex(({ text }, i) => i > 0 && text === "```");
        if (end < 0) wrong("a block of code without its end", line);
        html.push(code(taken(end + 1)));
      } else if (HEADING.test(line.text)) {
        html.push(heading(taken(1)[0]!));
      } else if (ROW.test(line.text)) {
        html.push(table(taken(upTo(rest, ({ text }) => !ROW.test(text)))));
        if (rest.length > 0 && !endsParagraph(rest[0]!)) wrong("a line of a table without its bars", rest[0]!);
      } else if (ITEM.test(line.text)) {
        html.push(list(taken(endOfList(rest))));
      } else {
        const paragraph = taken(upTo(rest, endsParagraph));
        const broken = paragraph.find(({ number }) => sources[number - 1]!.endsWith("  "));
        if (broken !== undefined) wrong("a line that ends by two spaces", broken);
        const text = paragraph.map(({ text }) => text.trim()).join("\n");
        const [, shown, from] = /^!\[([^\]]*)\]\(([^()\s]+)\)$/.exec(text) ?? [];
        const figure = from === undefined ? undefined : drawn?.({ from, shown: shown!, section: section(), line: line.number });
        const words = figure ?? inline(text, line);
        html.push(figure !== undefined || (isEntry && html.length === 0) ? words : `<p>${words}</p>`);
      }
    }
    return html.join("\n");
  }

  const lines = sources.map((text, i) => ({ text: text.trimEnd(), number: i + 1 }));
  return { html: blocks(lines), headings };
}
