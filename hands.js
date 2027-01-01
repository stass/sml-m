// hands: what a visitor's hand does at the parts that take something: buttons, each of which
// is down while a pointer or a key is on it, a knob that is dragged around or moved by a
// slider, and a thermometer with a slider for each of its two numbers.
import { takes } from "./page_tables.js";
import { show } from "./text.js";
import { HALF_TURN } from "./wiring.js";
// A press lasts at least so long, however short the tap: a program looks at a button some
// hundred times a second.
const SHORTEST_PRESS_MS = 60;
// Nearer than so many pixels to its middle, a hand has no direction.
const NEAREST = 6;
// The knob's share of its turn once a hand has gone around it from one angle to another,
// in degrees, by the shorter way.  A knob stops at either end.
export function turned(share, from, to) {
    const by = ((((to - from + 180) % 360) + 360) % 360) - 180;
    return Math.min(1, Math.max(0, share + by / (2 * HALF_TURN)));
}
export const valueAt = (what, share) => Math.round(takes[what].low + share * (takes[what].high - takes[what].low));
// A value of a thermometer, which is in tenths, in words.
const UNITS = { temperature: "\u00B0C", humidity: "%" };
export const valueSaid = (what, tenths) => {
    const { name, step } = takes[what];
    const digits = step % 10 === 0 ? 0 : 1;
    return `${(tenths / 10).toFixed(digits)} ${UNITS[name]}`;
};
export function madeHands({ keys, knob, slider, label, dials, picture, does }) {
    let potentiometer;
    let share = 0;
    function turnTo(next) {
        share = next;
        picture.turn(share);
        slider.valueAsNumber = share * Number(slider.max);
        slider.setAttribute("aria-valuetext", `${Math.round(100 * share)} %`);
        if (potentiometer !== undefined)
            does(potentiometer, "turn", valueAt("turn", share));
    }
    function held(element, { down, move, up }) {
        let pointer;
        element.addEventListener("pointerdown", (event) => {
            const { pointerId, button: which } = event;
            if (which !== 0 || (pointer !== undefined && pointer !== pointerId))
                return;
            pointer = pointerId;
            element.setPointerCapture(pointerId);
            down(event);
        });
        element.addEventListener("pointermove", (event) => {
            if (event.pointerId === pointer)
                move?.(event);
        });
        element.addEventListener("lostpointercapture", (event) => {
            if (event.pointerId !== pointer)
                return;
            pointer = undefined;
            up?.();
        });
        // A finger that rests asks for no menu here.
        element.addEventListener("contextmenu", (event) => event.preventDefault());
    }
    // The angle at which the pointer is from the knob's middle, or none.
    function angleOf({ clientX, clientY }) {
        const { left, top, width, height } = knob.getBoundingClientRect();
        const [across, up] = [clientX - left - width / 2, top + height / 2 - clientY];
        return Math.hypot(across, up) < NEAREST ? undefined : (Math.atan2(across, up) * 180) / Math.PI;
    }
    function madeButton(number) {
        let button;
        let holder;
        let pressedAt = 0;
        let release;
        function press(down) {
            picture.press(number, down);
            if (button !== undefined)
                does(button, "pressed", valueAt("pressed", down ? 1 : 0));
        }
        function letGo(by) {
            if (holder !== by)
                return;
            holder = undefined;
            release = setTimeout(() => press(false), pressedAt + SHORTEST_PRESS_MS - performance.now());
        }
        return {
            place(device) {
                // A key that goes up when the button is not there is not heard.
                holder = undefined;
                clearTimeout(release);
                picture.press(number, false);
                button = device;
            },
            take(by) {
                if (holder !== undefined)
                    return;
                holder = by;
                clearTimeout(release);
                pressedAt = performance.now();
                press(true);
            },
            letGo,
            letKeysGo(lettersStay) {
                if (holder === undefined || holder === "pointer")
                    return;
                if (!(lettersStay && letters.includes(holder)))
                    letGo(holder);
            },
        };
    }
    const buttons = keys.map((_, number) => madeButton(number));
    // The key with the letter that the board prints beside each button, if it prints one.
    let letters = [];
    // What the key presses while the focus is on this button: this one, or the one with its
    // letter.
    function pressedBy(key, own) {
        return key === " " || key === "enter" ? own : buttons[letters.indexOf(key)];
    }
    keys.forEach((key, number) => {
        const own = buttons[number];
        held(key, {
            down() {
                // The keys need the focus, which not every browser gives to a button that is clicked:
                // one of them takes it away again, as what it does by itself at mousedown.
                key.focus({ preventScroll: true });
                own.take("pointer");
            },
            up: () => own.letGo("pointer"),
        });
        key.addEventListener("mousedown", (event) => event.preventDefault());
        key.addEventListener("keydown", (event) => {
            const name = event.key.toLowerCase();
            const button = pressedBy(name, own);
            if (button === undefined || event.ctrlKey || event.metaKey || event.altKey)
                return;
            // The page does not scroll by it.
            event.preventDefault();
            if (!event.repeat)
                button.take(name);
        });
        key.addEventListener("keyup", (event) => {
            const name = event.key.toLowerCase();
            const button = pressedBy(name, own);
            if (button === undefined)
                return;
            event.preventDefault();
            button.letGo(name);
        });
        key.addEventListener("blur", ({ relatedTarget }) => {
            const lettersStay = keys.some((other) => other === relatedTarget);
            for (const button of buttons)
                button.letKeysGo(lettersStay);
        });
        // A click with no pointer behind it is a screen reader's.
        key.addEventListener("click", ({ detail }) => {
            if (detail !== 0)
                return;
            own.take("click");
            own.letGo("click");
        });
    });
    // Lays the buttons that the picture has, in the order of the bench.
    function placeButtons(bench, stands) {
        const devices = bench.flatMap(({ part }, device) => (part === "button" && stands[device] ? [device] : []));
        const names = devices.map((device) => bench[device].contacts[0] ?? "");
        letters = names.map((name) => (/^[A-Z]$/.test(name) ? name.toLowerCase() : undefined));
        buttons.forEach((button, number) => button.place(devices[number]));
        names.slice(0, keys.length).forEach((name, number) => {
            const letter = letters[number];
            keys[number].setAttribute("aria-label", letter !== undefined ? `Button ${name} on the board`
                : devices.length > 1 ? `The button on ${name}` : "The button on the board");
            keys[number].setAttribute("aria-keyshortcuts", `${letter === undefined ? "" : `${name} `}Space`);
        });
    }
    let angle;
    held(knob, {
        down(event) {
            angle = angleOf(event);
        },
        move(event) {
            const now = angleOf(event);
            if (now !== undefined && angle !== undefined)
                turnTo(turned(share, angle, now));
            angle = now ?? angle;
        },
    });
    slider.addEventListener("input", () => turnTo(slider.valueAsNumber / Number(slider.max)));
    // The slider's own number is in tenths, which nobody reads.
    function sayValue({ slider, told }, what) {
        const value = valueSaid(what, slider.valueAsNumber);
        show(told, value);
        slider.setAttribute("aria-valuetext", value);
    }
    const sets = new Map();
    for (const dial of dials) {
        dial.slider.addEventListener("input", () => {
            const set = sets.get(dial);
            if (set === undefined)
                return;
            sayValue(dial, set.what);
            does(set.device, set.what, dial.slider.valueAsNumber);
        });
    }
    // Puts the dial at the first device that takes what it sets, or away.
    function placeDial(dial, deviceOf) {
        const [found] = Object.keys(takes).flatMap((what) => {
            const device = takes[what].name === dial.of ? deviceOf(takes[what].part) : undefined;
            return device === undefined ? [] : [{ device, what }];
        });
        dial.label.hidden = found === undefined;
        sets.delete(dial);
        if (found === undefined)
            return;
        sets.set(dial, found);
        const { low, high, step, start } = takes[found.what];
        dial.slider.min = String(low);
        dial.slider.max = String(high);
        dial.slider.step = String(step);
        dial.slider.valueAsNumber = start;
        sayValue(dial, found.what);
    }
    return {
        place(bench, stands) {
            const deviceOf = (part) => {
                const device = bench.findIndex((placed, i) => placed.part === part && stands[i]);
                return device < 0 ? undefined : device;
            };
            // Each part is as the board has it before a hand.
            potentiometer = undefined;
            const { low, high, start } = takes.turn;
            turnTo((start - low) / (high - low));
            placeButtons(bench, stands);
            potentiometer = deviceOf("potentiometer");
            label.hidden = potentiometer === undefined;
            for (const dial of dials)
                placeDial(dial, deviceOf);
        },
    };
}
