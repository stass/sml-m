// desk: the texts of a page's programs in their editors, each as it ships or as the visitor
// left it.  One program is shown, or is the one that was run last where all are in sight.  A
// program that came in a link has a place of its own beside them, so it takes the place of no
// text of the visitor's.
import { madeEditor } from "./editor.js";
import { isLink } from "./link.js";
import { paintedProgram, paintedProject } from "./paint.js";
import { fileOf, madeKept, SHARED } from "./texts.js";
const keyOf = (line) => /^\s*([^\s=]+)\s*=/.exec(line)?.[1];
const oneEnd = (text) => text.replace(/\r\n?/g, "\n");
const same = (one, other) => one.program === other.program && one.project === other.project;
// The program of the names that was changed last is shown at first, or the first.
export function madeDesk(names, page) {
    const kept = madeKept(page.storage);
    const putBack = page.back(names[0]).textContent;
    const textsOf = ({ program, project }) => ({ program: program.text(), project: project.text() });
    function put({ program, project }, texts) {
        program.put(texts.program);
        project.put(texts.project);
    }
    function madeExample(name) {
        const changes = () => changed(example);
        const runs = () => page.run(name);
        const program = madeEditor(page.place(name, "program"), `The program, ${fileOf(name)}.sml`, paintedProgram, changes, runs);
        const project = madeEditor(page.place(name, "project"), `The project file, ${fileOf(name)}.toml`, paintedProject, changes, runs);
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
    let shown = examples.find(({ name }) => name === kept.last((last) => names.includes(last))) ?? examples[0];
    const exampleOf = (name) => examples.find((example) => example.name === name);
    const isFirst = (example) => same(textsOf(example), example.first);
    const isShared = ({ name }) => name === SHARED;
    function keep(example) {
        const { key, aside } = example;
        if (!isFirst(example))
            return kept.keep(key, { ...textsOf(example), isAside: false });
        if (aside !== undefined)
            return kept.keep(key, { ...aside, isAside: true });
        kept.forget(key);
        return true;
    }
    function offerBack(example) {
        const back = page.back(example.name);
        back.hidden = isFirst(example) && example.aside === undefined;
        back.textContent = isFirst(example) ? "Take my text again" : isShared(example) ? "Put the link's program back" : putBack;
    }
    function mark(example, places) {
        for (const source of ["program", "project"]) {
            example[source].mark(places.filter((place) => place.source === source));
        }
    }
    function changed(example) {
        mark(example, []);
        offerBack(example);
        page.changed(example.name, keep(example));
    }
    const ofButton = (back) => (page.back(shown.name) === back ? shown : examples.find(({ name }) => page.back(name) === back));
    function exchange(example) {
        const texts = isFirst(example) ? example.aside : example.first;
        if (texts === undefined)
            return;
        example.aside = isFirst(example) ? undefined : textsOf(example);
        put(example, texts);
        const isKept = keep(example);
        offerBack(example);
        page.replaced(example.name, isKept);
    }
    for (const back of new Set(names.map(page.back))) {
        offerBack(ofButton(back));
        back.addEventListener("click", () => exchange(ofButton(back)));
    }
    return {
        name: () => shown.name,
        texts: (name) => textsOf(exampleOf(name)),
        isShipped: (name) => !isShared(exampleOf(name)) && isFirst(exampleOf(name)),
        isOfLink: () => isShared(shown) && isFirst(shown),
        link: () => (isShared(shown) ? shown.key : undefined),
        lastLink: () => kept.last(isLink),
        choose(name) {
            shown = exampleOf(name);
            offerBack(shown);
        },
        hold(link, texts) {
            const ofLink = exampleOf(SHARED);
            // First, so that nothing is ever kept under another link than its own.
            ofLink.key = link;
            // As an editor has them, which knows one end of a line.
            ofLink.first = { program: oneEnd(texts.program), project: oneEnd(texts.project) };
            put(ofLink, ofLink.first);
            takeKept(ofLink);
        },
        mark: (places) => mark(shown, places),
        light: (key) => shown.project.light((line) => key !== undefined && keyOf(line) === key),
        keyAt: (y) => keyOf(shown.project.lineAt(y) ?? ""),
        keyAtCaret: () => keyOf(shown.project.lineOfCaret() ?? ""),
        readOnly() {
            for (const { program, project } of examples)
                for (const editor of [program, project])
                    editor.readOnly();
        },
    };
}
