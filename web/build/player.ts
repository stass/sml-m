// player: the player as a page's text has it, where its code (web/player.ts) looks for each
// of these by its name or its class.  A page puts the five parts where it wants them, with
// one element around the sheets, Run and the way back, called tools, and with two scripts at
// its head: held.js before the first control, and the page's own, which makes the player.
// Until that calls makeHeldPresses, every button but Run is held and does nothing.

import { fileOf, SHARED } from "../texts.ts";
import type { DrawnBoard } from "./boards.ts";
import { drawnProgram, drawnProject, escaped } from "./paint.ts";

// A program's name is its place on the site: NAME.img and NAME.places lie there.  It may have
// directories, and has no dot, by which a link is told from it.
const NAME = /^[\w-]+(?:\/[\w-]+)*$/;

// A program to choose.
export type Choice = {
  readonly name: string;
  readonly board: DrawnBoard["name"];
  // The libraries that its project file names.
  readonly libraries: readonly string[];
  readonly program: string;
  readonly project: string;
};
export type Drawn = { readonly board: DrawnBoard["name"]; readonly picture: string };

const hiddenBut = (isShown: boolean): string => (isShown ? "" : " hidden");

// The program and the project file come as markup.
const sheetWith = (name: string, attributes: string, program: string, project: string): string =>
  `<div class="sheet" data-of="${name}"${attributes}>\n` +
  `      <div class="program"><div class="pair"><pre>${program}</pre></div></div>\n` +
  `      <div class="project"><b>${fileOf(name)}.toml</b><div class="scroll"><div class="pair"><pre>${project}</pre></div></div></div>\n` +
  `    </div>`;
const sheetOf = ({ name, board, libraries, program, project }: Choice, isShown: boolean): string =>
  sheetWith(name, ` data-libraries="${escaped(libraries.join(" "))}" data-board="${board}"${hiddenBut(isShown)}`,
    drawnProgram(program), drawnProject(project));

// The place for a program that comes in a link, for a page that opens links.
export const sheetForLink = sheetWith(SHARED, " hidden", "", "");

const stageOf = (boards: string): string => `<!-- What a hand takes hold of lies over what is drawn. -->
    <div id="board"><button class="key" id="key" type="button" data-part="button" aria-label="The button on the board" hidden></button><button class="key" id="other-key" type="button" data-part="button" aria-label="Another button on the board" hidden></button><div id="grip" data-part="potentiometer" hidden></div>${boards}</div>
    <!-- What the parts show, for who does not see them: as it is now, and what is new. -->
    <section class="heard" aria-label="What the board shows"><p id="shows"></p></section>
    <div class="heard" id="voice" role="log" aria-label="What is new"></div>
    <div class="below"><p id="info"></p><label id="turning" hidden>Knob <input id="turn" type="range" min="0" max="255" value="128"></label><label class="dial" id="temperature-dial" hidden><span>Temperature</span> <input id="temperature" type="range"><span id="temperature-told"></span></label><label class="dial" id="humidity-dial" hidden><span>Humidity</span> <input id="humidity" type="range"><span id="humidity-told"></span></label></div>
    <pre id="out" tabindex="0" role="region" aria-label="What the program and the page say">The board is coming.</pre>
    <noscript><p>The board runs in a browser that has scripts on.</p></noscript>
    <p class="honest" id="honest">This is SML/M's own compiler and runtime, in your browser. Change the program and press Run.</p>`;

// The player of a page with these programs, of which the first is shown, on these boards,
// of which each program's is one.  The way back from the visitor's text calls a program by
// this word.
export function playerOf(programs: readonly Choice[], boards: readonly Drawn[], word = "example"): Readonly<Record<"sheets" | "run" | "back" | "keys" | "stage", string>> {
  for (const { name, board } of programs) {
    if (!NAME.test(name) || name === SHARED) throw new Error(`no program of a page can be called ${name}`);
    if (!boards.some((drawn) => drawn.board === board)) throw new Error(`${name} is for ${board}, which its page does not draw`);
  }
  const shown = programs[0]!;
  return {
    sheets: programs.map((program) => sheetOf(program, program === shown)).join("\n    "),
    run: `<button id="go" type="button" aria-disabled="true">Run</button>`,
    back: `<button id="back" type="button" hidden>Put the ${word} back</button>`,
    keys: `<p class="keys" id="keys">In the text, Ctrl+Enter runs the program, and Tab leaves the text.</p>`,
    stage: stageOf(boards.map(({ board, picture }) =>
      `<div class="drawn" data-board="${board}"${hiddenBut(board === shown.board)}>${picture}</div>`).join("")),
  };
}
