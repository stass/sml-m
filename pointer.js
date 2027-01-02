// pointer: the line of the project file and the part in the picture that a device joins
// are marked together, by what a pointer is on or by where the caret is.
import { called } from "./bench_words.js";
import { show } from "./text.js";
const HINT = "Point at a pin, a part or a line of the project file.";
// Hears the pointer and the caret.  The function that is given takes every mark away.
export function madePointer({ board, tools, info, desk, bench, picture }) {
    function pointAt(device, words = HINT) {
        const placed = device === undefined ? undefined : bench()[device];
        const contact = placed?.contacts[0];
        picture().mark(device);
        show(info, contact === undefined ? words
            : `${placed.field}: ${called(placed.part)} on ${picture().described(contact)}`);
        desk.light(placed?.field);
    }
    function pointAtKey(key) {
        const device = bench().findIndex(({ field }) => field === key);
        pointAt(device < 0 ? undefined : device);
    }
    board.addEventListener("pointerover", ({ target }) => {
        const under = target;
        pointAt(picture().deviceAt(under), under.closest("[data-says]")?.dataset["says"]);
    });
    tools.addEventListener("pointermove", ({ target, clientY }) => pointAtKey(target.closest(".project") === null ? desk.keyAtCaret() : desk.keyAt(clientY)));
    for (const place of [board, tools]) {
        // A finger that is lifted leaves too, and what it asked for stays.
        place.addEventListener("pointerleave", ({ pointerType }) => {
            if (pointerType !== "touch")
                pointAtKey(desk.keyAtCaret());
        });
    }
    // In the project file the caret points as well, wherever a key or a finger has put it,
    // until the focus goes elsewhere.  A press on the board has already pointed there.
    for (const moved of ["keyup", "click"]) {
        tools.addEventListener(moved, ({ target }) => {
            if (target.closest(".project") !== null)
                pointAtKey(desk.keyAtCaret());
        });
    }
    tools.addEventListener("focusout", ({ relatedTarget: next }) => {
        if (next !== null && !board.contains(next))
            pointAt(undefined);
    });
    return () => pointAt(undefined);
}
