// pointing: which device of the program a place of a picture belongs to, and the words for
// a contact: alike for the picture of every board, whose contacts are marked data-contact
// and whose parts data-part.
// The pins of a device in the picture's names, or none where it has not got its contact.
export const pinsOf = (contacts, { contacts: [name] }) => (name === undefined ? undefined : contacts[name]) ?? [];
export function madePointing(root, contacts) {
    let pins = [];
    let drawn = [];
    return {
        lay(bench, standing) {
            pins = bench.map((placed) => pinsOf(contacts, placed));
            drawn = standing;
        },
        mark(device) {
            for (const element of root.querySelectorAll("svg .lit"))
                element.classList.remove("lit");
            if (device !== undefined)
                drawn[device]?.classList.add("lit");
        },
        deviceAt(element) {
            const part = element.closest("[data-part]")?.getAttribute("data-part");
            const pin = element.closest("[data-contact]")?.getAttribute("data-contact");
            const device = pin != null
                ? pins.findIndex((each) => each.includes(pin))
                : drawn.findIndex((each) => part != null && each?.getAttribute("data-part") === part);
            return device < 0 ? undefined : device;
        },
        described(contact) {
            const drawnPins = [...root.querySelectorAll("[data-contact]")];
            const says = (contacts[contact] ?? []).map((pin) => drawnPins.find((each) => each.getAttribute("data-contact") === pin).getAttribute("data-says"));
            return says.join(", and ") || contact;
        },
    };
}
