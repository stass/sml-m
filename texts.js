// texts: the visitor's last text of each example, and of each program that came in a link,
// in the browser's own storage for this site, so that a reload loses nothing.  Nothing
// else is kept, and nothing is sent.  A text is kept under the name of its example, or
// under its link.
const KEY = "sml-m.texts";
// The name of the place for a program that comes in a link, where a page has one.
export const SHARED = "shared";
// What the files of a program are called: its name is its place on the site, and may have
// directories.
export const fileOf = (name) => name.slice(name.lastIndexOf("/") + 1);
const isRow = (value) => Array.isArray(value) && value.length === 4 && value.slice(0, 3).every((each) => typeof each === "string") && typeof value[3] === "boolean";
// A browser may have no storage for a page, or refuse it: then storage is undefined, or
// throws at a call.
export function madeKept(storage) {
    // What the browser did not keep, by the name, undefined where it did not forget.  This
    // page has it until it is left.
    const unkept = new Map();
    // The one changed last at the end.  They are read each time, since another tab of the
    // same page keeps its own there.
    function stored() {
        try {
            const read = JSON.parse(storage?.getItem(KEY) ?? "[]");
            return Array.isArray(read) ? read.filter(isRow) : [];
        }
        catch {
            return [];
        }
    }
    const rows = () => [...stored().filter(([name]) => !unkept.has(name)), ...[...unkept.values()].filter((row) => row !== undefined)];
    // Puts the row in place of the one of the name, or takes that away.  What was not kept
    // before is not tried again: it may be too long, and then nothing after it would be kept.
    function write(name, row) {
        unkept.delete(name);
        const others = stored().filter(([other]) => other !== name);
        try {
            if (storage === undefined)
                throw new Error("no storage");
            storage.setItem(KEY, JSON.stringify(row === undefined ? others : [...others, row]));
            return true;
        }
        catch {
            unkept.set(name, row);
            return false;
        }
    }
    return {
        of(name) {
            const row = rows().find(([other]) => other === name);
            return row && { project: row[1], program: row[2], isAside: row[3] };
        },
        last: (fits) => rows().findLast(([name, , , isAside]) => !isAside && fits(name))?.[0],
        keep: (name, { project, program, isAside }) => write(name, [name, project, program, isAside]),
        forget: (name) => void write(name),
    };
}
