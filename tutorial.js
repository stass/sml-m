// tutorial: a page of the guide whose steps run in it.  Each step has its program, its Run and
// what it says in the text, and the page's one board goes to the step that runs, in the place
// of the step's picture.  Without this script the page is its text, and shows no control.
import { madePlayer } from "./player.js";
const stage = document.getElementById("stage");
madePlayer({
    begins: "at_run",
    started(name) {
        const place = document.querySelector(`[data-of="${name}"] .place`);
        if (stage.parentElement !== place)
            place.append(stage);
        place.scrollIntoView({ block: "nearest" });
    },
});
document.body.classList.add("runs");
makeHeldPresses();
