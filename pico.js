// pico: the picture of the Raspberry Pi Pico on its breadboard in the page.  The build drew
// each part in its place; the page shows those that are on its bench, each with its wires to
// the program's contacts.
import { contacts } from "./contacts.js";
import { showing } from "./page_tables.js";
import { colorOf, layOver } from "./picture.js";
import { madePointing, pinsOf } from "./pointing.js";
import { show } from "./text.js";
import { BUTTON, canStand, HALF_TURN, heightWith, KNOB, LED_PITCH, ledAt, LEDS_IN_ROW, line, places, SCALE, tips, waysTo, WIDTH, x, y, } from "./wiring.js";
// The contact of the board's own light, which has no wire.
const OWN = "LED";
// What the picture has for each device of the bench: the board's own light, the part in
// its place, or nothing where that place is taken or there is none.
export function standing(bench) {
    const taken = new Set();
    return bench.map((placed) => {
        const { part } = placed;
        const pins = pinsOf(contacts.pico, placed);
        if (pins.length === 0 || !canStand(part))
            return undefined;
        if (pins[0] === OWN)
            return part === "light" ? OWN : undefined;
        const { spot } = places[part];
        if (taken.has(spot))
            return undefined;
        taken.add(spot);
        return part;
    });
}
// The lit dots of a glass as the outline of an SVG, a dot one wide and high: of each row
// the pieces that have no dark one in them.
export function outlined(dots) {
    const { width } = showing.screen;
    const pieces = [];
    for (let from = dots.indexOf(1); from >= 0;) {
        const rowsEnd = (Math.floor(from / width) + 1) * width;
        let to = from + 1;
        while (to < rowsEnd && dots[to] === 1)
            to++;
        pieces.push(`M${from % width} ${Math.floor(from / width)}h${to - from}v1h${from - to}z`);
        from = dots.indexOf(1, to);
    }
    return pieces.join("");
}
// The place around the middle of a part, as far as a hand can take hold of it.
const around = ([u, v], half) => [x(u + half), y(v + half), 2 * half * SCALE, 2 * half * SCALE];
export function madePico(root, over) {
    const found = (chosen) => root.querySelector(chosen);
    const own = found(`[data-contact="${OWN}"]`);
    const key = found('svg [data-part="button"]');
    key.setAttribute("data-hand", "0");
    const pitch = found(".pitch");
    const hertz = found(".hertz");
    const dots = found(".dots");
    const leds = found(".leds");
    const [led] = leds.children;
    const pointing = madePointing(root, contacts.pico);
    // What is drawn for each device of the bench.
    let drawn = [];
    function glow(element, brightness) {
        element.querySelector(".glow")?.setAttribute("opacity", String(brightness));
    }
    function showPitch(buzzer, reading) {
        glow(buzzer, reading > 0 ? 1 : 0);
        show(pitch, reading > 0 ? String(Math.round(reading)) : "");
        show(hertz, reading > 0 ? "Hz" : "");
    }
    function showColors(colors) {
        leds.querySelectorAll("circle").forEach((lens, i) => lens.setAttribute("fill", colorOf([colors[3 * i], colors[3 * i + 1], colors[3 * i + 2]])));
    }
    function quiet() {
        for (const element of [own, ...root.querySelectorAll("[data-part]")])
            glow(element, 0);
        show(pitch, "");
        show(hertz, "");
        dots.setAttribute("d", "");
        for (const lens of leds.querySelectorAll("circle"))
            lens.setAttribute("fill", "#000");
    }
    function wired(element, ways) {
        const [wires, ends] = [".wire.signal", ".tip.signal"].map((kind) => element.querySelectorAll(kind));
        ways.forEach((way, i) => {
            wires[i].setAttribute("d", line(way));
            ends[i].setAttribute("d", tips(way));
        });
        return element;
    }
    // Lays a strip of so many LEDs.
    function layStrip(count) {
        leds.replaceChildren(...Array.from({ length: count }, (_, i) => {
            const each = led.cloneNode(true);
            each.setAttribute("transform", `translate(${ledAt(i).join(" ")})`);
            return each;
        }));
        const [[right, top], [left], [, bottom]] = [ledAt(0), ledAt(Math.min(count, LEDS_IN_ROW) - 1), ledAt(count - 1)];
        const tape = found(".tape");
        // As long as its LEDs, and at least as its three pads.
        const from = Math.min(left, 260) - 4;
        tape.setAttribute("x", String(from));
        tape.setAttribute("y", String(top - 4));
        tape.setAttribute("width", String(right + LED_PITCH + 4 - from));
        tape.setAttribute("height", String(bottom - top + LED_PITCH + 8));
    }
    // Lays the picture of a bench that has these parts.
    function layFrame(has, count) {
        const [top, height] = heightWith(has("screen"), count);
        found("svg").setAttribute("viewBox", `0 ${top} ${WIDTH * SCALE} ${height}`);
        const all = [0, top, WIDTH * SCALE, height];
        layOver(over.buttons[0], around(BUTTON, 2.1), all);
        layOver(over.potentiometer, around(KNOB, 2.7), all);
        // The breadboard has a place for one button.
        over.buttons.forEach((each, i) => { each.hidden = i > 0 || !has("button"); });
        over.potentiometer.hidden = !has("potentiometer");
    }
    return {
        ...pointing,
        place(bench) {
            const stand = standing(bench);
            drawn = stand.map((stands, device) => {
                if (stands === undefined)
                    return undefined;
                if (stands === OWN)
                    return own;
                return wired(found(`svg [data-part="${stands}"]`), waysTo(stands, pinsOf(contacts.pico, bench[device])));
            });
            pointing.lay(bench, drawn);
            for (const element of root.querySelectorAll("svg [data-part]")) {
                element.classList.toggle("away", !drawn.includes(element));
            }
            const count = bench[stand.indexOf("strip")]?.width ?? 0;
            if (count > 0)
                layStrip(count);
            layFrame((part) => stand.includes(part), count);
            quiet();
            return drawn.map((element) => element !== undefined);
        },
        show(device, reading) {
            const element = drawn[device];
            if (element === undefined)
                return;
            const part = element.getAttribute("data-part");
            if (typeof reading === "number") {
                if (part === "buzzer")
                    showPitch(element, reading);
                else
                    glow(element, reading);
            }
            else if (part === "screen")
                dots.setAttribute("d", outlined(reading));
            else if (part === "strip")
                showColors(reading);
        },
        darken: quiet,
        press(button, down) {
            if (button === 0)
                key.classList.toggle("down", down);
        },
        turn(share) {
            found(".hand").setAttribute("transform", `rotate(${(2 * share - 1) * HALF_TURN})`);
        },
    };
}
