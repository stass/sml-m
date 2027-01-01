// compiler: smlmc as a page has it, a WebAssembly module that the build makes of the
// compiler's OCaml (compiler/page).
// What an engine throws where its stack ends: V8 and JavaScriptCore name the call
// stack, SpiderMonkey the recursion.
const STACK_ENDED = ["call stack", "too much recursion"];
const isOverflow = (thrown) => thrown instanceof Error && STACK_ENDED.some((words) => thrown.message.includes(words));
// The module whose script this imports, ready to answer a command of smlmc.  It puts its
// two names among the globals, so a worker loads it once.  Why it does not start is said
// elsewhere, as a rejection that nobody handles, so whoever hears none gives the most
// milliseconds to wait.  A call that ended the stack, or threw, was cut off at any point
// and the module may hold anything after it: whoever called ends the worker, on over as
// on an error, and starts another.
export async function loaded(script, mostToStart = Infinity) {
    await script();
    const module = globalThis;
    const started = performance.now();
    while (module.smlmc === undefined || module.smlmcTooDeep === undefined) {
        if (performance.now() - started > mostToStart)
            throw new Error("the compiler does not start here");
        await new Promise((done) => setTimeout(done, 1));
    }
    const { smlmc, smlmcTooDeep } = module;
    let over = false;
    return (words, read) => {
        if (over)
            throw new Error("the compiler is used after a call was cut off");
        try {
            return { answer: smlmc(words, read), over };
        }
        catch (thrown) {
            over = true;
            if (!isOverflow(thrown))
                throw thrown;
            return { answer: smlmcTooDeep, over };
        }
    };
}
// The words of a build of a program and its project file: the image with the places of
// its instructions, so that a fault says its line, and those of the project file.
export const wordsFor = (project, program) => ["build", "--debug", "--places", "places", project, program, "image"];
export const imageIn = ({ files }) => files.find(({ role }) => role === "IMAGE").contents;
// What the board is to know of the project file called name, from such a build.
export function placesIn({ files }, name) {
    const first = new TextEncoder().encode(`${name}\n`);
    const places = files.find(({ role }) => role === "PLACES").contents;
    const both = new Uint8Array(first.length + places.length);
    both.set(first);
    both.set(places, first.length);
    return both;
}
