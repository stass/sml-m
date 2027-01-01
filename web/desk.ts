// desk: the texts of a page's programs in their editors, one program shown at a time: as
// it ships, or as the visitor left it.  A program that came in a link has a place of its own
// beside them, so it takes the place of no text of the visitor's.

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
  // The sheet in the page that has the two texts of an example as they ship.
  sheet(name: string): Element;
  // Puts the program back as it came, or the visitor's text again.  Its words at first are
  // those for a program of the site.
  back: HTMLElement;
  storage: Storage | undefined;
  // The visitor changed a text, which the browser keeps, or not.
  changed(isKept: boolean): void;
  // Another text of the same example is there, by the button.
  replaced(): void;
  // A key asks for Run.
  run(): void;
};

export type Desk = {
  // The example shown, its texts, and whether these are the ones that ship, or the ones
  // that a link brought.
  name(): string;
  texts(): Texts;
  isShipped(): boolean;
  isOfLink(): boolean;
  // The link of the program shown, if it came in one, and the link whose program the
  // visitor changed last.
  link(): string | undefined;
  lastLink(): string | undefined;
  choose(name: string): void;
  // Puts what a link holds in the place for it, or what the visitor made of the same
  // link's program.
  hold(link: string, texts: Texts): void;
  // What puts the visitor's text of the program shown in the place of this one's too; nothing
  // where the one shown stands as it came, where a text of the visitor's is kept for this one,
  // in another tab too, or where no text can be changed.
  carry(name: string): (() => void) | undefined;
  // Marks these places, in place of others.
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
  const putBack = page.back.textContent;
  const textsOf = ({ program, project }: Example): Texts => ({ program: program.text(), project: project.text() });

  function put({ program, project }: Example, texts: Texts): void {
    program.put(texts.program);
    project.put(texts.project);
  }

  function madeExample(name: string): Example {
    const place = (kind: string): HTMLElement => page.sheet(name).querySelector<HTMLElement>(`.${kind} .pair`)!;
    const program = madeEditor(place("program"), `The program, ${fileOf(name)}.sml`, paintedProgram, changed, page.run);
    const project = madeEditor(place("project"), `The project file, ${fileOf(name)}.toml`, paintedProject, changed, page.run);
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

  let isReadOnly = false;
  const isFirst = (): boolean => same(textsOf(shown), shown.first);
  const isShared = (): boolean => shown.name === SHARED;

  function keep(): boolean {
    if (!isFirst()) return kept.keep(shown.key, { ...textsOf(shown), isAside: false });
    if (shown.aside !== undefined) return kept.keep(shown.key, { ...shown.aside, isAside: true });
    kept.forget(shown.key);
    return true;
  }

  function offerBack(): void {
    page.back.hidden = isFirst() && shown.aside === undefined;
    page.back.textContent = isFirst() ? "Take my text again" : isShared() ? "Put the link's program back" : putBack;
  }

  function changed(): void {
    mark([]);
    offerBack();
    page.changed(keep());
  }

  function mark(places: readonly Mark[]): void {
    for (const source of ["program", "project"] as const) {
      shown[source].mark(places.filter((place) => place.source === source));
    }
  }

  page.back.addEventListener("click", () => {
    const texts = isFirst() ? shown.aside : shown.first;
    if (texts === undefined) return;
    shown.aside = isFirst() ? undefined : textsOf(shown);
    put(shown, texts);
    keep();
    offerBack();
    page.replaced();
  });

  return {
    name: () => shown.name,
    texts: () => textsOf(shown),
    isShipped: () => !isShared() && isFirst(),
    isOfLink: () => isShared() && isFirst(),
    link: () => (isShared() ? shown.key : undefined),
    lastLink: () => kept.last(isLink),
    choose(name) {
      shown = examples.find((example) => example.name === name) ?? shown;
      offerBack();
    },
    hold(link, texts) {
      const ofLink = examples.find(({ name }) => name === SHARED)!;
      // First, so that nothing is ever kept under another link than its own.
      ofLink.key = link;
      // As an editor has them, which knows one end of a line.
      ofLink.first = { program: oneEnd(texts.program), project: oneEnd(texts.project) };
      put(ofLink, ofLink.first);
      takeKept(ofLink);
    },
    carry(name) {
      const to = examples.find((example) => example.name === name)!;
      if (isReadOnly || isFirst() || kept.of(to.key) !== undefined) return undefined;
      const texts = textsOf(shown);
      return () => {
        put(to, texts);
        kept.keep(to.key, { ...texts, isAside: false });
      };
    },
    mark,
    light: (key) => shown.project.light((line) => key !== undefined && keyOf(line) === key),
    keyAt: (y) => keyOf(shown.project.lineAt(y) ?? ""),
    keyAtCaret: () => keyOf(shown.project.lineOfCaret() ?? ""),
    readOnly() {
      isReadOnly = true;
      for (const { program, project } of examples) for (const editor of [program, project]) editor.readOnly();
    },
  };
}
