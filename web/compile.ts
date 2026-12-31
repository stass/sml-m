// compile: one build as the compiler's worker answers it: the two texts in, an image or
// a diagnostic out.

import { imageIn, placesIn, wordsFor, type Build, type Read } from "./compiler.ts";
import { library, type BuildMessage, type FromCompiler, type Library, type Mark } from "./page_tables.ts";

const utf8 = new TextEncoder();
const isLibrary = (name: string): name is Library => Object.hasOwn(library, name);

export function answered(compile: (words: string[], read: Read) => Build, { build, name, ...texts }: BuildMessage): FromCompiler {
  const project = `${name}.toml`;
  const program = `${name}.sml`;
  const read: Read = (path) =>
    path === project ? utf8.encode(texts.project) : path === program ? utf8.encode(texts.program) : null;
  const { answer, over } = compile(wordsFor(project, program), read);
  if (over) return { message: "too_deep", build };
  const said = answer.stdout + answer.stderr;
  if (answer.status === 0) {
    return {
      message: "built", build, said, image: imageIn(answer), places: placesIn(answer, project),
      libraries: answer.libraries.filter(isLibrary),
    };
  }
  // A library has a source too, which the visitor does not see.
  const marks = answer.places.flatMap(({ path, ...place }): Mark[] =>
    path === project ? [{ source: "project", ...place }] : path === program ? [{ source: "program", ...place }] : []);
  return { message: "failed", build, said, marks };
}
