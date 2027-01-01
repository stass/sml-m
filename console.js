// console: what the program, the board and the page say, the last lines of it.
import { show } from "./text.js";
const LINES_KEPT = 3;
const utf8 = new TextDecoder("utf-8", { ignoreBOM: true });
export const textOf = (bytes) => utf8.decode(bytes);
const lostWords = (count) => count === 0 ? [] : [{ text: count === 1 ? "(1 line was not kept)" : `(${count} lines were not kept)`, isOfBoard: false }];
// The lines of a frame, and where some are missing between them.
export const saidIn = ({ lines, lost }) => [
    ...lines.flatMap((line) => [
        ...lostWords(line.lost),
        { text: textOf(line.text) + (line.cut ? "..." : ""), isOfBoard: line.by === "board" },
    ]),
    ...lostWords(lost),
];
// The most that is printed at once: a text may have thousands of mistakes.
const LINES_AT_ONCE = 100;
const bounded = (lines) => lines.length <= LINES_AT_ONCE ? [...lines]
    : [...lines.slice(0, LINES_AT_ONCE), { text: `(${lines.length - LINES_AT_ONCE} more lines)`, isOfBoard: false }];
// What is printed is told to the teller too.
export function madeConsole(element, teller) {
    const texts = (lines) => lines.map(({ text }) => text);
    let kept = [];
    function draw(lines) {
        kept = lines;
        element.replaceChildren(...kept.map(({ text, isOfBoard }) => {
            const line = document.createElement("span");
            line.classList.toggle("board", isOfBoard);
            show(line, text);
            return line;
        }));
    }
    return {
        print(lines) {
            if (lines.length === 0)
                return;
            draw([...kept, ...lines].slice(-LINES_KEPT));
            teller.wrote(texts(lines));
        },
        // The same again is not said again.
        printAfresh(lines) {
            const next = bounded(lines);
            if (JSON.stringify(next) === JSON.stringify(kept))
                return;
            draw(next);
            teller.say(texts(next));
        },
    };
}
