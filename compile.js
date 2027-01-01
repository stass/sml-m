// compile: one build as the compiler's worker answers it: the two texts in, an image or
// a diagnostic out.
import { imageIn, placesIn, wordsFor } from "./compiler.js";
import { library } from "./page_tables.js";
const utf8 = new TextEncoder();
const isLibrary = (name) => Object.hasOwn(library, name);
export function answered(compile, { build, name, ...texts }) {
    const project = `${name}.toml`;
    const program = `${name}.sml`;
    const read = (path) => path === project ? utf8.encode(texts.project) : path === program ? utf8.encode(texts.program) : null;
    const { answer, over } = compile(wordsFor(project, program), read);
    if (over)
        return { message: "too_deep", build };
    const said = answer.stdout + answer.stderr;
    if (answer.status === 0) {
        return {
            message: "built", build, said, image: imageIn(answer), places: placesIn(answer, project),
            libraries: answer.libraries.filter(isLibrary),
        };
    }
    // A library has a source too, which the visitor does not see.
    const marks = answer.places.flatMap(({ path, ...place }) => path === project ? [{ source: "project", ...place }] : path === program ? [{ source: "program", ...place }] : []);
    return { message: "failed", build, said, marks };
}
