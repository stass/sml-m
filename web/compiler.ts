// compiler: smlmc as a page has it, a WebAssembly module that the build makes of the
// compiler's OCaml (compiler/page).

// A file that smlmc would write, by its role in the command.
export type Written = { role: string; path: string; contents: Uint8Array };
// The place of a diagnostic in the file at path: a line, and there the bytes of the
// first column and the last, from 1.  Where to is 0 it goes to the end of the line.
export type Place = { path: string; line: number; from: number; to: number };
// libraries are those that the project file itself names.
export type Answer = {
  status: number; stdout: string; stderr: string; places: Place[]; libraries: string[]; files: Written[];
};
// The bytes of a file, or null where there is none.  It does not throw.
export type Read = (path: string) => Uint8Array | null;

type Module = {
  smlmc?: (words: string[], read: Read) => Answer;
  smlmcTooDeep?: Answer;
};

// What an engine throws where its stack ends: V8 and JavaScriptCore name the call
// stack, SpiderMonkey the recursion.
const STACK_ENDED = ["call stack", "too much recursion"];
const isOverflow = (thrown: unknown): boolean =>
  thrown instanceof Error && STACK_ENDED.some((words) => thrown.message.includes(words));

export type Build = { answer: Answer; over: boolean };

// The module whose script this imports, ready to answer a command of smlmc.  It puts its
// two names among the globals, so a worker loads it once.  Why it does not start is said
// elsewhere, as a rejection that nobody handles, so whoever hears none gives the most
// milliseconds to wait.  A call that ended the stack, or threw, was cut off at any point
// and the module may hold anything after it: whoever called ends the worker, on over as
// on an error, and starts another.
export async function loaded(script: () => Promise<unknown>, mostToStart = Infinity): Promise<(words: string[], read: Read) => Build> {
  await script();
  const module = globalThis as unknown as Module;
  const started = performance.now();
  while (module.smlmc === undefined || module.smlmcTooDeep === undefined) {
    if (performance.now() - started > mostToStart) throw new Error("the compiler does not start here");
    await new Promise((done) => setTimeout(done, 1));
  }
  const { smlmc, smlmcTooDeep } = module;
  let over = false;
  return (words, read) => {
    if (over) throw new Error("the compiler is used after a call was cut off");
    try {
      return { answer: smlmc(words, read), over };
    } catch (thrown) {
      over = true;
      if (!isOverflow(thrown)) throw thrown;
      return { answer: smlmcTooDeep, over };
    }
  };
}

// The words of a build of a program and its project file: the image with the places of
// its instructions, so that a fault says its line, and those of the project file.
export const wordsFor = (project: string, program: string): string[] =>
  ["build", "--debug", "--places", "places", project, program, "image"];

export const imageIn = ({ files }: Answer): Uint8Array => files.find(({ role }) => role === "IMAGE")!.contents;

// What the board is to know of the project file called name, from such a build.
export function placesIn({ files }: Answer, name: string): Uint8Array {
  const first = new TextEncoder().encode(`${name}\n`);
  const places = files.find(({ role }) => role === "PLACES")!.contents;
  const both = new Uint8Array(first.length + places.length);
  both.set(first);
  both.set(places, first.length);
  return both;
}
