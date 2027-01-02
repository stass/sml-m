// steps: the steps of a tutorial, whose page has a board in it.  A step is a section of the
// page, below a heading of the second rank, that has the whole of a program: a block behind
// whose word sml stands the name of its file.  Its project file is the last such block of
// toml up to there, so a step with the wires of the one before it says nothing of them.  The
// picture of its board is the one in the section that is called as the page is, with the number
// of the step.

import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { basename, dirname, join } from "node:path";
import type { DrawnBoard } from "./boards.ts";
import type { Page } from "./guide.ts";
import { readMarkdown, type Heading, type Pictured, type Written } from "./markdown.ts";
import { refuse } from "./refusal.ts";

export type Step = {
  // Its program's name, which is its place on the site.
  readonly name: string;
  readonly board: DrawnBoard["name"];
  readonly heading: Heading;
  readonly program: string;
  readonly project: string;
  readonly picture: Pictured | undefined;
  // The file of the page, and the lines there where the blocks of the program and of the
  // project file begin.
  readonly file: string;
  readonly line: number;
  readonly projectLine: number;
};

// The name of the picture of a page's step of this number, from 1.
export const pictureOf = (file: string, number: number): string => `${basename(file, ".md")}-${number}.svg`;

// The step that ends with this program, the one behind so many others of its page.
function stepWith({ file, at, board }: Page, { name, text, section, line }: Written, project: Written | undefined, before: readonly Pick<Step, "heading">[]): Omit<Step, "picture"> {
  const wrong = (why: string): never => refuse(`${file}:${line}: ${why}`);
  const called = name.replace(/\.sml$/, "");
  if (!/^[\w-]+$/.test(called)) return wrong(`a step's program has a name of letters, digits, _ and -, and not ${name}`);
  if (section?.level !== 2) return wrong("a step's program stands below a heading of the second rank");
  if (before.at(-1)?.heading === section) return wrong("a step has one program");
  if (project?.name !== `${called}.toml`) return wrong(`no ${called}.toml stands before the step's program`);
  return { name: `${at}${before.length + 1}/${called}`, board: board!, heading: section, program: text, project: project.text, file, line, projectLine: project.line };
}

// None for a page without a board.
export function stepsOf(page: Page): readonly Step[] {
  if (page.board === undefined) return [];
  const steps: Omit<Step, "picture">[] = [];
  const pictures: Pictured[] = [];
  let project: Written | undefined;
  readMarkdown(page.file, readFileSync(page.file, "utf8"), {
    linked: (to) => to, pictured: (from) => from,
    drawn(picture) {
      pictures.push(picture);
      return undefined;
    },
    written(file, markup) {
      if (file.name.endsWith(".toml")) project = file;
      if (file.name.endsWith(".sml")) steps.push(stepWith(page, file, project, steps));
      return markup;
    },
  });
  if (steps.length === 0) refuse(`${page.file} has a board and no step`);
  return steps.map((step, i) => ({
    ...step, picture: pictures.find(({ from, section }) => section === step.heading && basename(from) === pictureOf(page.file, i + 1)),
  }));
}

// Writes the two files of a step below a directory, and says where they are.
export function filesOf({ name, program, project }: Step, directory: string): { readonly program: string; readonly project: string } {
  const files = { program: join(directory, `${name}.sml`), project: join(directory, `${name}.toml`) };
  mkdirSync(dirname(files.program), { recursive: true });
  writeFileSync(files.program, program);
  writeFileSync(files.project, project);
  return files;
}
