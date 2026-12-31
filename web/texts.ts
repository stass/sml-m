// texts: the visitor's last text of each example, in the browser's own storage for this
// site, so that a reload loses nothing.  Nothing else is kept, and nothing is sent.

export type Texts = { readonly project: string; readonly program: string };
// isAside: the example stands in its place, and the visitor can take it again.
export type Own = Texts & { readonly isAside: boolean };

export type Kept = {
  of(name: string): Own | undefined;
  // The example whose text was changed last, of those not put aside.
  last(): string | undefined;
  // Whether the browser kept it.
  keep(name: string, own: Own): boolean;
  forget(name: string): void;
};

const KEY = "sml-m.texts";

type Row = readonly [name: string, project: string, program: string, isAside: boolean];
const isRow = (value: unknown): value is Row =>
  Array.isArray(value) && value.length === 4 && value.slice(0, 3).every((each) => typeof each === "string") && typeof value[3] === "boolean";

// A browser may have no storage for a page, or refuse it: then storage is undefined, or
// throws at a call.
export function madeKept(storage: Pick<Storage, "getItem" | "setItem"> | undefined): Kept {
  // What this page knows of, for a browser that keeps nothing.
  let known: readonly Row[] = [];

  // The one changed last at the end.  They are read each time, since another tab of the
  // same page keeps its own there.
  function rows(): readonly Row[] {
    try {
      const text = storage?.getItem(KEY);
      if (typeof text !== "string") return known;
      const read: unknown = JSON.parse(text);
      return Array.isArray(read) ? read.filter(isRow) : [];
    } catch {
      return known;
    }
  }
  function write(next: readonly Row[]): boolean {
    known = next;
    try {
      storage?.setItem(KEY, JSON.stringify(next));
      return storage !== undefined;
    } catch {
      return false;
    }
  }
  const others = (name: string): Row[] => rows().filter(([other]) => other !== name);

  return {
    of(name) {
      const row = rows().find(([other]) => other === name);
      return row && { project: row[1], program: row[2], isAside: row[3] };
    },
    last: () => rows().findLast(([, , , isAside]) => !isAside)?.[0],
    keep: (name, { project, program, isAside }) => write([...others(name), [name, project, program, isAside]]),
    forget: (name) => void write(others(name)),
  };
}
