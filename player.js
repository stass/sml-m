// player: the page's side of a conversation with the board's worker.  It numbers the
// runs, each with a number of its own, and asks what the parts show: at a frame of the
// screen, once the program has started, and never twice before the answer.
// Each run of a program comes back to the messages within a few milliseconds.
export const MOST_SILENT_SECONDS = 10;
export function madePlayer(page) {
    let number = 0;
    let state = "ended";
    let hidden = false;
    let frameIsDue = false;
    // The first answer of all may be long in coming, with the board's files.  Those of a
    // board that takes the place of another of its kind are here.
    let hasAnswered = false;
    // The seconds since something was asked that has no answer yet.
    let silent;
    function ask(message) {
        silent ??= 0;
        page.send(message);
    }
    function renewed() {
        state = "ended";
        silent = undefined;
    }
    // Only started and shown lead here, so there is no question on its way.
    function askAtFrame() {
        if (frameIsDue)
            return;
        frameIsDue = true;
        page.atFrame(() => {
            frameIsDue = false;
            if (state === "runs")
                ask({ message: "ask", run: number });
        });
    }
    return {
        run({ image, libraries, places }, chance) {
            state = "starting";
            silent = 0;
            ask({ message: "run", run: ++number, image, libraries, chance, places });
            // A new run is not paused.
            if (hidden)
                page.send({ message: "pause", run: number });
        },
        stop() {
            if (state === "ended")
                return;
            state = "ended";
            page.send({ message: "stop", run: number });
        },
        set(device, what, value) {
            if (state === "runs")
                page.send({ message: "set", run: number, device, what, value });
        },
        hide(nowHidden) {
            if (hidden === nowHidden)
                return;
            hidden = nowHidden;
            if (state !== "ended")
                page.send({ message: hidden ? "pause" : "resume", run: number });
        },
        renewed,
        another() {
            renewed();
            hasAnswered = false;
        },
        hasAnswered: () => hasAnswered,
        second() {
            if (!hasAnswered || silent === undefined || ++silent < MOST_SILENT_SECONDS)
                return;
            renewed();
            page.silent();
        },
        take(message) {
            hasAnswered = true;
            if (message.run === number)
                silent = undefined;
            if (message.run !== number || state === "ended")
                return;
            switch (message.message) {
                case "started":
                    state = "runs";
                    page.started(message);
                    return askAtFrame();
                case "refused":
                    state = "ended";
                    return page.refused(message);
                case "shown":
                    page.shown(message);
                    return askAtFrame();
            }
        },
    };
}
