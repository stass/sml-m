// desk: the examples' texts in their editors, one example shown at a time: as they ship,
// or as the visitor left them.  A program that came in a link has a place of its own
// beside them, so it takes the place of no text of the visitor's.
import { madeEditor } from "./editor.js";
import { paintedProgram, paintedProject } from "./paint.js";
import { madeKept } from "./texts.js";
const keyOf = (line) => /^\s*([^\s=]+)\s*=/.exec(line)?.[1];
const oneEnd = (text) => text.replace(/\r\n?/g, "\n");
const same = (one, other) => one.program === other.program && one.project === other.project;
// The example of the names that was changed last is shown at first, or the first.  Of the
// name shared is the place for a program that comes in a link.
export function madeDesk(names, shared, page) {
    const kept = madeKept(page.storage);
    const textsOf = ({ program, project }) => ({ program: program.text(), project: project.text() });
    function put({ program, project }, texts) {
        program.put(texts.program);
        project.put(texts.project);
    }
    function madeExample(name) {
        const place = (kind) => page.sheet(name).querySelector(`.${kind} .pair`);
        const program = madeEditor(place("program"), `The program, ${name}.sml`, paintedProgram, changed, page.run);
        const project = madeEditor(place("project"), `The project file, ${name}.toml`, paintedProject, changed, page.run);
        const example = { name, key: name, first: { program: program.text(), project: project.text() }, program, project, aside: undefined };
        takeKept(example);
        return example;
    }
    function takeKept(example) {
        const own = kept.of(example.key);
        example.aside = own?.isAside ? own : undefined;
        if (own?.isAside === false)
            put(example, own);
    }
    const examples = names.map(madeExample);
    const ofLink = madeExample(shared);
    let shown = examples.find(({ name }) => name === kept.last((last) => names.includes(last))) ?? examples[0];
    const isFirst = () => same(textsOf(shown), shown.first);
    const isShared = () => shown === ofLink;
    function keep() {
        if (!isFirst())
            return kept.keep(shown.key, { ...textsOf(shown), isAside: false });
        if (shown.aside !== undefined)
            return kept.keep(shown.key, { ...shown.aside, isAside: true });
        kept.forget(shown.key);
        return true;
    }
    function offerBack() {
        page.back.hidden = isFirst() && shown.aside === undefined;
        page.back.textContent = isFirst() ? "Take my text again" : `Put the ${isShared() ? "link's program" : "example"} back`;
    }
    function changed() {
        mark([]);
        offerBack();
        page.changed(keep());
    }
    function mark(places) {
        for (const source of ["program", "project"]) {
            shown[source].mark(places.filter((place) => place.source === source));
        }
    }
    page.back.addEventListener("click", () => {
        const texts = isFirst() ? shown.aside : shown.first;
        if (texts === undefined)
            return;
        shown.aside = isFirst() ? undefined : textsOf(shown);
        put(shown, texts);
        keep();
        offerBack();
        page.replaced();
    });
    return {
        name: () => shown.name,
        texts: () => textsOf(shown),
        isShipped: () => !isShared() && isFirst(),
        isOfLink: () => isShared() && isFirst(),
        link: () => (isShared() ? ofLink.key : undefined),
        lastLink: () => kept.last((last) => !names.includes(last)),
        choose(name) {
            shown = [...examples, ofLink].find((example) => example.name === name) ?? shown;
            offerBack();
        },
        hold(link, texts) {
            // First, so that nothing is ever kept under another link than its own.
            ofLink.key = link;
            // As an editor has them, which knows one end of a line.
            ofLink.first = { program: oneEnd(texts.program), project: oneEnd(texts.project) };
            put(ofLink, ofLink.first);
            takeKept(ofLink);
        },
        mark,
        light: (key) => shown.project.light((line) => key !== undefined && keyOf(line) === key),
        keyAt: (y) => keyOf(shown.project.lineAt(y) ?? ""),
        keyAtCaret: () => keyOf(shown.project.lineOfCaret() ?? ""),
        readOnly() {
            for (const { program, project } of [...examples, ofLink])
                for (const editor of [program, project])
                    editor.readOnly();
        },
    };
}
