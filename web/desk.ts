// desk: the texts of a page's programs in their editors, each as it ships or as the visitor
// left it.  One program is shown, or is the one that was run last where all are in sight.  A
// program that came in a link has a place of its own beside them, so it takes the place of no
// text of the visitor's.

import { madeEditor, type Editor } from "./editor.ts";
import { isLink } from "./link.ts";
import type { Mark } from "./page_tables.ts";
import { paintedProgram, paintedProject } from "./paint.ts";
import { fileOf, madeKept, SHARED, type Texts } from "./texts.ts";

type Example = {
  readonly name: string;
  // What the visitor's text of it is kept under: the name, or the link that it came in.
  key: string;
  // The texts as they came, from the site or in a link.
  first: Texts;
  readonly program: Editor;
  readonly project: Editor;
  // The visitor's text, where the first one was put back in its place.
  aside: Texts | undefined;
};

export type Page = {
  // The place of an example's program or project file in the page, which has the text that ships.
  place(name: string, kind: "program" | "project"): HTMLElement;
  // Puts the program back as it came, or the visitor's text again: one button for all examples,
  // which is the shown one's, or one for each.  Its words at first are those for a program of
  // the site.
  back(name: string): HTMLElement;
  storage: Storage | undefined;
  // The visitor changed a text of the example, which the browser keeps, or not.
  changed(name: string, isKept: boolean): void;
  // Another text of the example is there, by its button, and the browser keeps that, or not.
  replaced(name: string, isKept: boolean): void;
  // A key in a text of the example asks for Run.
  run(name: string): void;
};

export type Desk = {
  // The example shown.
  name(): string;
  // The texts of an example, and whether they are the ones that ship; and whether the ones shown
  // are as a link brought them.
  texts(name: string): Texts;
  isShipped(name: string): boolean;
  isOfLink(): boolean;
  // The link of the program shown, if it came in one, and the link whose program the
  // visitor changed last.
  link(): string | undefined;
  lastLink(): string | undefined;
  choose(name: string): void;
  // Puts what a link holds in the place for it, or what the visitor made of the same
  // link's program.
  hold(link: string, texts: Texts): void;
  // Marks these places of the texts shown, in place of others.
  mark(places: readonly Mark[]): void;
  // Lights the line of the project file that gives a value to the key.
  light(key: string | undefined): void;
  // What the line at this height of the window gives a value to.
  keyAt(y: number): string | undefined;
  // What the line that the caret is in gives a value to.
  keyAtCaret(): string | undefined;
  readOnly(): void;
};

const keyOf = (line: string): string | undefined => /^\s*([^\s=]+)\s*=/.exec(line)?.[1];
const oneEnd = (text: string): string => text.replace(/\r\n?/g, "\n");
const same = (one: Texts, other: Texts): boolean => one.program === other.program && one.project === other.project;

// The program of the names that was changed last is shown at first, or the first.
export function madeDesk(names: readonly string[], page: Page): Desk {
  const kept = madeKept(page.storage);
  const putBack = page.back(names[0]!).textContent;
  const textsOf = ({ program, project }: Example): Texts => ({ program: program.text(), project: project.text() });

  function put({ program, project }: Example, texts: Texts): void {
    program.put(texts.program);
    project.put(texts.project);
  }

  function madeExample(name: string): Example {
    const changes = (): void => changed(example);
    const runs = (): void => page.run(name);
    const program = madeEditor(page.place(name, "program"), `The program, ${fileOf(name)}.sml`, paintedProgram, changes, runs);
    const project = madeEditor(page.place(name, "project"), `The project file, ${fileOf(name)}.toml`, paintedProject, changes, runs);
    const example: Example = { name, key: name, first: { program: program.text(), project: project.text() }, program, project, aside: undefined };
    takeKept(example);
    return example;
  }

  function takeKept(example: Example): void {
    const own = kept.of(example.key);
    example.aside = own?.isAside ? own : undefined;
    if (own?.isAside === false) put(example, own);
  }

  const examples = names.map(madeExample);
  let shown = examples.find(({ name }) => name === kept.last((last) => names.includes(last))) ?? examples[0]!;

  const exampleOf = (name: string): Example => examples.find((example) => example.name === name)!;
  const isFirst = (example: Example): boolean => same(textsOf(example), example.first);
  const isShared = ({ name }: Example): boolean => name === SHARED;

  function keep(example: Example): boolean {
    const { key, aside } = example;
    if (!isFirst(example)) return kept.keep(key, { ...textsOf(example), isAside: false });
    if (aside !== undefined) return kept.keep(key, { ...aside, isAside: true });
    kept.forget(key);
    return true;
  }

  function offerBack(example: Example): void {
    const back = page.back(example.name);
    back.hidden = isFirst(example) && example.aside === undefined;
    back.textContent = isFirst(example) ? "Take my text again" : isShared(example) ? "Put the link's program back" : putBack;
  }

  function mark(example: Example, places: readonly Mark[]): void {
    for (const source of ["program", "project"] as const) {
      example[source].mark(places.filter((place) => place.source === source));
    }
  }

  function changed(example: Example): void {
    mark(example, []);
    offerBack(example);
    page.changed(example.name, keep(example));
  }

  const ofButton = (back: HTMLElement): Example =>
    (page.back(shown.name) === back ? shown : examples.find(({ name }) => page.back(name) === back)!);
  function exchange(example: Example): void {
    const texts = isFirst(example) ? example.aside : example.first;
    if (texts === undefined) return;
    example.aside = isFirst(example) ? undefined : textsOf(example);
    put(example, texts);
    const isKept = keep(example);
    offerBack(example);
    page.replaced(example.name, isKept);
  }
  for (const back of new Set(names.map(page.back))) {
    offerBack(ofButton(back));
    back.addEventListener("click", () => exchange(ofButton(back)));
  }

  return {
    name: () => shown.name,
    texts: (name) => textsOf(exampleOf(name)),
    isShipped: (name) => !isShared(exampleOf(name)) && isFirst(exampleOf(name)),
    isOfLink: () => isShared(shown) && isFirst(shown),
    link: () => (isShared(shown) ? shown.key : undefined),
    lastLink: () => kept.last(isLink),
    choose(name) {
      shown = exampleOf(name);
      offerBack(shown);
    },
    hold(link, texts) {
      const ofLink = exampleOf(SHARED);
      // First, so that nothing is ever kept under another link than its own.
      ofLink.key = link;
      // As an editor has them, which knows one end of a line.
      ofLink.first = { program: oneEnd(texts.program), project: oneEnd(texts.project) };
      put(ofLink, ofLink.first);
      takeKept(ofLink);
    },
    mark: (places) => mark(shown, places),
    light: (key) => shown.project.light((line) => key !== undefined && keyOf(line) === key),
    keyAt: (y) => keyOf(shown.project.lineAt(y) ?? ""),
    keyAtCaret: () => keyOf(shown.project.lineOfCaret() ?? ""),
    readOnly() {
      for (const { program, project } of examples) for (const editor of [program, project]) editor.readOnly();
    },
  };
}
