// programs: the programs that the visitor asks for, each fetched once.  The last one
// asked for is the one that comes, however the files of others arrive.
export function madePrograms(fetched) {
    const here = new Map();
    // The number of the last question.
    let asked = 0;
    return {
        ask(name, came, lost) {
            const mine = ++asked;
            const program = here.get(name);
            if (program !== undefined)
                return came(program);
            fetched(name).then((program) => {
                here.set(name, program);
                if (mine === asked)
                    came(program);
            }, () => {
                if (mine === asked)
                    lost();
            });
        },
        callOff() {
            asked++;
        },
    };
}
