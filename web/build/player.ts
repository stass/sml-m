// player: the player as a page's text has it, where its code (web/player.ts) looks for each
// of these by its name or its class.  A page puts two scripts at its head: held.js before the
// first control, and the page's own, which makes the player.  Until that calls
// makeHeldPresses, every button but the landing page's Run is held and does nothing.
//
// The landing page has one editor in sight, one Run and one board for all its programs
// (playerOf).  In a tutorial each step has all of it in its text (stepIn), but for the board,
// which goes to the step that runs (stageOf).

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

// What the page's code knows of a program beside its texts.
const factsOf = ({ name, board, libraries }: Choice): string =>
  `data-of="${name}" data-libraries="${escaped(libraries.join(" "))}" data-board="${board}"`;

// The program and the project file come as markup.
const pairOf = (text: string): string => `<div class="pair"><pre>${text}</pre></div>`;
const programIn = (program: string): string => `<div class="program">${pairOf(program)}</div>`;
const sheetWith = (name: string, facts: string, program: string, project: string): string =>
  `<div class="sheet" ${facts}>\n` +
  `      ${programIn(program)}\n` +
  `      <div class="project"><b>${fileOf(name)}.toml</b><div class="scroll">${pairOf(project)}</div></div>\n` +
  `    </div>`;

// The place for a program that comes in a link, for a page that opens links.
export const sheetForLink = sheetWith(SHARED, `data-of="${SHARED}" hidden`, "", "");

const boardWith = (boards: readonly Drawn[], first: DrawnBoard["name"]): string =>
  `<!-- What a hand takes hold of lies over what is drawn. -->
    <div id="board"><button class="key" id="key" type="button" data-part="button" aria-label="The button on the board" hidden></button><button class="key" id="other-key" type="button" data-part="button" aria-label="Another button on the board" hidden></button><div id="grip" data-part="potentiometer" hidden></div>` +
  `${boards.map(({ board, picture }) => `<div class="drawn" data-board="${board}"${hiddenBut(board === first)}>${picture}</div>`).join("")}</div>`;
// What the parts show, for who does not see them: as it is now, and what is new.
const SHOWS = `<section class="heard" aria-label="What the board shows"><p id="shows"></p></section>`;
const VOICE = `<div class="heard" id="voice" role="log" aria-label="What is new"></div>`;
const SLIDERS = `<button id="clap" type="button" hidden>Clap your hands</button><label id="turning" hidden>Knob <input id="turn" type="range" min="0" max="255" value="128"></label><label class="dial" id="temperature-dial" hidden><span>Temperature</span> <input id="temperature" type="range"><span id="temperature-told"></span></label><label class="dial" id="humidity-dial" hidden><span>Humidity</span> <input id="humidity" type="range"><span id="humidity-told"></span></label>`;
const keysFor = (what: string): string => `<p class="keys" id="keys">In the text, Ctrl+Enter runs the ${what}, and Tab leaves the text.</p>`;

function refuseUnsound(programs: readonly Choice[], boards: readonly Drawn[]): void {
  for (const { name, board } of programs) {
    if (!NAME.test(name) || name === SHARED) throw new Error(`no program of a page can be called ${name}`);
    if (!boards.some((drawn) => drawn.board === board)) throw new Error(`${name} is for ${board}, which its page does not draw`);
  }
}

// The player of a page with these programs, of which the first is shown, on these boards,
// of which each program's is one.
export function playerOf(programs: readonly Choice[], boards: readonly Drawn[]): Readonly<Record<"sheets" | "run" | "back" | "keys" | "stage", string>> {
  refuseUnsound(programs, boards);
  const shown = programs[0]!;
  return {
    sheets: programs.map((choice) => sheetWith(choice.name, factsOf(choice) + hiddenBut(choice === shown), drawnProgram(choice.program), drawnProject(choice.project))).join("\n    "),
    run: `<button class="go" id="go" type="button" aria-disabled="true">Run</button>`,
    back: `<button id="back" type="button" hidden>Put the example back</button>`,
    keys: keysFor("program"),
    stage: `${boardWith(boards, shown.board)}
    ${SHOWS}
    ${VOICE}
    <div class="below"><p id="info"></p>${SLIDERS}</div>
    <pre class="out" id="out" tabindex="0" role="region" aria-label="What the program and the page say">The board is coming.</pre>
    <noscript><p>The board runs in a browser that has scripts on.</p></noscript>
    <p class="honest" id="honest">This is SML/M's own compiler and runtime, in your browser. Change the program and press Run.</p>`,
  };
}

// The board of a page with these steps, which stands nowhere until one of them runs.
export function stageOf(steps: readonly Choice[], boards: readonly Drawn[]): string {
  refuseUnsound(steps, boards);
  return `<div id="stage">
    ${boardWith(boards, steps[0]!.board)}
    ${SHOWS}
    <div class="below">${SLIDERS}</div>
  </div>
  ${VOICE}`;
}

// The project file of a step where the text has it.
export const projectIn = ({ name, project }: Choice): string =>
  `<div class="sheet" data-of="${name}"><div class="project">${pairOf(drawnProject(project))}</div></div>`;

// A step in the text, which its page's code alone makes one to run: its program, its project
// file where the text does not have that, its Run, its board's place with a picture in it, and
// what it says.
export function stepIn(choice: Choice, { number, heading, hasProject, picture, kind }: {
  readonly number: number;
  // The anchor of the step's heading, which names it.
  readonly heading: string;
  readonly hasProject: boolean;
  readonly picture: string;
  // The words of guide.css for the room that the board takes.
  readonly kind: string;
}): string {
  const { name, program, project } = choice;
  const folded = `<details class="project"><summary>The project file, ${fileOf(name)}.toml</summary><div class="scroll">${pairOf(drawnProject(project))}</div></details>`;
  return `<div class="try${kind}" ${factsOf(choice)} role="group" aria-labelledby="${escaped(heading)}">
  <div class="sheet">${programIn(drawnProgram(program))}${hasProject ? "" : folded}</div>
  <div class="act"><button class="go" id="run-${number}" type="button" aria-labelledby="run-${number} ${escaped(heading)}">Run</button><div class="ways"><button class="back" type="button" hidden>Put the step's program back</button></div>${number === 1 ? keysFor("step") : ""}</div>
  <div class="place">${picture}</div>
  <pre class="out" id="said-${number}" tabindex="0" role="region" aria-label="What the program says" aria-labelledby="said-${number} ${escaped(heading)}">Press Run.</pre>
</div>`;
}
