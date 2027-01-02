// player: what runs programs in a page: the editors, Run, the drawn board and what is
// said below it.  A page holds one, and one program runs at a time.  The programs, each in a
// sheet of its own, and the boards are in the page's text, where the site's build has put them
// with every element that is looked for here (build/player.ts).
import { benchSaid, nameOf } from "./bench_words.js";
import { madeBuilder } from "./builder.js";
import { madeConsole, saidIn, textOf } from "./console.js";
import { madeDesk } from "./desk.js";
import { madeHands } from "./hands.js";
import { madeInterstate75w } from "./interstate75w.js";
import { madeWall } from "./led_wall.js";
import { madeMicrobit } from "./microbit.js";
import { constants, library } from "./page_tables.js";
import { madePico } from "./pico.js";
import { madePointer } from "./pointer.js";
import { madePrograms } from "./programs.js";
import { madeRuns } from "./runs.js";
import { madeSeat } from "./seat.js";
import { madeTeller } from "./teller.js";
import { isTurn, named, show, unseenIn } from "./text.js";
import { fileOf, SHARED } from "./texts.js";
import { end, madeWorker } from "./workers.js";
// The versions are the first that wasm_of_ocaml's manual names for its modules.
const WITHOUT_COMPILER = "This browser cannot run the compiler, so here the programs run as they are. A changed program needs Chrome 119, Firefox 122 or Safari 18.2, on an iPhone iOS 18.2, or a later one; or smlmc on a computer.";
const GAVE_UP = {
    deep: "The program is nested too deep for this page, or is too long a chain. smlmc on a computer goes further.",
    long: "The program takes too long to build in this page. smlmc on a computer takes the time that it needs.",
    defect: "The compiler failed at this program, which is a defect of the compiler. It is ready for another.",
    lost: "The compiler did not come. Press Run to ask for it again.",
};
const PICTURES = {
    pico: madePico,
    interstate75w: (drawn, over) => madeInterstate75w(drawn, madeWall, over),
    microbit: madeMicrobit,
};
const byId = (id) => document.getElementById(id);
// A program's own one of the things that a program has, or the one that the page has for all.
const ofProgram = (name, what) => document.querySelector(`[data-of="${name}"] .${what}`) ?? byId(what);
const goOf = (name) => ofProgram(name, "go");
const said = (text) => ({ text, isOfBoard: false });
const linesIn = (text) => text.split("\n").filter((line) => line !== "");
// A text as its file has it.
const whole = (text) => (text.endsWith("\n") ? text : `${text}\n`);
const bytesIn = (text) => new TextEncoder().encode(text).length;
// The time for which the page has been seen.  The board's stands still with it.
function madeSeenTime() {
    let before = 0;
    let since = document.hidden ? undefined : performance.now();
    const now = () => before + (since === undefined ? 0 : performance.now() - since);
    return {
        now,
        hide(hidden) {
            before = now();
            since = hidden ? undefined : performance.now();
        },
    };
}
// A screen reader says each element that is put here, the same words again too.
function speak(text) {
    const line = document.createElement("p");
    show(line, text);
    byId("voice").replaceChildren(line);
}
function ownStorage() {
    try {
        return localStorage;
    }
    catch {
        return undefined;
    }
}
// What there is to say of the signs in the texts that do not show.
function unseenSaid({ program, project }) {
    const unseen = [...new Set(unseenIn(`${program}\n${project}`).map(({ sign }) => sign))];
    return [
        ...(unseen.length === 0 ? [] : [said(`A red bar stands for a sign that does not show: ${unseen.slice(0, 8).map(named).join(", ")}${unseen.length > 8 ? ` and ${unseen.length - 8} more` : ""}.`)]),
        ...(unseen.some(isTurn) ? [said("One of them turns the text around: from there on in its line, the caret may stand at another letter than it seems.")] : []),
    ];
}
// A file of the site, whose addresses are told from where the page's code lies, and not from
// where a page does.
async function fetched(name) {
    const answer = await fetch(new URL(name, import.meta.url));
    if (!answer.ok)
        throw new Error(`${name}: ${answer.status}`);
    return new Uint8Array(await answer.arrayBuffer());
}
export function madePlayer(page) {
    const board = byId("board");
    const over = { buttons: [byId("key"), byId("other-key")], potentiometer: byId("grip") };
    // Each board that the page draws, and each program that it has.
    const drawings = new Map([...board.querySelectorAll(".drawn")].map((drawn) => {
        const name = drawn.dataset["board"];
        return [name, { drawn, picture: PICTURES[name](drawn, over) }];
    }));
    const sections = new Map([...document.querySelectorAll(".program")].map((program) => {
        const section = program.closest("[data-of]");
        return [section.dataset["of"], section];
    }));
    const names = [...sections.keys()];
    const gos = new Set(names.map(goOf));
    const seen = madeSeenTime();
    const teller = madeTeller({ now: seen.now, speak, list: (text) => show(byId("shows"), text) });
    // Where there are many, what is said aloud of a program begins with its heading.
    const consoles = new Map();
    for (const [name, section] of sections) {
        const heading = section.getAttribute("aria-labelledby");
        const named = heading === null ? [] : [byId(heading).textContent];
        consoles.set(ofProgram(name, "out"), madeConsole(ofProgram(name, "out"), { ...teller, say: (lines) => teller.say([...named, ...lines]) }));
    }
    const consoleOf = (name) => consoles.get(ofProgram(name, "out"));
    // That of the program shown.
    const console = {
        print: (lines) => consoleOf(desk.name()).print(lines),
        printAfresh: (lines) => consoleOf(desk.name()).printAfresh(lines),
    };
    const runs = madeRuns({
        send: (message) => seat.worker().postMessage(message),
        atFrame: (work) => void requestAnimationFrame(work),
        started(message) {
            lay(message.bench);
            page.started?.(desk.name());
            teller.place(bench.map((placed, device) => ({ part: stands[device] && placed.width > 0 ? placed.part : "none", name: nameOf(placed) })));
            console.printAfresh([...ofBuild, ...benchSaid(bench, stands, message.leftOut).map(said)]);
            loadCompiler("when_chosen");
        },
        refused({ why, words, marks }) {
            const lines = linesIn(textOf(words)).map((text) => ({ text, isOfBoard: true }));
            refuses(marks, ...(lines.length === 0 ? [said(`The board does not start this program (${why}).`)] : lines));
            loadCompiler("when_chosen");
        },
        shown(message) {
            for (const { device, reading } of message.changes) {
                picture().show(device, reading);
                teller.show(device, reading);
            }
            console.print(saidIn(message));
            const faults = message.lines.flatMap(({ marks }) => marks);
            if (faults.length > 0)
                desk.mark(faults.slice(-1));
            noteBusy(message.activity === "busy");
        },
        silent: () => renewBoard("The board did not answer for a while and was reset. Press Run to start the program again."),
    });
    // The board that is drawn, on which the program shown runs: at first the one that the site
    // shows.
    const first = [...drawings].find(([, { drawn }]) => !drawn.hidden)[0];
    const seat = madeSeat(first, {
        made: (name) => madeWorker("board_worker.js", runs.take, boardFell, name), ended: end, runs: () => runs,
    });
    const picture = () => drawings.get(seat.board()).picture;
    // Ends the board, and the next program makes another.
    function renewBoard(why) {
        seat.clear();
        if (state === "runs")
            cannotRun(why);
    }
    // Where no board ever answered, none has come, or none can run here.
    function boardFell() {
        const how = seat.fell();
        if (how === "none_runs")
            return fail();
        renewBoard(how === "not_come" ? "The board did not come. Press Run to ask for it again."
            : "The board failed at this program, which is a defect of this page, and was reset.");
    }
    // Draws the board of the program shown.  Another one's worker is of no use to it.
    function draw(name) {
        if (name === seat.board())
            return;
        lay([]);
        drawings.get(seat.board()).drawn.hidden = true;
        seat.change(name);
        drawings.get(name).drawn.hidden = false;
        if (state !== "broken")
            console.printAfresh([said("The board is coming.")]);
    }
    let bench = [];
    let stands = [];
    function lay(placed) {
        bench = placed;
        stands = picture().place(bench);
        hands.place(bench, stands);
    }
    const dial = (of) => ({ of, slider: byId(of), label: byId(`${of}-dial`), told: byId(`${of}-told`) });
    const hands = madeHands({
        keys: over.buttons, knob: over.potentiometer, slider: byId("turn"), label: byId("turning"),
        dials: [dial("temperature"), dial("humidity")],
        does(...what) {
            teller.hand();
            runs.set(...what);
        },
        picture: { press: (button, down) => picture().press(button, down), turn: (share) => picture().turn(share) },
    });
    // What Run says and does follows from this and the program shown alone.  A board that is
    // broken stays so until the page is loaded again.
    let state = page.begins === "at_run" ? "stopped" : "coming";
    const isAtWork = () => state === "runs" || state === "builds";
    function become(next) {
        if (state === "broken")
            return;
        state = next;
        document.querySelector(".refused")?.classList.remove("refused");
        for (const go of gos) {
            const isShown = go === goOf(desk.name());
            // A button that is disabled in earnest loses the focus.
            go.setAttribute("aria-disabled", String((isShown && state === "coming") || state === "broken"));
            go.textContent = isShown && isAtWork() ? "Stop" : "Run";
            go.classList.toggle("on", isShown && isAtWork());
        }
        picture().darken();
        teller.place([]);
    }
    // The program is not running, and why.
    function rests(...lines) {
        become("stopped");
        console.printAfresh(lines);
    }
    const desk = madeDesk(names, {
        place: (name, kind) => document.querySelector(`[data-of="${name}"] .${kind} .pair`),
        back: (name) => ofProgram(name, "back"),
        storage: ownStorage(),
        changed,
        replaced: page.begins === "at_run" ? changed : choose,
        run: begin,
    });
    // The texts are what runs, so a change of those shown ends the program.  Another program
    // than the one that is changed goes on.
    function changed(name, isKept) {
        page.changed?.();
        const isShown = name === desk.name();
        if (isShown ? !callOff() : state === "broken")
            return;
        const where = !isKept ? " This browser keeps no text for the page, so a reload loses it."
            : desk.link() !== undefined ? " This browser keeps your text with the link that you opened." : "";
        if (isShown)
            become("stopped");
        consoleOf(name).printAfresh([said(`Changed. Press Run.${where}`), ...unseenSaid(desk.texts(name))]);
        loadCompiler("at_run");
    }
    // Run ran nothing, for what is wrong at the marks or for a reason of the page's own.
    function refuses(places, ...lines) {
        rests(...lines);
        desk.mark(places);
        showRefusal();
    }
    function cannotRun(why) {
        rests(said(why));
        if (page.begins === "at_run")
            showRefusal();
    }
    // Brings into view why Run ran nothing.  In a step the words stay on Run, so there it is the
    // marked line.
    function showRefusal() {
        const out = ofProgram(desk.name(), "out");
        const step = out.closest(".try");
        step?.classList.add("refused");
        (step?.querySelector(".bad") ?? out).scrollIntoView({ block: "nearest" });
    }
    // The board that each program is for, that of a link's program too once one is held.
    const boardOf = new Map([...sections].map(([name, { dataset }]) => [name, (dataset["board"] ?? first)]));
    const programs = madePrograms(async (name) => {
        const [image, places] = await Promise.all(["img", "places"].map((kind) => fetched(`${name}.${kind}`)));
        const named = sections.get(name).dataset["libraries"].split(" ");
        return { image: image, places: places, libraries: Object.keys(library).filter((name) => named.includes(name)) };
    });
    // What smlmc said of the program that runs.
    let ofBuild = [];
    let compilerWorker;
    const builder = madeBuilder({
        renew() {
            end(compilerWorker);
            compilerWorker = madeWorker("compiler_worker.js", builder.take, builder.fell);
        },
        send: (message) => compilerWorker.postMessage(message),
        built({ said: words, ...program }) {
            ofBuild = linesIn(words).map(said);
            run(program);
        },
        failed({ said: words, marks }) {
            refuses(marks, ...linesIn(words).map((text, i) => ({ text, isOfBoard: i === 0 })));
        },
        gaveUp: (why) => cannotRun(GAVE_UP[why]),
        unable() {
            desk.readOnly();
            page.changed?.();
            if (page.honest !== undefined)
                show(page.honest, WITHOUT_COMPILER);
            const isWaited = state === "builds";
            if (isWaited)
                become("stopped");
            // A text that was changed would wait for a Run that builds nothing, and one that is still the
            // shipped one cannot be changed any more.  A voice says the last of them.
            const isTold = (name) => (name !== desk.name() ? page.honest === undefined
                : state === "stopped" && (page.honest === undefined || !desk.isShipped(name)));
            const changedLast = [true, false].flatMap((isShipped) => names.filter((name) => desk.isShipped(name) === isShipped));
            for (const name of changedLast)
                if (isTold(name))
                    consoleOf(name).printAfresh([said(WITHOUT_COMPILER)]);
            if (isWaited && page.begins === "at_run")
                showRefusal();
        },
    });
    function loadCompiler(when) {
        if (when === page.begins)
            builder.load();
    }
    // Since when the program has waited for nothing; undefined once that is said of it.
    let busySince;
    let isBusySaid = false;
    // Says once of a program that it has waited for nothing for a second.
    function noteBusy(isBusy) {
        const now = performance.now();
        busySince = isBusy ? busySince ?? now : undefined;
        if (isBusySaid || busySince === undefined || now - busySince < 1000)
            return;
        isBusySaid = true;
        console.print([said("Busy: the program has waited for nothing for a second.")]);
    }
    // Ends what runs or is to run.  A broken board stays as it is, and false is given.
    function callOff() {
        runs.stop();
        builder.callOff();
        programs.callOff();
        desk.mark([]);
        ofBuild = [];
        return state !== "broken";
    }
    function run(program) {
        busySince = undefined;
        isBusySaid = false;
        become("runs");
        runs.run(program, crypto.getRandomValues(new Uint32Array(1))[0]);
    }
    // The two texts of what is shown, or that they are too long.
    function wholeTexts() {
        const { program, project } = desk.texts(desk.name());
        const texts = { program: whole(program), project: whole(project) };
        return bytesIn(texts.program) <= constants.programBytes && bytesIn(texts.project) <= constants.projectBytes ? texts
            : `This page takes a program of ${constants.programBytes} bytes and a project file of ${constants.projectBytes}, and here is more.`;
    }
    // Builds what the visitor wrote, and runs it.
    function build() {
        const texts = wholeTexts();
        if (typeof texts === "string")
            return cannotRun(texts);
        become("builds");
        console.printAfresh([said(builder.isReady() ? "Building." : "The compiler is loading, and then it builds this.")]);
        builder.build({ name: fileOf(desk.name()), ...texts });
    }
    function start() {
        if (!callOff())
            return;
        if (!desk.isShipped(desk.name()))
            return build();
        become("coming");
        if (page.begins === "at_run" && !runs.hasAnswered())
            console.printAfresh([said("The board is coming.")]);
        programs.ask(desk.name(), run, () => cannotRun("The program did not come. Press Run to ask for it again."));
    }
    function stop() {
        callOff();
        rests(said("Stopped."));
    }
    function fail() {
        callOff();
        become("broken");
        for (const name of [...names, desk.name()])
            consoleOf(name).printAfresh([said(DOES_NOT_RUN)]);
    }
    // Runs the program by its Run, from its beginning.  Another one ends, and says so.  Gives
    // whether there is a board to run it.
    function begin(name) {
        if (state === "broken")
            return false;
        if (name !== desk.name()) {
            if (state !== "stopped")
                stop();
            desk.choose(name);
        }
        else if (state === "coming")
            return false;
        start();
        return true;
    }
    const ownSaid = (name) => [said("This is your own text. Press Run."), ...unseenSaid(desk.texts(name))];
    function choose(name) {
        desk.choose(name);
        page.changed?.();
        draw(boardOf.get(name));
        lay([]);
        pointAtNothing();
        if (desk.isShipped(name))
            return start();
        // A text of the visitor's own waits for Run, and so does one that came in a link.
        if (!callOff())
            return;
        rests(...desk.isOfLink() ? [said("This program came in a link. Read it, then press Run."), ...unseenSaid(desk.texts(name))] : ownSaid(name));
        builder.load();
    }
    const pointAtNothing = page.info === undefined ? () => { }
        : madePointer({ board, tools: byId("tools"), info: page.info, desk, bench: () => bench, picture });
    if (page.begins === "at_run") {
        for (const name of names)
            if (!desk.isShipped(name))
                consoleOf(name).printAfresh(ownSaid(name));
    }
    function hide() {
        seen.hide(document.hidden);
        runs.hide(document.hidden);
    }
    hide();
    document.addEventListener("visibilitychange", hide);
    setInterval(() => {
        runs.second();
        if (!document.hidden)
            teller.second();
        builder.second();
    }, 1000);
    for (const go of gos)
        go.addEventListener("click", () => {
            const name = go.closest("[data-of]")?.dataset["of"] ?? desk.name();
            if (isAtWork() && name === desk.name())
                return stop();
            if (!begin(name))
                return;
            // Where the button stays in sight it is pressed far below the board too.
            if (getComputedStyle(go).position === "sticky")
                board.scrollIntoView({ block: "nearest" });
        });
    return {
        name: desk.name,
        choose,
        texts() {
            const texts = wholeTexts();
            return typeof texts === "string" ? texts : { board: seat.board(), ...desk.texts(desk.name()) };
        },
        hold(link, { board: name, ...texts }) {
            boardOf.set(SHARED, name);
            desk.hold(link, texts);
        },
        link: desk.link,
        lastLink: desk.lastLink,
        fail,
    };
}
