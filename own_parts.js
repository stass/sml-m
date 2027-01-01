// own_parts: the picture of a board to which nothing is wired in the page: what it has is its
// own, each part on its contacts.  A device on another contact has no part.
import { layOver } from "./picture.js";
import { madePointing, pinsOf } from "./pointing.js";
export function madeOwnParts(root, contacts, over, own) {
    const pointing = madePointing(root, contacts);
    const at = (contact) => root.querySelector(`svg [data-contact="${contact}"]`);
    const partAt = (contact) => (Object.hasOwn(own.buttons, contact) ? "button" : own.others[contact]);
    let parts = [];
    // The buttons that a hand has, by their names in the picture.
    let buttons = [];
    function layButtons() {
        for (const contact of Object.keys(own.buttons))
            at(contact).setAttribute("data-hand", String(buttons.indexOf(contact)));
        over.potentiometer.hidden = true;
        over.buttons.forEach((each, i) => {
            const contact = buttons[i];
            each.hidden = contact === undefined;
            if (contact === undefined)
                return;
            const [left, top] = own.buttons[contact];
            layOver(each, [left - own.reach, top - own.reach, 2 * own.reach, 2 * own.reach], [0, 0, own.width, own.height]);
        });
    }
    return {
        ...pointing,
        place(bench) {
            const pins = bench.map((placed) => pinsOf(contacts, placed)[0] ?? "");
            const isOwn = bench.map(({ part }, device) => partAt(pins[device]) === part);
            // As many as a hand can have, by the order in which the program names them.
            const pressed = bench.flatMap(({ part }, device) => (part === "button" && isOwn[device] ? [device] : [])).slice(0, over.buttons.length);
            const stands = bench.map(({ part }, device) => isOwn[device] && (part !== "button" || pressed.includes(device)));
            parts = bench.map(({ part }, device) => (stands[device] ? part : undefined));
            buttons = pressed.map((device) => pins[device]);
            pointing.lay(bench, stands.map((stand, device) => (stand ? at(pins[device]) : undefined)));
            layButtons();
            own.quiet();
            return stands;
        },
        show(device, reading) {
            const part = parts[device];
            if (part !== undefined)
                own.show(part, reading);
        },
        darken: own.quiet,
        press(button, down) {
            const contact = buttons[button];
            if (contact !== undefined)
                at(contact).classList.toggle("down", down);
        },
        turn() { },
    };
}
