// desk: the examples' texts in their editors, one example shown at a time: as they ship,
// or as the visitor left them.

import { madeEditor, type Editor } from "./editor.ts";
import type { Mark } from "./page_tables.ts";
import { paintedProgram, paintedProject } from "./paint.ts";
import { madeKept, type Texts } from "./texts.ts";

type Example = {
  readonly name: string;
  readonly shipped: Texts;
  readonly program: Editor;
  readonly project: Editor;
  // The visitor's text, where the example was put back in its place.
  aside: Texts | undefined;
};

export type Page = {
  // The sheet in the page that has the two texts of an example as they ship.
  sheet(name: string): Element;
  // Puts the example back as it ships, or the visitor's text again.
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
  // The example shown, its texts, and whether these are the ones that ship.
  name(): string;
  texts(): Texts;
  isShipped(): boolean;
  choose(name: string): void;
  // Marks these places, in place of others.
  mark(places: readonly Mark[]): void;
  // Lights the line of the project file that gives a value to the key.
  light(key: string | undefined): void;
  // What the line at this height of the window gives a value to.
  keyAt(y: number): string | undefined;
  readOnly(): void;
};

const keyOf = (line: string): string | undefined => /^\s*([^\s=]+)\s*=/.exec(line)?.[1];
const same = (one: Texts, other: Texts): boolean => one.program === other.program && one.project === other.project;

// The example of the names that was changed last is shown at first, or the first.
export function madeDesk(names: readonly string[], page: Page): Desk {
  const kept = madeKept(page.storage);
  const textsOf = ({ program, project }: Example): Texts => ({ program: program.text(), project: project.text() });

  function put({ program, project }: Example, texts: Texts): void {
    program.put(texts.program);
    project.put(texts.project);
  }

  function madeExample(name: string): Example {
    const place = (kind: string): HTMLElement => page.sheet(name).querySelector<HTMLElement>(`.${kind} .pair`)!;
    const program = madeEditor(place("program"), `The program, ${name}.sml`, paintedProgram, changed, page.run);
    const project = madeEditor(place("project"), `The project file, ${name}.toml`, paintedProject, changed, page.run);
    const shipped = { program: program.text(), project: project.text() };
    const own = kept.of(name);
    const example: Example = { name, shipped, program, project, aside: own?.isAside ? own : undefined };
    if (own?.isAside === false) put(example, own);
    return example;
  }

  const examples = names.map(madeExample);
  let shown = examples.find(({ name }) => name === kept.last()) ?? examples[0]!;

  const isShipped = (): boolean => same(textsOf(shown), shown.shipped);

  function keep(): boolean {
    if (!isShipped()) return kept.keep(shown.name, { ...textsOf(shown), isAside: false });
    if (shown.aside !== undefined) return kept.keep(shown.name, { ...shown.aside, isAside: true });
    kept.forget(shown.name);
    return true;
  }

  function offerBack(): void {
    page.back.hidden = isShipped() && shown.aside === undefined;
    page.back.textContent = isShipped() ? "Take my text again" : "Put the example back";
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
    const texts = isShipped() ? shown.aside : shown.shipped;
    if (texts === undefined) return;
    shown.aside = isShipped() ? undefined : textsOf(shown);
    put(shown, texts);
    keep();
    offerBack();
    page.replaced();
  });

  return {
    name: () => shown.name,
    texts: () => textsOf(shown),
    isShipped,
    choose(name) {
      shown = examples.find((example) => example.name === name) ?? shown;
      offerBack();
    },
    mark,
    light: (key) => shown.project.light((line) => key !== undefined && keyOf(line) === key),
    keyAt(y) {
      const line = shown.project.lineAt(y);
      return line === undefined ? undefined : keyOf(line);
    },
    readOnly() {
      for (const { program, project } of examples) for (const editor of [program, project]) editor.readOnly();
    },
  };
}
