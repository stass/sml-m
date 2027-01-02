// builder: the page's side of a conversation with the compiler's worker.  It numbers
// what it asks, has one build at the worker at a time, and ends a worker that is of no
// use any more: one that a program cut off, or that does not answer in time.
// The seconds that a build may take.  On a desk computer the greatest example takes less
// than one, and what is counted in a build ends it before that anyway.
export const MOST_SECONDS = 20;
export function madeBuilder(page) {
    let number = 0;
    let worker = "none";
    // What has no answer yet, whether the worker has it already, and for how long.
    let asked;
    let isAway = false;
    let seconds = 0;
    function load() {
        if (worker === "unable")
            return page.unable();
        if (worker !== "none")
            return;
        worker = "loading";
        isAway = false;
        page.renew();
        page.send({ message: "load", build: ++number });
    }
    function send() {
        if (worker !== "ready" || asked === undefined)
            return;
        isAway = true;
        seconds = 0;
        page.send({ message: "build", build: ++number, ...asked });
    }
    // Another worker in the place of this one, for what is asked.
    function again() {
        worker = "none";
        load();
    }
    function giveUp(why) {
        const wasAsked = asked !== undefined;
        asked = undefined;
        if (wasAsked)
            page.gaveUp(why);
    }
    return {
        load,
        isReady: () => worker === "ready",
        build(files) {
            if (worker === "unable")
                return page.unable();
            asked = files;
            // The answer to an older one is of no use, and may take long.
            if (isAway)
                again();
            else
                load();
            send();
        },
        callOff() {
            asked = undefined;
        },
        take(message) {
            switch (message.message) {
                case "ready":
                    if (message.build !== number)
                        return;
                    worker = "ready";
                    return send();
                case "unable":
                    worker = "unable";
                    asked = undefined;
                    return page.unable();
                case "too_deep":
                    if (message.build === number)
                        giveUp("deep");
                    return again();
                case "built":
                case "failed":
                    if (message.build !== number)
                        return;
                    isAway = false;
                    if (asked === undefined)
                        return;
                    asked = undefined;
                    return message.message === "built" ? page.built(message) : page.failed(message);
            }
        },
        fell() {
            const wasReady = worker === "ready";
            worker = "none";
            giveUp(wasReady ? "defect" : "lost");
            if (wasReady)
                load();
        },
        second() {
            if (!isAway || ++seconds < MOST_SECONDS)
                return;
            giveUp("long");
            again();
        },
    };
}
