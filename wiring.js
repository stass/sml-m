// wiring: where everything on the drawn board lies, and the way of a wire over it.
//
// The unit is a tenth of an inch, which is the pitch of the pins and of the holes.
// (u, v) runs along the Pico from its USB end, and across it from the side of pin 40,
// at v = 5, to the side of pin 1, at v = 12.  The board lies on its side, with the
// USB end to the right.
export const SCALE = 10;
export const WIDTH = 33.6;
export const HEIGHT = 20.8;
const LENGTH = 32;
const TOP = 19.4;
// The pins from the USB end: 1 to 20, and 40 down to 21 on the other side.
export const NEAR = "GP0 GP1 GND GP2 GP3 GP4 GP5 GND GP6 GP7 GP8 GP9 GND GP10 GP11 GP12 GP13 GND GP14 GP15".split(" ");
export const FAR = "VBUS VSYS GND EN 3V3 VREF GP28 GND GP27 GP26 RUN GP22 GND GP21 GP20 GP19 GP18 GND GP17 GP16".split(" ");
// The rows of holes, one on either side of the Pico, in which a wire from a pin begins.
const NEAR_ROW = 14;
const FAR_ROW = 3;
const rounded = (number) => Number(number.toFixed(2));
export const x = (u) => rounded((LENGTH - u) * SCALE);
export const y = (v) => rounded((TOP - v) * SCALE);
export const at = ([u, v]) => `${x(u)} ${y(v)}`;
export const line = (points) => `M${points.map(at).join("L")}`;
// The ends of a wire: lines of no length, which their round ends make dots.
export const tips = (points) => [points[0], points.at(-1)].map((point) => `M${at(point)}h0`).join("");
// Where the pins of the screen are, which stands behind the breadboard, and those of the
// strip, which lies before it.
const SCREEN_ROW = 20.2;
const STRIP_ROW = -2.9;
// Of the parts whose wire goes to the second of their legs.
const onSecondLeg = { spot: "below", wires: [{ joins: [25, FAR_ROW], over: 15.6, under: 2.55, aside: 21.2 }] };
export const places = {
    light: { spot: "above", wires: [{ joins: [23, NEAR_ROW], over: 14.45, under: 2.1, aside: 22 }] },
    button: { spot: "gap", wires: [{ joins: [28, NEAR_ROW], over: 15.05, under: 1.35, aside: 21.6 }] },
    potentiometer: onSecondLeg,
    buzzer: { spot: "below", wires: [{ joins: [23, FAR_ROW], over: 15.6, under: 2.55, aside: 21.2 }] },
    dht11: onSecondLeg,
    dht22: onSecondLeg,
    // The data and the clock of its bus.  From the far side of the Pico they go around the
    // breadboard.
    screen: {
        spot: "behind",
        wires: [
            { joins: [21, SCREEN_ROW], over: 19.05, under: -1.85, aside: 32.2 },
            { joins: [23, SCREEN_ROW], over: 18.65, under: -1.45, aside: 31.8 },
        ],
    },
    strip: { spot: "before", wires: [{ joins: [5, STRIP_ROW], over: 16.55, under: -2.3, aside: 20.85 }] },
};
export const canStand = (part) => Object.hasOwn(places, part);
function holeOf(contact) {
    const near = NEAR.indexOf(contact);
    if (near >= 0)
        return [near + 1, NEAR_ROW];
    const far = FAR.indexOf(contact);
    if (far < 0)
        throw new Error(`the picture has no pin ${contact}`);
    return [far + 1, FAR_ROW];
}
// The way from a pin along the lanes of the wire.
function wayOf({ joins, over, under, aside }, contact) {
    const from = holeOf(contact);
    const laneAt = (row) => (row > FAR_ROW ? over : under);
    const [first, last] = [laneAt(from[1]), laneAt(joins[1])];
    const across = first === last ? [] : [[aside, first], [aside, last]];
    return [from, [from[0], first], ...across, [joins[0], last], joins];
}
// The ways from the pins to the part, one for each of its wires.
export const waysTo = (part, contacts) => places[part].wires.map((wire, i) => wayOf(wire, contacts[i]));
// The middle of the button and of the knob.
export const BUTTON = [29, 8.5];
export const KNOB = [25, 5.7];
// The screen's dots, as units of the picture: where the first one is, and how large each.
export const GLASS = { left: 40, top: -162, dot: 2 };
// The strip's LEDs in rows of so many, the first at the right, where its wires come, and
// each row back from the end of the one before.
export const LEDS_IN_ROW = 32;
export const LED_PITCH = 10;
const STRIP_TOP = y(STRIP_ROW) + 4;
export function ledAt(index) {
    const [row, along] = [Math.floor(index / LEDS_IN_ROW), index % LEDS_IN_ROW];
    const column = row % 2 === 0 ? LEDS_IN_ROW - 1 - along : along;
    return [8 + LED_PITCH * column, STRIP_TOP + LED_PITCH * row];
}
// What the picture shows from the top, in its units, and how high that is: the
// breadboard, with the screen behind it or the strip of so many LEDs before it.
export function heightWith(hasScreen, leds) {
    const top = hasScreen ? -178 : 0;
    const bottom = leds === 0 ? HEIGHT * SCALE : STRIP_TOP + LED_PITCH * Math.ceil(leds / LEDS_IN_ROW) + 6;
    return [top, bottom - top];
}
// How far the knob turns to either side of its middle, in degrees.
export const HALF_TURN = 135;
