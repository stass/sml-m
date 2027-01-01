// board: the board that a page draws, as its worker has it: the WebAssembly module,
// the loop that runs a program in it, and the answers to the page's messages.
//
// It speaks only to answer: once for each run and each question, in their order.
// What changes between two questions waits in the module for the next.
import { constants, library, partByCode, showing, showingByCode, startByCode, takes, } from "./page_tables.js";
// The fuel of one run: from one to three milliseconds of work on a desk computer.
const GRANT = 500_000;
// The longest that a browser's timer waits.  A longer wait goes on behind it.
const LONGEST_WAIT_MS = 2 ** 31 - 1;
const isSame = (one, other) => typeof one === "number" || typeof other === "number" ? one === other
    : one.length === other.length && one.every((byte, i) => byte === other[i]);
const NEWLINE = 0x0a;
const utf8 = new TextDecoder("utf-8", { ignoreBOM: true });
// A number that a parameter of the module holds as it is.  Of any other, WebAssembly
// takes the low 32 bits.
const fitsSigned = (value) => value === (value | 0);
const fitsUnsigned = (value) => value === value >>> 0;
// Words of smlm as a line of a message, which has room for so many bytes, and what they
// are about, as the module tells it.
export function ofBoard(words, about = 0) {
    const text = words.slice(0, constants.wordsBytes);
    const marks = about === 0 ? [] : [{ source: about > 0 ? "program" : "project", line: Math.abs(about), from: 0, to: 0 }];
    return { by: "board", text, cut: text.length < words.length, lost: 0, marks };
}
// A board of the module's bytes, which takes the page's messages.
export async function madeBoard(bytes, around) {
    // When the board was paused, if it is, and for how long in all before that.
    let pausedAt;
    let pausedFor = 0;
    const clock = () => (pausedAt ?? around.now()) - pausedFor;
    const { instance } = await WebAssembly.instantiate(bytes, { page: { clock } });
    const module = instance.exports;
    let activity = "quiet";
    let readings = [];
    // The words that a frame had no room for.
    let unsaid = [];
    // The number of the loop's next turn.  A turn that is due under another is called off.
    let turn = 0;
    const bytesAt = (address, count) => new Uint8Array(module.memory.buffer, address >>> 0, count);
    // Takes a turn when the program has something to do next.
    function awaitTurn() {
        const mine = ++turn;
        const wake = module.wake_time();
        if (wake === Infinity)
            return;
        const milliseconds = Math.ceil(Math.max(0, wake - clock()) / 1000);
        around.after(Math.min(milliseconds, LONGEST_WAIT_MS), () => {
            if (mine === turn)
                takeTurn();
        });
    }
    function takeTurn() {
        module.run(GRANT);
        const wake = module.wake_time();
        activity = wake === 0 ? "busy" : wake === Infinity ? "quiet" : "waits";
        awaitTurn();
    }
    function pause() {
        pausedAt ??= around.now();
        turn++;
    }
    function resume() {
        if (pausedAt === undefined)
            return;
        pausedFor += around.now() - pausedAt;
        pausedAt = undefined;
        awaitTurn();
    }
    function stop() {
        module.stop();
        activity = "quiet";
        readings = [];
        unsaid = [];
        turn++;
    }
    function handOver(bytes, room) {
        if (room !== 0)
            bytesAt(room, bytes.length).set(bytes);
        return room !== 0;
    }
    function start({ image, places, libraries, chance }) {
        stop();
        resume();
        if (!handOver(image, module.room_for(image.length)))
            return "no_memory";
        // Without the places the words are those for an image alone.
        handOver(places, module.project_room_for(places.length));
        const bits = libraries.reduce((sum, name) => sum | (1 << library[name].code), 0);
        return startByCode[module.start(chance, bits)] ?? "not_loaded";
    }
    // What smlm says of the program since the last time.
    function words() {
        const count = module.words();
        return bytesAt(module.words_address(), count).slice();
    }
    // The same, a line at a time.
    function wordLines() {
        const all = words();
        const lines = [];
        for (let from = 0, end; (end = all.indexOf(NEWLINE, from)) >= 0; from = end + 1) {
            lines.push(ofBoard(all.subarray(from, end), module.words_about(from)));
        }
        return lines;
    }
    function contactOf(device) {
        const rest = new Uint8Array(module.memory.buffer, module.device_contact(device) >>> 0);
        return utf8.decode(rest.subarray(0, rest.indexOf(0)));
    }
    function placed(device) {
        const code = module.device_part(device);
        const shows = showingByCode[code];
        const { width, height } = shows === undefined ? { width: 0, height: 0 } : showing[shows];
        const part = partByCode[code] ?? "none";
        const leds = module.device_leds(device);
        // Of the rows and columns of LEDs the first shows them all, and each other one nothing.
        const isShown = part !== "matrix" || leds > 0;
        return {
            field: utf8.decode(bytesAt(module.device_field(device), module.device_field_bytes(device))),
            part, contacts: [contactOf(device)], width: part === "strip" ? leds : isShown ? width : 0, height: isShown ? height : 0,
        };
    }
    // What a part shows, and what it shows before a program acts.
    const colors = (device) => bytesAt(module.device_colors(device), 3 * module.device_leds(device));
    const reads = {
        light: { now: (device) => module.brightness(module.device_pin(device)), first: () => 0 },
        buzzer: { now: (device) => module.pitch(module.device_pin(device)), first: () => 0 },
        strip: { now: colors, first: ({ width }) => new Uint8Array(3 * width) },
        panel: { now: colors, first: ({ width, height }) => new Uint8Array(3 * width * height) },
        matrix: { now: colors, first: ({ width, height }) => new Uint8Array(3 * width * height) },
        screen: {
            now: (device) => bytesAt(module.device_dots(device), showing.screen.width * showing.screen.height),
            first: ({ width, height }) => new Uint8Array(width * height),
        },
    };
    function run(message) {
        const why = start(message);
        if (why !== "started") {
            // The first line of the words says where, if any does.
            const { text, marks } = ofBoard(words(), module.words_about(0));
            return { message: "refused", run: message.run, why, words: text, marks };
        }
        const bench = Array.from({ length: module.devices() }, (_, device) => placed(device));
        readings = bench.flatMap((placed, device) => {
            const read = reads[placed.part];
            return read === undefined || placed.width === 0 ? [] : [{ device, now: () => read.now(device), last: read.first(placed) }];
        });
        takeTurn();
        // The module's bench has a place for each device that the board can give.
        return { message: "started", run: message.run, bench, leftOut: 0 };
    }
    // A hand's value for a part.  A program that waits for it goes on at once.
    function set({ device, what, value }) {
        if (!fitsUnsigned(device) || !fitsSigned(value))
            return;
        const taken = module.set(device, takes[what].code, value) !== 0;
        if (taken && pausedAt === undefined && module.wake_time() === 0)
            awaitTurn();
    }
    function changes() {
        const changed = [];
        for (const reading of readings) {
            const now = reading.now();
            if (isSame(now, reading.last))
                continue;
            reading.last = typeof now === "number" ? now : now.slice();
            changed.push({ device: reading.device, reading: reading.last, lost: 0 });
        }
        return changed;
    }
    // What was said, as many lines as a frame holds: the program's, and once those are
    // taken the board's words.  Where the board had no room for a line, the next says so,
    // or the frame.
    function said() {
        const room = constants.frameLines;
        const lines = unsaid.splice(0, room);
        while (lines.length < room) {
            const count = module.next_line();
            const lost = module.lines_lost() >>> 0;
            if (count >= 0) {
                const text = bytesAt(module.line_address(), count).slice();
                lines.push({ by: "program", text, cut: module.line_cut() !== 0, lost, marks: [] });
                continue;
            }
            const [first, ...more] = wordLines();
            if (first === undefined)
                return { lines, lost };
            unsaid = [{ ...first, lost }, ...more];
            lines.push(...unsaid.splice(0, room - lines.length));
            break;
        }
        return { lines, lost: 0 };
    }
    return (message) => {
        switch (message.message) {
            case "run":
                return around.answer(run(message));
            case "ask":
                return around.answer({ message: "shown", run: message.run, activity, changes: changes(), ...said() });
            case "pause":
                return pause();
            case "resume":
                return resume();
            case "stop":
                return stop();
            case "set":
                return set(message);
        }
    };
}
